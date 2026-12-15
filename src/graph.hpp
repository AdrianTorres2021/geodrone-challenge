#pragma once

#include <bits/stdc++.h>
#include "geometry.hpp"
#include "dataset.hpp"
using namespace std;
using namespace Geometry;

const double INF = 1e18;   // "infinito": mucho mas grande que cualquier distancia del mapa

struct Arista{
    int destino;
    double peso;
};

/*
Grafo de navegacion (no dirigido, ponderado, lista de adyacencia).
Nodos: base, clientes, estaciones y los vertices de los obstaculos (son los
puntos por donde se rodea un obstaculo).
Hay arista entre dos nodos si el vuelo en linea recta entre ellos no cruza
ningun obstaculo. El peso es la distancia euclidiana.
*/
struct Grafo{
    vector<Point> puntos;
    vector<char> tipos;            // 'B' base, 'C' cliente, 'E' estacion, 'V' vertice de obstaculo
    vector<vector<Arista>> ady;
    int numPuntosInteres = 0;      // los nodos 0..numPuntosInteres-1 son base, clientes y estaciones
    long long numAristas = 0;
};

// Validacion de trayectoria: el vuelo recto de a hasta b no cruza ningun obstaculo
bool trayectoriaValida(Dataset &dataset, Point a, Point b){
    for(auto &poly : dataset.obstaculos){
        if(segmentCrossesInterior(poly, a, b)){
            return false;
        }
    }
    return true;
}

// Caja delimitadora {minX, minY, maxX, maxY}, mismo formato que usa el generador
vector<double> cajaDe(Polygon &poly){
    vector<double> caja = {poly[0].x, poly[0].y, poly[0].x, poly[0].y};
    for(auto &p : poly){
        caja[0] = min(caja[0], p.x);
        caja[1] = min(caja[1], p.y);
        caja[2] = max(caja[2], p.x);
        caja[3] = max(caja[3], p.y);
    }
    return caja;
}

// O(V^2 * K) con K = total de vertices de obstaculos
Grafo construirGrafo(Dataset &dataset){
    Grafo g;
    g.numPuntosInteres = dataset.numPuntos();
    for(int i = 0; i < g.numPuntosInteres; i++){
        g.puntos.push_back(dataset.punto(i));
        g.tipos.push_back(dataset.tipoPunto(i));
    }
    for(auto &poly : dataset.obstaculos){
        for(auto &v : poly){
            g.puntos.push_back(v);
            g.tipos.push_back('V');
        }
    }

    vector<vector<double>> cajas;
    for(auto &poly : dataset.obstaculos){
        cajas.push_back(cajaDe(poly));
    }

    int n = g.puntos.size();
    int m = dataset.obstaculos.size();
    g.ady.assign(n, {});

    for(int i = 0; i < n; i++){
        for(int j = i + 1; j < n; j++){
            Point a = g.puntos[i];
            Point b = g.puntos[j];
            bool libre = true;

            for(int k = 0; k < m && libre; k++){
                // filtro rapido: si la caja del segmento no toca la caja del obstaculo, ni lo revisamos
                vector<double> &c = cajas[k];
                if(max(a.x, b.x) < c[0] || min(a.x, b.x) > c[2] ||
                   max(a.y, b.y) < c[1] || min(a.y, b.y) > c[3]){
                    continue;
                }
                if(segmentCrossesInterior(dataset.obstaculos[k], a, b)){
                    libre = false;
                }
            }

            if(libre){
                double w = distancia(a, b);
                g.ady[i].push_back({j, w});
                g.ady[j].push_back({i, w});
                g.numAristas++;
            }
        }
    }
    return g;
}

