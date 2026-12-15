#pragma once

#include <bits/stdc++.h>
#include "energy.hpp"
using namespace std;

/*
Orden de visita de los clientes = problema del viajante (TSP), que es NP-dificil.

    greedy           vecino mas cercano                O(n^2)
    greedyAleatorio  vecino mas cercano con sorteo     O(n^2 log n)
    dosOpt           mejora local de un orden          O(n^2) por pasada
    heldKarp         orden optimo SIN bateria          O(n^2 * 2^n) tiempo, O(n * 2^n) memoria
    fuerzaBruta      todas las permutaciones           O(n!)  solo para las pruebas
    backtracking     exacto CON bateria y recargas     O(n!) en el peor caso (con poda baja mucho)

Los cinco primeros trabajan sobre la matriz D de distancias minimas
(indice 0 = base, indices 1..n = clientes) y solo deciden el orden: las
recargas se agregan despues con planificarRecargas (energy.hpp).
El backtracking decide el orden y las recargas a la vez.
*/
using Matriz = vector<vector<double>>;

struct Tour{
    vector<int> orden;        // empieza en 0 y termina en 0 si el dron retorna
    vector<int> paradas;      // el orden mas las estaciones donde se recarga
    double costo = 0;
    bool optimo = false;      // true si la busqueda exacta termino
    bool cortado = false;     // true si se acabo el tiempo antes de terminar
    long long estados = 0;    // cuantos estados se exploraron
};

// Matriz de distancias solo entre la base y los clientes
Matriz matrizClientes(Energia &e){
    Matriz D(e.n + 1, vector<double>(e.n + 1, 0));
    for(int u = 0; u <= e.n; u++){
        for(int v = 0; v <= e.n; v++){
            D[u][v] = e.dist[u][v];
        }
    }
    return D;
}

double costoOrden(Matriz &D, vector<int> &orden){
    double total = 0;
    for(int i = 0; i + 1 < (int)orden.size(); i++){
        total += D[orden[i]][orden[i + 1]];
    }
    return total;
}

// Greedy del vecino mas cercano: siempre va al cliente pendiente que tenga mas cerca
Tour greedy(Matriz &D, bool retorna){
    int n = D.size() - 1;
    Tour t;
    t.orden.push_back(0);

    vector<bool> visitado(n + 1, false);
    visitado[0] = true;
    int actual = 0;

    for(int paso = 0; paso < n; paso++){
        int mejor = -1;
        for(int v = 1; v <= n; v++){
            if(visitado[v]) continue;
            if(mejor == -1 || D[actual][v] < D[actual][mejor]){
                mejor = v;
            }
        }
        visitado[mejor] = true;
        t.orden.push_back(mejor);
        actual = mejor;
        t.estados++;
    }

    if(retorna && n > 0){
        t.orden.push_back(0);
    }
    t.costo = costoOrden(D, t.orden);
    return t;
}

/*
Backtracking con poda, llevando la bateria.

Prueba los ordenes de visita cliente por cliente. Para cada orden parcial guarda
las opciones (costo, bateria) con las que se pudo llegar al ultimo cliente; salen
de opcionesAlSiguiente (energy.hpp): volar directo o pasar antes a recargar.

Podas:
- Por factibilidad: si con ninguna opcion se llega al siguiente cliente, ese
  orden no sirve.
- Por cota: a cada cliente que falta hay que llegar por alguna arista, y la mas
  barata que llega a v cuesta minEntrada[v]. Si
      costo actual + suma de minEntrada de los pendientes >= mejor
  esa rama ya no puede ganar. Recargar solo puede alargar el camino, asi que la
  cota sigue valiendo con bateria.

Empieza con la ruta del greedy como "mejor conocida", si se puede volar.
Prueba primero los clientes mas cercanos, para encontrar rutas buenas rapido.

Si termina sin cortarse por tiempo el resultado es exacto: o encontro la ruta
optima, o demostro que no existe ninguna.
*/
struct Backtracking{
    Energia &e;
    int n;
    bool retorna;
    double limiteMs;
    chrono::steady_clock::time_point inicio;   // steady_clock: reloj que nunca retrocede, sirve para medir duraciones

