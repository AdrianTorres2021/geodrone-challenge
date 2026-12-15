#pragma once

#include <bits/stdc++.h>
#include "geometry.hpp"
#include "dataset.hpp"
#include "graph.hpp"
using namespace std;
using namespace Geometry;

/*
Bateria y recargas.

Reglas del modelo:
- El dron sale de la base con la bateria llena. Volar una distancia d gasta d.
- La base no recarga. Solo recargan las estaciones, y dejan la bateria llena.
- Una estacion se puede usar todas las veces que haga falta.

Los puntos de interes se numeran igual que en el grafo:
    0 = base, 1..n = clientes, n+1..n+s = estaciones
*/

const double TOL = 1e-7;   // margen al comparar con la bateria: los double arrastran errores de redondeo

// Red de recargas: las estaciones vistas como un grafo. Dos estaciones quedan
// unidas si de una a la otra se llega con una bateria llena.
struct RedRecargas{
    vector<vector<double>> costo;   // costo[a][b] = distancia minima de la estacion a hasta la b saltando entre estaciones
    vector<vector<int>> previo;     // previo[a][x] = estacion anterior a x en ese camino (para reconstruirlo)
};

// Todo lo que hace falta para planificar recargas con una autonomia dada
struct Energia{
    int n = 0;                       // cantidad de clientes
    int s = 0;                       // cantidad de estaciones
    double autonomia = 0;
    vector<vector<double>> dist;     // dist[u][v] = distancia de vuelo entre los puntos de interes u y v
    RedRecargas red;
};

// Arma la red de recargas para la autonomia que tenga e en ese momento
void construirRedRecargas(Energia &e){
    Grafo red;   // grafo solo con las estaciones: el nodo k es el punto de interes n + 1 + k
    red.puntos.resize(e.s);
    red.ady.assign(e.s, {});

    for(int a = 0; a < e.s; a++){
        for(int b = a + 1; b < e.s; b++){
            double d = e.dist[e.n + 1 + a][e.n + 1 + b];
            if(d <= e.autonomia + TOL){
                red.ady[a].push_back({b, d});
                red.ady[b].push_back({a, d});
            }
        }
    }

    // Dijkstra desde cada estacion (son pocas)
    e.red.costo.assign(e.s, {});
    e.red.previo.assign(e.s, {});
    for(int a = 0; a < e.s; a++){
        dijkstra(red, a, e.red.costo[a], e.red.previo[a]);
    }
}

/*
Calcula la distancia de vuelo entre todos los puntos de interes (Dijkstra desde
cada uno sobre el grafo de navegacion) y arma la red de recargas.
previo[u] queda con los predecesores de Dijkstra desde u, para reconstruir caminos.
*/
Energia prepararEnergia(Dataset &dataset, Grafo &g, vector<vector<int>> &previo){
    int m = g.numPuntosInteres;

    Energia e;
    e.n = dataset.clientes.size();
    e.s = dataset.estaciones.size();
    e.autonomia = dataset.autonomia;
    e.dist.assign(m, vector<double>(m, INF));

    previo.assign(m, {});
    for(int u = 0; u < m; u++){
        vector<double> d;
        dijkstra(g, u, d, previo[u]);
        for(int v = 0; v < m; v++){
            e.dist[u][v] = d[v];
        }
    }

    construirRedRecargas(e);
    return e;
}

/*
Chequeo rapido: clientes a los que la bateria nunca va a alcanzar.

1. DFS sobre la red formada por la base y las estaciones: a que estaciones se
   puede llegar saliendo de la base.
2. Para atender a un cliente hay que salir de un punto con la bateria llena (a)
   y despues alcanzar otro punto de recarga o la base (b). Si para ningun par
       dist(a, cliente) + dist(cliente, b)
   entra en una bateria, a ese cliente no se lo puede atender nunca.
*/
vector<int> clientesFueraDeAlcance(Energia &e, bool retorna){
    Grafo red;   // nodo 0 = base, nodo k = estacion k (punto de interes n + k)
    red.puntos.resize(e.s + 1);
    red.ady.assign(e.s + 1, {});

    for(int a = 0; a <= e.s; a++){
        for(int b = a + 1; b <= e.s; b++){
            int pa = (a == 0) ? 0 : e.n + a;
            int pb = e.n + b;
            if(e.dist[pa][pb] <= e.autonomia + TOL){
                red.ady[a].push_back({b, e.dist[pa][pb]});
                red.ady[b].push_back({a, e.dist[pa][pb]});
            }
        }
    }

    vector<int> comp;
    componentesConexas(red, comp);

    // puntos de donde se puede salir con la bateria llena
    vector<int> recarga = {0};
    for(int k = 1; k <= e.s; k++){
        if(comp[k] == comp[0]){
            recarga.push_back(e.n + k);
        }
    }

    vector<int> fuera;
    for(int c = 1; c <= e.n; c++){
        bool alcanza = false;
        for(int a : recarga){
            for(int b : recarga){
                // si el dron no vuelve a la base, el cliente podria ser el ultimo y alcanza con llegar
                double vuelo = e.dist[a][c] + (retorna ? e.dist[c][b] : 0);
                if(vuelo <= e.autonomia + TOL){
                    alcanza = true;
                }
            }
        }
        if(!alcanza){
            fuera.push_back(c);
        }
    }
    return fuera;
}