/*
Dijkstra con cola de prioridad: O((V + E) log V)
Sirve porque todos los pesos son distancias (no negativos).
dist[v]   = distancia minima desde origen
previo[v] = nodo anterior en ese camino (-1 si no hay)
*/
void dijkstra(Grafo &g, int origen, vector<double> &dist, vector<int> &previo){
    int n = g.puntos.size();
    dist.assign(n, INF);
    previo.assign(n, -1);

    // priority_queue por defecto saca el MAYOR; con greater<> saca el menor (min-heap)
    priority_queue<pair<double,int>, vector<pair<double,int>>, greater<pair<double,int>>> pq;
    dist[origen] = 0;
    pq.push({0, origen});

    while(!pq.empty()){
        double d = pq.top().first;
        int u = pq.top().second;
        pq.pop();

        if(d > dist[u]) continue;   // entrada vieja, ya habia un camino mejor

        for(auto &arista : g.ady[u]){
            int v = arista.destino;
            if(dist[u] + arista.peso < dist[v]){
                dist[v] = dist[u] + arista.peso;
                previo[v] = u;
                pq.push({dist[v], v});
            }
        }
    }
}

// Camino origen -> destino siguiendo previo[] hacia atras
vector<int> reconstruirCamino(vector<int> &previo, int destino){
    vector<int> camino;
    for(int v = destino; v != -1; v = previo[v]){
        camino.push_back(v);
    }
    reverse(camino.begin(), camino.end());
    return camino;
}

/*
Floyd-Warshall: caminos minimos entre todos los pares. O(V^3) tiempo, O(V^2) memoria.
Es muy lento para grafos grandes, lo usamos solo en las pruebas para
comprobar que Dijkstra da lo mismo.
*/
vector<vector<double>> floydWarshall(Grafo &g){
    int n = g.puntos.size();
    vector<vector<double>> d(n, vector<double>(n, INF));
    for(int i = 0; i < n; i++){
        d[i][i] = 0;
        for(auto &arista : g.ady[i]){
            d[i][arista.destino] = min(d[i][arista.destino], arista.peso);
        }
    }
    for(int k = 0; k < n; k++){
        for(int i = 0; i < n; i++){
            for(int j = 0; j < n; j++){
                if(d[i][k] + d[k][j] < d[i][j]){
                    d[i][j] = d[i][k] + d[k][j];
                }
            }
        }
    }
    return d;
}

/*
Componentes conexas con DFS. O(V + E)
Version iterativa con pila para no depender del limite de recursion.
Devuelve la cantidad de componentes; comp[v] = numero de componente del nodo v.
Si un cliente queda en otra componente que la base, no hay forma de llegar.
*/
int componentesConexas(Grafo &g, vector<int> &comp){
    int n = g.puntos.size();
    comp.assign(n, -1);
    int total = 0;

    for(int inicio = 0; inicio < n; inicio++){
        if(comp[inicio] != -1) continue;

        stack<int> pila;
        pila.push(inicio);
        comp[inicio] = total;

        while(!pila.empty()){
            int u = pila.top();
            pila.pop();
            for(auto &arista : g.ady[u]){
                int v = arista.destino;
                if(comp[v] == -1){
                    comp[v] = total;
                    pila.push(v);
                }
            }
        }
        total++;
    }
    return total;
}

/*
Puentes: aristas que si se quitan desconectan el grafo. O(V + E)
tin[u] = momento en que el DFS entra a u
low[u] = el tin mas chico al que se puede llegar desde el subarbol de u
La arista (u, v) es puente si low[v] > tin[u]
*/
vector<pair<int,int>> encontrarPuentes(Grafo &g){
    int n = g.puntos.size();
    vector<int> tin(n, -1), low(n, 0);
    vector<pair<int,int>> puentes;
    int timer = 0;

    // function<> permite que la lambda se llame a si misma (recursion)
    function<void(int,int)> dfs = [&](int u, int padre){
        tin[u] = low[u] = timer++;
        for(auto &arista : g.ady[u]){
            int v = arista.destino;
            if(v == padre) continue;
            if(tin[v] != -1){
                low[u] = min(low[u], tin[v]);
            }else{
                dfs(v, u);
                low[u] = min(low[u], low[v]);
                if(low[v] > tin[u]){
                    puentes.push_back({u, v});
                }
            }
        }
    };

    for(int i = 0; i < n; i++){
        if(tin[i] == -1){
            dfs(i, -1);
        }
    }
    return puentes;
}