    vector<vector<int>> vecinos;      // vecinos[u] = clientes ordenados del mas cercano al mas lejano
    vector<double> minEntrada;
    vector<bool> visitado;
    vector<int> actual;               // orden parcial
    vector<vector<Opcion>> niveles;   // niveles[k] = opciones con las que se llego al punto k del orden parcial

    double mejorCosto = INF;
    vector<int> mejorOrden;
    vector<int> mejorParadas;
    long long estados = 0;
    bool cortado = false;

    Backtracking(Energia &e, bool retorna, double limiteMs) : e(e), n(e.n), retorna(retorna), limiteMs(limiteMs) {}

    double tiempoMs(){
        return chrono::duration<double, milli>(chrono::steady_clock::now() - inicio).count();
    }

    // u: punto actual; hechos: clientes ya visitados; cota: suma de minEntrada de lo que falta
    void explorar(int u, int hechos, double cota){
        if(cortado) return;

        // mirar el reloj en cada estado seria lentisimo, lo miramos cada 4096 (4095 = 0xFFF)
        estados++;
        if((estados & 4095) == 0 && tiempoMs() > limiteMs){
            cortado = true;
            return;
        }

        if(hechos == n){
            // ya estan todos los clientes: falta volver a la base, si corresponde
            vector<int> orden = actual;
            if(retorna){
                vector<Opcion> fin = opcionesAlSiguiente(e, niveles[hechos], u, 0);
                if(fin.empty()) return;   // desde aca no se puede volver
                orden.push_back(0);
                niveles.push_back(fin);
            }

            double total = costoMinimo(niveles.back());
            if(total < mejorCosto - TOL){
                mejorCosto = total;
                mejorOrden = orden;
                mejorParadas = reconstruirParadas(e, orden, niveles);
            }

            if(retorna) niveles.pop_back();
            return;
        }

        double costo = costoMinimo(niveles[hechos]);
        if(costo + cota >= mejorCosto) return;   // poda por cota

        for(int v : vecinos[u]){
            if(visitado[v]) continue;

            double nuevaCota = cota - minEntrada[v];
            if(costo + e.dist[u][v] + nuevaCota >= mejorCosto) continue;   // ni volando directo mejora

            vector<Opcion> sig = opcionesAlSiguiente(e, niveles[hechos], u, v);
            if(sig.empty()) continue;                                      // poda por factibilidad: la bateria no llega a v
            if(costoMinimo(sig) + nuevaCota >= mejorCosto) continue;

            visitado[v] = true;
            actual.push_back(v);
            niveles.push_back(sig);
            explorar(v, hechos + 1, nuevaCota);
            niveles.pop_back();
            actual.pop_back();
            visitado[v] = false;

            if(cortado) return;
        }
    }
};

// Si no encuentra ninguna ruta devuelve el orden vacio
Tour backtracking(Energia &e, bool retorna, double limiteMs){
    int n = e.n;
    Matriz D = matrizClientes(e);

    Backtracking bt(e, retorna, limiteMs);
    bt.inicio = chrono::steady_clock::now();

    // punto de partida: el orden del greedy, si con esta bateria se puede volar
    Tour inicial = greedy(D, retorna);
    vector<int> paradas;
    double costo;
    if(planificarRecargas(e, inicial.orden, paradas, costo)){
        bt.mejorCosto = costo;
        bt.mejorOrden = inicial.orden;
        bt.mejorParadas = paradas;
    }

    bt.vecinos.assign(n + 1, {});
    for(int u = 0; u <= n; u++){
        for(int v = 1; v <= n; v++){
            if(v != u) bt.vecinos[u].push_back(v);
        }
        sort(bt.vecinos[u].begin(), bt.vecinos[u].end(), [&](int a, int b){
            return D[u][a] < D[u][b];
        });
    }

    bt.minEntrada.assign(n + 1, INF);
    for(int v = 0; v <= n; v++){
        for(int u = 0; u <= n; u++){
            if(u != v) bt.minEntrada[v] = min(bt.minEntrada[v], D[u][v]);
        }
    }

    double cota = (retorna && n > 0) ? bt.minEntrada[0] : 0;
    for(int v = 1; v <= n; v++){
        cota += bt.minEntrada[v];
    }

    bt.visitado.assign(n + 1, false);
    bt.visitado[0] = true;
    bt.actual = {0};
    vector<Opcion> enLaBase = {{0, e.autonomia, -1, -1, -1}};   // sin haber volado y con la bateria llena
    bt.niveles.push_back(enLaBase);
    bt.explorar(0, 0, cota);

    Tour t;
    t.orden = bt.mejorOrden;
    t.paradas = bt.mejorParadas;
    t.costo = bt.mejorCosto;
    t.optimo = !bt.cortado;   // si no se corto, lo que diga es exacto (incluido "no hay ruta")
    t.cortado = bt.cortado;
    t.estados = bt.estados;
    return t;
}

