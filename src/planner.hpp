#pragma once

#include "metrics.hpp"   // primero, por lo de windows.h
#include <bits/stdc++.h>
#include "geometry.hpp"
#include "dataset.hpp"
#include "graph.hpp"
#include "energy.hpp"
#include "solver.hpp"
#include "solution.hpp"
using namespace std;
using namespace Geometry;

const int MAX_CLIENTES_BACKTRACKING = 10;   // hasta aca "auto" usa backtracking
const double FRACCION_MEMORIA_HK = 0.6;     // Held-Karp puede usar hasta el 60% del limite de memoria
const int REPETICIONES_RANDOM = 30;         // cuantas veces se sortea un orden en el algoritmo "random"

// Numero con 2 decimales para los mensajes
string conDosDecimales(double v){
    ostringstream texto;
    texto << fixed << setprecision(2) << v;   // fixed + setprecision(2): siempre 2 decimales
    return texto.str();
}

/*
Convierte la lista de paradas en la ruta completa punto por punto, uniendo los
caminos minimos de cada tramo.

Solo las paradas llevan su tipo ('B', 'C' o 'E'). Todo lo que el camino pisa en
el medio queda como punto de paso ('V'), aunque sea un cliente o una estacion:
ahi el dron pasa de largo, no atiende ni recarga.
*/
void armarRuta(Grafo &g, vector<vector<int>> &previo, vector<int> &paradas, vector<PuntoRuta> &ruta, double &costo){
    ruta.clear();
    costo = 0;
    ruta.push_back({'B', 0, g.puntos[0]});

    for(int i = 0; i + 1 < (int)paradas.size(); i++){
        vector<int> camino = reconstruirCamino(previo[paradas[i]], paradas[i + 1]);

        // k = 0 es la parada anterior, que ya esta en la ruta
        for(int k = 1; k < (int)camino.size(); k++){
            int v = camino[k];
            costo += distancia(g.puntos[camino[k - 1]], g.puntos[v]);

            if(k == (int)camino.size() - 1){
                ruta.push_back({g.tipos[v], v, g.puntos[v]});   // la parada
            }else{
                ruta.push_back({'V', -1, g.puntos[v]});         // punto de paso
            }
        }
    }
}

/*
Prueba varios ordenes de visita y se queda con el que sale mas barato despues
de agregarle las recargas. Devuelve false si ninguno se puede volar.

Con bateria el sentido importa: un mismo circuito puede poder volarse en un
sentido y no en el otro, asi que cada orden se prueba tambien al reves.
*/
bool mejorCandidato(Energia &e, vector<Tour> &candidatos, bool retorna, Tour &mejor){
    if(retorna){
        int cantidad = candidatos.size();
        for(int i = 0; i < cantidad; i++){
            Tour alReves = candidatos[i];
            reverse(alReves.orden.begin(), alReves.orden.end());
            candidatos.push_back(alReves);
        }
    }

    // del orden mas corto al mas largo
    sort(candidatos.begin(), candidatos.end(), [](const Tour &a, const Tour &b){
        return a.costo < b.costo;
    });

    set<vector<int>> probados;
    bool hay = false;

    for(Tour &c : candidatos){
        // con recargas un orden nunca mide menos que sin ellas: desde aca ninguno puede ganar
        if(hay && c.costo >= mejor.costo) break;

        if(!probados.insert(c.orden).second) continue;   // insert devuelve false en .second si ya estaba

        vector<int> paradas;
        double costo;
        if(!planificarRecargas(e, c.orden, paradas, costo)) continue;

        if(!hay || costo < mejor.costo - TOL){
            hay = true;
            mejor = c;
            mejor.paradas = paradas;
            mejor.costo = costo;
        }
    }
    return hay;
}

