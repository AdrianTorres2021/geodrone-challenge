#pragma once

#include <bits/stdc++.h>
#include "geometry.hpp"
using namespace std;
using namespace Geometry;

struct PuntoRuta{
    char tipo;   // 'B' base, 'C' cliente, 'E' parada en estacion, 'V' punto de paso (vertice de obstaculo)
    int id;      // indice del punto de interes, -1 si es punto de paso
    Point p;
};

struct Solucion{
    string dataset;
    string algoritmo;
    // OPTIMO       -> ruta valida y esta demostrado que no hay otra mas corta
    // FACTIBLE     -> ruta valida pero sin garantia de ser la mejor
    // INFACTIBLE   -> esta demostrado que no existe ninguna ruta
    // SIN_RUTA     -> el algoritmo no encontro ruta, pero no demostro que no exista
    // NO_EJECUTADO -> el algoritmo no se pudo correr (ej: Held-Karp no entra en memoria)
    string estado = "NO_EJECUTADO";
    bool limiteExcedido = false;
    double costo = 0;
    double autonomiaMinima = 0;     // la menor autonomia con la que se puede volar el orden elegido (busqueda binaria)

    vector<int> orden;              // base y clientes en orden de visita
    vector<PuntoRuta> ruta;         // ruta completa punto por punto, con las recargas
    vector<int> inalcanzables;      // clientes a los que no se puede llegar (por obstaculos o por bateria)

    // datos del grafo
    int nodos = 0;
    long long aristas = 0;
    int componentes = 0;
    int puentes = 0;

    // red minima de soporte: MST entre la base y las estaciones
    double redSoporte = 0;          // largo total de la red
    double redEslabon = 0;          // tramo mas largo

    // metricas
    double tGrafoMs = 0, tCaminosMs = 0, tSolverMs = 0, tTotalMs = 0;
    double memoriaMiB = 0;
    long long estados = 0;

    string nota;
};

bool guardarSolucion(const string &ruta, Solucion &s){
    ofstream archivo(ruta);
    if(!archivo){
        return false;
    }

    archivo << fixed << setprecision(6);   // fixed + setprecision(6): siempre 6 decimales, nunca notacion cientifica
    archivo << "DATASET " << s.dataset << '\n';
    archivo << "ALGORITMO " << s.algoritmo << '\n';
    archivo << "ESTADO " << s.estado << '\n';
    archivo << "LIMITE_EXCEDIDO " << (s.limiteExcedido ? 1 : 0) << '\n';
    archivo << "COSTO " << s.costo << '\n';
    archivo << "AUTONOMIA_MINIMA " << s.autonomiaMinima << '\n';
    archivo << "NODOS " << s.nodos << '\n';
    archivo << "ARISTAS " << s.aristas << '\n';
    archivo << "COMPONENTES " << s.componentes << '\n';
    archivo << "PUENTES " << s.puentes << '\n';
    archivo << "RED_SOPORTE " << s.redSoporte << '\n';
    archivo << "RED_ESLABON " << s.redEslabon << '\n';
    archivo << "T_GRAFO_MS " << s.tGrafoMs << '\n';
    archivo << "T_CAMINOS_MS " << s.tCaminosMs << '\n';
    archivo << "T_SOLVER_MS " << s.tSolverMs << '\n';
    archivo << "T_TOTAL_MS " << s.tTotalMs << '\n';
    archivo << "MEMORIA_MIB " << s.memoriaMiB << '\n';
    archivo << "ESTADOS " << s.estados << '\n';

    archivo << "INALCANZABLES " << s.inalcanzables.size();
    for(int c : s.inalcanzables) archivo << ' ' << c;
    archivo << '\n';

    archivo << "ORDEN " << s.orden.size();
    for(int v : s.orden) archivo << ' ' << v;
    archivo << '\n';

    archivo << "RUTA " << s.ruta.size() << '\n';
    for(auto &pr : s.ruta){
        archivo << pr.tipo << ' ' << pr.id << ' ' << (long long)pr.p.x << ' ' << (long long)pr.p.y << '\n';
    }

    archivo << "NOTA " << s.nota << '\n';   // va al final porque puede tener espacios
    return true;
}

bool cargarSolucion(const string &ruta, Solucion &s){
    ifstream archivo(ruta);
    if(!archivo){
        return false;
    }

    s = Solucion();
    string clave;
    while(archivo >> clave){
        if(clave == "DATASET") archivo >> s.dataset;
        else if(clave == "ALGORITMO") archivo >> s.algoritmo;
        else if(clave == "ESTADO") archivo >> s.estado;
        else if(clave == "LIMITE_EXCEDIDO"){ int v; archivo >> v; s.limiteExcedido = (v != 0); }
        else if(clave == "COSTO") archivo >> s.costo;
        else if(clave == "AUTONOMIA_MINIMA") archivo >> s.autonomiaMinima;
        else if(clave == "NODOS") archivo >> s.nodos;
        else if(clave == "ARISTAS") archivo >> s.aristas;
        else if(clave == "COMPONENTES") archivo >> s.componentes;
        else if(clave == "PUENTES") archivo >> s.puentes;
        else if(clave == "RED_SOPORTE") archivo >> s.redSoporte;
        else if(clave == "RED_ESLABON") archivo >> s.redEslabon;
        else if(clave == "T_GRAFO_MS") archivo >> s.tGrafoMs;
        else if(clave == "T_CAMINOS_MS") archivo >> s.tCaminosMs;
        else if(clave == "T_SOLVER_MS") archivo >> s.tSolverMs;
        else if(clave == "T_TOTAL_MS") archivo >> s.tTotalMs;
        else if(clave == "MEMORIA_MIB") archivo >> s.memoriaMiB;
        else if(clave == "ESTADOS") archivo >> s.estados;
        else if(clave == "INALCANZABLES" || clave == "ORDEN"){
            int cantidad;
            archivo >> cantidad;
            for(int i = 0; i < cantidad; i++){
                int v;
                archivo >> v;
                if(clave == "ORDEN") s.orden.push_back(v);
                else s.inalcanzables.push_back(v);
            }
        }
        else if(clave == "RUTA"){
            int cantidad;
            archivo >> cantidad;
            for(int i = 0; i < cantidad; i++){
                PuntoRuta pr;
                archivo >> pr.tipo >> pr.id >> pr.p.x >> pr.p.y;
                s.ruta.push_back(pr);
            }
        }
        else if(clave == "NOTA"){
            getline(archivo, s.nota);   // el resto de la linea
            if(!s.nota.empty() && s.nota[0] == ' ') s.nota.erase(0, 1);
        }
        else{
            return false;
        }

        if(archivo.fail()){
            return false;
        }
    }
    return true;
}