/*
Red minima de soporte: arbol de expansion minima (MST) que une la base y las
estaciones, usando la distancia de vuelo entre ellas (rodeando obstaculos).

Prim con arreglos, O(k^2) con k = estaciones + 1. El grafo es completo (ya
tenemos la distancia entre todos los puntos), asi que no hace falta cola de
prioridad ni ordenar aristas.

costo   = largo total de la red: lo minimo que hay que tender para unir todo
eslabon = tramo mas largo de la red. Con una autonomia menor que eso hay
          estaciones a las que no se llega saltando de recarga en recarga.
*/
struct RedSoporte{
    double costo = 0;
    double eslabon = 0;
    vector<pair<int,int>> tramos;   // pares de puntos de interes que quedan unidos
};

RedSoporte redMinimaSoporte(Energia &e){
    RedSoporte red;

    vector<int> nodos = {0};   // la base y despues las estaciones
    for(int k = 1; k <= e.s; k++){
        nodos.push_back(e.n + k);
    }

    int total = nodos.size();
    vector<double> llave(total, INF);   // llave[i] = distancia mas corta del nodo i al arbol
    vector<int> padre(total, -1);
    vector<bool> enArbol(total, false);
    llave[0] = 0;

    for(int paso = 0; paso < total; paso++){
        // el nodo mas cercano al arbol entre los que faltan
        int u = -1;
        for(int i = 0; i < total; i++){
            if(!enArbol[i] && (u == -1 || llave[i] < llave[u])){
                u = i;
            }
        }
        if(llave[u] >= INF) break;   // lo que falta esta encerrado por obstaculos

        enArbol[u] = true;
        if(padre[u] != -1){
            red.costo += llave[u];
            red.eslabon = max(red.eslabon, llave[u]);
            red.tramos.push_back({nodos[padre[u]], nodos[u]});
        }

        for(int i = 0; i < total; i++){
            double d = e.dist[nodos[u]][nodos[i]];
            if(!enArbol[i] && d < llave[i]){
                llave[i] = d;
                padre[i] = u;
            }
        }
    }
    return red;
}

// Una forma de haber llegado a un punto: cuanto se volo y cuanta bateria queda
struct Opcion{
    double costo;
    double bateria;
    int previa;    // de que opcion del punto anterior viene
    int entrada;   // estacion por la que entro a la red en este tramo (-1 si volo directo)
    int salida;    // estacion por la que salio de la red (-1 si volo directo)
};

double costoMinimo(vector<Opcion> &ops){
    double mejor = INF;
    for(auto &o : ops){
        mejor = min(mejor, o.costo);
    }
    return mejor;
}

// Si otra opcion llega gastando lo mismo o menos y con la misma bateria o mas, esta sobra
void quitarDominadas(vector<Opcion> &ops){
    // de mas bateria a menos; a igual bateria, primero la mas barata
    sort(ops.begin(), ops.end(), [](const Opcion &x, const Opcion &y){
        if(x.bateria != y.bateria) return x.bateria > y.bateria;
        return x.costo < y.costo;
    });

    vector<Opcion> buenas;
    double mejorCosto = INF;
    for(auto &o : ops){
        // todas las anteriores tienen mas bateria: esta solo sirve si es mas barata que todas
        if(o.costo < mejorCosto - TOL){
            buenas.push_back(o);
            mejorCosto = o.costo;
        }
    }
    ops = buenas;
}