// Memoria que ocupa la tabla de Held-Karp para n clientes, en bytes
double memoriaHeldKarp(int n){
    if(n >= 40) return 1e30;
    return (double)(1LL << n) * n * sizeof(double);   // 2^n mascaras * n * 8 bytes
}

/*
Held-Karp (programacion dinamica con mascaras de bits).
dp[mask][j] = costo minimo de salir de la base, visitar exactamente los
              clientes de mask y terminar en el cliente j
El bit j de mask representa al cliente j+1.

No mira la bateria: da el orden mas corto posible. Ninguna ruta con recargas
puede medir menos que eso, asi que su costo sirve de cota inferior.
*/
Tour heldKarp(Matriz &D, bool retorna){
    int n = D.size() - 1;
    if(n <= 1){
        Tour t = greedy(D, retorna);
        t.optimo = true;
        return t;
    }

    int total = 1 << n;   // 2^n subconjuntos
    vector<double> dp((size_t)total * n, 1e18);   // tabla aplanada: dp[mask][j] -> dp[mask * n + j]

    for(int j = 0; j < n; j++){
        dp[(size_t)(1 << j) * n + j] = D[0][j + 1];
    }

    Tour t;
    for(int mask = 1; mask < total; mask++){
        for(int j = 0; j < n; j++){
            if(!(mask & (1 << j))) continue;   // j tiene que estar en mask
            double actual = dp[(size_t)mask * n + j];
            if(actual >= 1e18) continue;
            t.estados++;

            for(int k = 0; k < n; k++){
                if(mask & (1 << k)) continue;   // k todavia no visitado
                int siguiente = mask | (1 << k);
                double valor = actual + D[j + 1][k + 1];
                if(valor < dp[(size_t)siguiente * n + k]){
                    dp[(size_t)siguiente * n + k] = valor;
                }
            }
        }
    }

    // Mejor cliente final (sumando la vuelta a la base si corresponde)
    int completa = total - 1;
    int ultimo = -1;
    double mejor = 1e18;
    for(int j = 0; j < n; j++){
        double valor = dp[(size_t)completa * n + j] + (retorna ? D[j + 1][0] : 0);
        if(valor < mejor){
            mejor = valor;
            ultimo = j;
        }
    }

    // Reconstruir el orden yendo hacia atras por la tabla
    vector<int> alReves;
    int mask = completa, j = ultimo;
    while(true){
        alReves.push_back(j + 1);
        int anterior = mask ^ (1 << j);   // XOR apaga el bit j
        if(anterior == 0) break;

        int mejorK = -1;
        double mejorValor = 1e18;
        for(int k = 0; k < n; k++){
            if(!(anterior & (1 << k))) continue;
            double valor = dp[(size_t)anterior * n + k] + D[k + 1][j + 1];
            if(valor < mejorValor){
                mejorValor = valor;
                mejorK = k;
            }
        }
        mask = anterior;
        j = mejorK;
    }

    t.orden.push_back(0);
    for(int i = alReves.size() - 1; i >= 0; i--){
        t.orden.push_back(alReves[i]);
    }
    if(retorna) t.orden.push_back(0);

    t.costo = costoOrden(D, t.orden);
    t.optimo = true;
    return t;
}