/*
Resuelve una mision completa:
1. Construye el grafo de navegacion.
2. DFS: si algun cliente no esta en la componente de la base -> INFACTIBLE.
3. Dijkstra desde cada punto de interes -> distancias de vuelo y red de recargas.
   Chequeo rapido: si a algun cliente la bateria no llega nunca -> INFACTIBLE.
4. Decide el orden de visita y las recargas con el algoritmo pedido.
5. Arma la ruta completa uniendo los caminos minimos de cada tramo.
6. Busqueda binaria: autonomia minima con la que se puede volar el orden elegido.

algoritmo:
    backtracking  exacto: decide orden y recargas a la vez
    heldkarp      orden optimo sin bateria, despues se agregan las recargas
    greedy        vecino mas cercano
    2opt          greedy mejorado con 2-opt
    random        varios greedy aleatorios mejorados con 2-opt, se queda con el mejor
    auto          backtracking si hay pocos clientes, random si hay muchos
*/
Solucion planificarMision(Dataset &dataset, string algoritmo, double limiteMs, double limiteMemMiB){
    Cronometro total;
    Solucion s;
    s.dataset = dataset.nombre;
    s.algoritmo = algoritmo;

    int n = dataset.clientes.size();

    // 1 y 2: grafo + analisis con DFS
    Cronometro reloj;
    Grafo g = construirGrafo(dataset);
    vector<int> comp;
    s.componentes = componentesConexas(g, comp);
    s.puentes = encontrarPuentes(g).size();
    s.nodos = g.puntos.size();
    s.aristas = g.numAristas;
    s.tGrafoMs = reloj.ms();

    for(int c = 1; c <= n; c++){
        if(comp[c] != comp[0]){
            s.inalcanzables.push_back(c);
        }
    }
    if(!s.inalcanzables.empty()){
        s.estado = "INFACTIBLE";
        s.nota = "hay clientes sin camino valido desde la base";
        s.tTotalMs = total.ms();
        s.memoriaMiB = memoriaPicoMiB();
        return s;
    }

    // 3: caminos minimos entre puntos de interes y chequeo rapido de bateria
    reloj.reiniciar();
    vector<vector<int>> previo;
    Energia energia = prepararEnergia(dataset, g, previo);
    Matriz D = matrizClientes(energia);   // solo base y clientes, para los algoritmos de orden
    s.tCaminosMs = reloj.ms();

    // red minima de soporte: MST entre la base y las estaciones (Prim)
    RedSoporte soporte = redMinimaSoporte(energia);
    s.redSoporte = soporte.costo;
    s.redEslabon = soporte.eslabon;

    s.inalcanzables = clientesFueraDeAlcance(energia, dataset.retorna);
    if(!s.inalcanzables.empty()){
        s.estado = "INFACTIBLE";
        s.nota = "hay clientes fuera del alcance de la bateria desde cualquier punto de recarga";
        s.tTotalMs = total.ms();
        s.memoriaMiB = memoriaPicoMiB();
        return s;
    }

    // 4: orden de visita y recargas
    if(algoritmo == "auto"){
        algoritmo = (n <= MAX_CLIENTES_BACKTRACKING) ? "backtracking" : "random";
        s.algoritmo = "auto:" + algoritmo;
    }

    reloj.reiniciar();
    Tour tour;
    bool hayRuta = false;

    if(algoritmo == "backtracking"){
        // al solver le toca el tiempo que sobra del limite (con 20 ms de margen para escribir la salida)
        double restante = max(1.0, limiteMs - total.ms() - 20);
        tour = backtracking(energia, dataset.retorna, restante);
        hayRuta = !tour.orden.empty();

        if(hayRuta && tour.optimo){
            s.estado = "OPTIMO";
        }else if(hayRuta){
            s.estado = "FACTIBLE";
            s.nota = "busqueda cortada por tiempo, se reporta la mejor ruta encontrada";
        }else if(tour.optimo){
            s.estado = "INFACTIBLE";
            s.nota = "se probaron todos los ordenes y ninguno se puede volar con esta autonomia";
        }else{
            s.estado = "SIN_RUTA";
            s.nota = "busqueda cortada por tiempo sin encontrar ninguna ruta";
        }
    }else{
        vector<Tour> candidatos;
        double optimoSinBateria = -1;

        if(algoritmo == "heldkarp"){
            double memoriaPermitida = limiteMemMiB * FRACCION_MEMORIA_HK * 1024 * 1024;   // MiB -> bytes
            if(memoriaHeldKarp(n) > memoriaPermitida){
                s.estado = "NO_EJECUTADO";
                s.nota = "la tabla de Held-Karp no entra en el limite de memoria";
                s.tTotalMs = total.ms();
                s.memoriaMiB = memoriaPicoMiB();
                return s;
            }
            Tour hk = heldKarp(D, dataset.retorna);
            optimoSinBateria = hk.costo;
            candidatos.push_back(hk);
        }else if(algoritmo == "greedy"){
            candidatos.push_back(greedy(D, dataset.retorna));
        }else if(algoritmo == "2opt"){
            Tour inicial = greedy(D, dataset.retorna);
            candidatos.push_back(dosOpt(D, inicial, dataset.retorna));
            candidatos.push_back(inicial);
        }else if(algoritmo == "random"){
            for(int i = 0; i < REPETICIONES_RANDOM; i++){
                Tour inicial = greedyAleatorio(D, dataset.retorna, dataset.seed + i);
                candidatos.push_back(dosOpt(D, inicial, dataset.retorna));
                candidatos.push_back(inicial);
            }
            candidatos.push_back(greedy(D, dataset.retorna));   // el greedy comun queda de respaldo
        }else{
            s.estado = "NO_EJECUTADO";
            s.nota = "algoritmo desconocido: " + algoritmo;
            return s;
        }

        hayRuta = mejorCandidato(energia, candidatos, dataset.retorna, tour);

        if(!hayRuta){
            s.estado = "SIN_RUTA";
            s.nota = "ninguno de los ordenes probados se puede volar con esta autonomia";
        }else if(optimoSinBateria >= 0 && tour.costo <= optimoSinBateria + TOL){
            // Held-Karp da el orden mas corto que existe. Si con las recargas mide
            // lo mismo, ninguna otra ruta puede ser mejor.
            s.estado = "OPTIMO";
        }else{
            s.estado = "FACTIBLE";
        }
    }

    s.limiteExcedido = tour.cortado;
    s.estados = tour.estados;

    // 5: ruta completa
    if(hayRuta){
        s.orden = tour.orden;
        armarRuta(g, previo, tour.paradas, s.ruta, s.costo);
    }

    s.tSolverMs = reloj.ms();
    s.tTotalMs = total.ms();
    if(s.tTotalMs > limiteMs){
        s.limiteExcedido = true;
    }

    // 6: busqueda binaria (es un analisis aparte, no entra en el tiempo del solver)
    if(hayRuta){
        s.autonomiaMinima = autonomiaMinima(energia, tour.orden);
    }else{
        // para orientar: cuanta autonomia pediria el orden del vecino mas cercano
        Tour referencia = greedy(D, dataset.retorna);
        s.autonomiaMinima = autonomiaMinima(energia, referencia.orden);
        s.nota += " (autonomia " + conDosDecimales(dataset.autonomia) + "; con el orden del vecino mas cercano haria falta "
                + conDosDecimales(s.autonomiaMinima) + ")";
    }

    s.memoriaMiB = memoriaPicoMiB();
    return s;
}