/*
Opciones para llegar al punto v saliendo del punto u (u y v son la base o clientes).
ops son las opciones con las que se llego a u.

- Vuelo directo, si la bateria alcanza.
- Pasando por estaciones: se entra a la red por una estacion que este al alcance
  de la bateria, se salta de estacion en estacion (red.costo) y se sale hacia v
  desde la que convenga. Al salir de una estacion la bateria esta llena.
*/
vector<Opcion> opcionesAlSiguiente(Energia &e, vector<Opcion> &ops, int u, int v){
    vector<Opcion> nuevas;
    int cantidad = ops.size();

    // 1. vuelo directo
    double d = e.dist[u][v];
    for(int i = 0; i < cantidad; i++){
        if(d <= ops[i].bateria + TOL){
            nuevas.push_back({ops[i].costo + d, ops[i].bateria - d, i, -1, -1});
        }
    }

    // 2. pasando por estaciones
    // llegar[a] = lo mas barato que se puede estar en la estacion a, entrando directo desde u
    vector<double> llegar(e.s, INF);
    vector<int> desde(e.s, -1);
    for(int a = 0; a < e.s; a++){
        double da = e.dist[u][e.n + 1 + a];
        for(int i = 0; i < cantidad; i++){
            if(da <= ops[i].bateria + TOL && ops[i].costo + da < llegar[a]){
                llegar[a] = ops[i].costo + da;
                desde[a] = i;
            }
        }
    }

    // salir hacia v por la estacion b: la mejor entrada a mas el camino por la red de a hasta b
    for(int b = 0; b < e.s; b++){
        double db = e.dist[e.n + 1 + b][v];
        if(db > e.autonomia + TOL) continue;   // desde b no se llega a v ni con la bateria llena

        double mejor = INF;
        int mejorA = -1;
        for(int a = 0; a < e.s; a++){
            if(llegar[a] + e.red.costo[a][b] < mejor){
                mejor = llegar[a] + e.red.costo[a][b];
                mejorA = a;
            }
        }
        if(mejorA != -1){
            nuevas.push_back({mejor + db, e.autonomia - db, desde[mejorA], mejorA, b});
        }
    }

    quitarDominadas(nuevas);
    return nuevas;
}

/*
Arma la lista de paradas (base, clientes y estaciones donde se recarga)
recorriendo las opciones de atras para adelante.
niveles[k] = opciones con las que se llego a orden[k]
*/
vector<int> reconstruirParadas(Energia &e, vector<int> &orden, vector<vector<Opcion>> &niveles){
    int k = orden.size() - 1;

    // se arranca por la opcion mas barata del final
    int idx = 0;
    for(int i = 1; i < (int)niveles[k].size(); i++){
        if(niveles[k][i].costo < niveles[k][idx].costo){
            idx = i;
        }
    }

    vector<int> alReves;
    while(k > 0){
        Opcion &o = niveles[k][idx];
        alReves.push_back(orden[k]);

        if(o.salida != -1){
            // estaciones de este tramo, de la salida hacia la entrada
            vector<int> cadena = reconstruirCamino(e.red.previo[o.entrada], o.salida);
            for(int i = cadena.size() - 1; i >= 0; i--){
                alReves.push_back(e.n + 1 + cadena[i]);
            }
        }

        idx = o.previa;
        k--;
    }
    alReves.push_back(orden[0]);

    reverse(alReves.begin(), alReves.end());
    return alReves;
}

/*
Para un orden de visita dado, busca la forma mas barata de volarlo metiendo las
recargas que hagan falta. Para ese orden el resultado es exacto.

Va punto por punto guardando las opciones (costo, bateria) con las que se pudo
llegar. Devuelve false si con esta autonomia ese orden no se puede completar.

orden:   0, clientes..., (0 si el dron vuelve)
paradas: lo mismo mas las estaciones donde se recarga
*/
bool planificarRecargas(Energia &e, vector<int> &orden, vector<int> &paradas, double &costo){
    vector<Opcion> inicio = {{0, e.autonomia, -1, -1, -1}};   // en la base, sin haber volado y con la bateria llena
    vector<vector<Opcion>> niveles = {inicio};

    for(int k = 0; k + 1 < (int)orden.size(); k++){
        vector<Opcion> sig = opcionesAlSiguiente(e, niveles[k], orden[k], orden[k + 1]);
        if(sig.empty()){
            return false;   // no hay forma de llegar al siguiente punto
        }
        niveles.push_back(sig);
    }

    costo = costoMinimo(niveles.back());
    paradas = reconstruirParadas(e, orden, niveles);
    return true;
}

/*
Busqueda binaria sobre la respuesta: la autonomia minima con la que un orden de
visita se puede volar.

Sirve porque la pregunta "con autonomia x se puede?" es monotona: si se puede
con x, tambien se puede con cualquier valor mayor (F F F V V V).

e se recibe por copia porque adentro se le va cambiando la autonomia.
*/
double autonomiaMinima(Energia e, vector<int> &orden){
    // limite superior: la distancia de todo el recorrido, con eso no hace falta recargar
    double izquierda = 0, derecha = 0;
    for(int i = 0; i + 1 < (int)orden.size(); i++){
        derecha += e.dist[orden[i]][orden[i + 1]];
    }

    // 50 mitades: el intervalo queda muchisimo mas chico que cualquier distancia del mapa
    for(int it = 0; it < 50; it++){
        double medio = (izquierda + derecha) / 2;

        e.autonomia = medio;
        construirRedRecargas(e);   // las conexiones entre estaciones dependen de la autonomia

        vector<int> paradas;
        double costo;
        if(planificarRecargas(e, orden, paradas, costo)){
            derecha = medio;     // se puede: probar con menos
        }else{
            izquierda = medio;   // no alcanza: hace falta mas
        }
    }
    return derecha;
}