// Fuerza bruta: prueba todas las permutaciones. Solo para verificar los otros en las pruebas
Tour fuerzaBruta(Matriz &D, bool retorna){
    int n = D.size() - 1;
    vector<int> perm(n);
    iota(perm.begin(), perm.end(), 1);   // iota llena con 1, 2, 3, ..., n

    Tour t;
    t.costo = 1e18;
    do{
        vector<int> orden = {0};
        for(int v : perm) orden.push_back(v);
        if(retorna && n > 0) orden.push_back(0);

        double c = costoOrden(D, orden);
        t.estados++;
        if(c < t.costo){
            t.costo = c;
            t.orden = orden;
        }
    }while(next_permutation(perm.begin(), perm.end()));   // next_permutation pasa a la siguiente permutacion en orden lexicografico

    t.optimo = true;
    return t;
}

/*
2-opt: mejora local de un orden. Toma dos tramos del recorrido y prueba dar
vuelta todo lo que hay entre ellos:

    antes:    ... a -> b -> ... -> c -> d ...
    despues:  ... a -> c -> ... -> b -> d ...

Si asi el recorrido queda mas corto, se queda con el cambio. Repite hasta que
ningun cambio mejore. La base del inicio (y la del final, si el dron retorna)
no se mueven.
*/
Tour dosOpt(Matriz &D, Tour t, bool retorna){

    int n = t.orden.size();
    bool mejora = true;

    int fin = n;
    if(retorna) fin--;

    while(mejora){
        mejora = false;

        for(int i = 1 ; i < fin - 1 ; ++i ){
            for(int j = i + 1 ; j < fin ; ++j ){
                int a = t.orden[i - 1], b = t.orden[i];
                int c = t.orden[j];
                int d = -1;
                if(j + 1 < n ) d = t.orden[j + 1];
                double anterior = D[a][b] + (d == -1? 0.0: D[c][d]);
                double nuevo    = D[a][c] + (d == -1? 0.0: D[b][d]);
                if(nuevo < anterior - 1e-9){   // el 1e-9 evita ciclar por diferencias de puro redondeo
                    mejora = true;
                    reverse(t.orden.begin() + i, t.orden.begin() + j + 1);
                }
            }
        }
    }

    t.costo = costoOrden(D, t.orden);
    t.optimo = false;
    return t;
}


// Greedy del vecino mas cercano con sorteo: en vez de ir siempre al mas cercano,
// elige al azar entre los k mas cercanos. Reproducible por semilla
Tour greedyAleatorio(Matriz &D, bool retorna, unsigned seed=42, int k=3){
    int n = D.size() - 1;
    mt19937 rng(seed);
    Tour t;
    t.orden.push_back(0);

    vector<bool> visitado(n + 1, false);
    visitado[0] = true;
    int actual = 0;

    for(int paso = 0; paso < n; paso++){
        vector<pair<double, int>> candidatos;

        for(int v = 1; v <= n; v++){
            if(visitado[v]) continue;
            candidatos.push_back({D[actual][v], v});
        }

        sort(candidatos.begin(), candidatos.end());

        // Seleccionar entre los k mas cercanos
        int limite = min(k, (int)candidatos.size());
        uniform_int_distribution<int> sorteo(0, limite - 1);   // entero uniforme en [0, limite-1], sin el sesgo de usar %
        int elegidoAleatorio = candidatos[sorteo(rng)].second;

        visitado[elegidoAleatorio] = true;
        t.orden.push_back(elegidoAleatorio);
        actual = elegidoAleatorio;
    }

    if(retorna && n > 0){
        t.orden.push_back(0);
    }

    t.costo = costoOrden(D, t.orden);
    t.optimo = false;
    t.estados = n;
    return t;
}
