#pragma once

#include <bits/stdc++.h>
#include "geometry.hpp"
#include "dataset.hpp"
#include "graph.hpp"
#include "solution.hpp"
using namespace std;
using namespace Geometry;

struct Validacion{
    bool valida = false;
    string motivo;              // por que se rechaza
    double costo = 0;           // costo recalculado por el juez
    double maxSinRecarga = 0;   // lo mas que vuela el dron sin recargar
    int recargas = 0;           // paradas en estaciones
};

/*
Validador independiente de la solucion. Revisa la ruta usando solo el dataset y
la geometria, sin depender del grafo ni de los caminos que calculo el solver.
Si el solver o el planner tienen algun error, aqui deberia detectarse.

    - empieza en la base (y termina en ella si se pide el retorno)
    - cada cliente aparece exactamente una vez y en su coordenada real
    - cada recarga ocurre en una estacion que existe, en su coordenada real
    - el orden de clientes de la ruta coincide con el orden informado
    - ningun tramo cruza un obstaculo
    - entre recarga y recarga nunca se vuela mas que la autonomia
    - el costo informado coincide con la distancia real de la ruta

No se confia en las etiquetas de la ruta: un punto marcado como cliente o como
estacion tiene que estar en la coordenada que dice el dataset.
No exige un orden especifico ni optimo: cada algoritmo puede dar un recorrido
distinto, siempre que cumpla las restricciones del problema.
*/
Validacion validarSolucion(Dataset &dataset, Solucion &s){
    Validacion v;
    const vector<PuntoRuta> &ruta = s.ruta;

    int n = dataset.clientes.size();
    int numEstaciones = dataset.estaciones.size();

    // 1. Verificar que la ruta no este vacia.
    if(ruta.empty()){
        v.motivo = "la ruta esta vacia";
        return v;
    }

    // 2. Verificar inicio y retorno a la base.
    if(ruta[0].tipo != 'B' || ruta[0].p != dataset.base){
        v.motivo = "la ruta no empieza en la base";
        return v;
    }

    if(dataset.retorna &&
       (ruta.back().tipo != 'B' || ruta.back().p != dataset.base)){
        v.motivo = "la ruta no termina en la base";
        return v;
    }

    // 3. Revisar cada punto segun su tipo y juntar los clientes visitados.
    vector<int> ordenRuta;
    vector<int> visitas(n + 1, 0);

    for(int i = 0; i < (int)ruta.size(); i++){
        const PuntoRuta &pr = ruta[i];

        if(pr.tipo == 'C'){
            if(pr.id < 1 || pr.id > n){
                v.motivo = "la ruta contiene un cliente invalido";
                return v;
            }
            if(pr.p != dataset.clientes[pr.id - 1]){
                v.motivo = "el cliente " + to_string(pr.id) + " figura en una coordenada que no es la suya";
                return v;
            }

            visitas[pr.id]++;

            if(visitas[pr.id] > 1){
                v.motivo = "un cliente aparece mas de una vez en la ruta";
                return v;
            }

            ordenRuta.push_back(pr.id);

        }else if(pr.tipo == 'E'){
            // las estaciones son los puntos n+1 .. n+numEstaciones
            if(pr.id <= n || pr.id > n + numEstaciones){
                v.motivo = "la ruta recarga en una estacion que no existe";
                return v;
            }
            if(pr.p != dataset.estaciones[pr.id - n - 1]){
                v.motivo = "la ruta recarga en una coordenada donde no hay estacion";
                return v;
            }
            v.recargas++;

        }else if(pr.tipo == 'B'){
            // la base solo puede figurar como parada al principio y al final
            if(i != 0 && i != (int)ruta.size() - 1){
                v.motivo = "la base aparece como parada en medio de la ruta";
                return v;
            }
            if(pr.p != dataset.base){
                v.motivo = "la base figura en una coordenada que no es la suya";
                return v;
            }

        }else if(pr.tipo != 'V'){
            v.motivo = "la ruta tiene un punto de tipo desconocido";
            return v;
        }
    }

    // Todos los clientes deben ser visitados.
    for(int c = 1; c <= n; c++){
        if(visitas[c] == 0){
            v.motivo = "el cliente " + to_string(c) + " no fue visitado";
            return v;
        }
    }

    // 4. Validar el orden de servicio informado.
    if(s.orden.empty() || s.orden[0] != 0){
        v.motivo = "el orden de servicio no comienza en la base";
        return v;
    }

    vector<int> ordenSolver;

    for(int i = 1; i < (int)s.orden.size(); i++){
        int id = s.orden[i];

        if(id == 0){
            if(!dataset.retorna || i != (int)s.orden.size() - 1){
                v.motivo = "la base aparece en una posicion invalida del orden";
                return v;
            }
            continue;
        }

        if(id < 1 || id > n){
            v.motivo = "el orden contiene un cliente invalido";
            return v;
        }

        ordenSolver.push_back(id);
    }

    if(dataset.retorna && s.orden.back() != 0){
        v.motivo = "el orden de servicio no termina en la base";
        return v;
    }

    if(ordenRuta != ordenSolver){
        v.motivo = "el orden de clientes de la ruta no coincide con el informado";
        return v;
    }

    // 5. Validar tramos, calcular costo y consumo de bateria.
    double acumulado = 0;   // distancia volada desde la ultima recarga

    for(int i = 0; i + 1 < (int)ruta.size(); i++){
        if(!trayectoriaValida(dataset, ruta[i].p, ruta[i + 1].p)){
            v.motivo = "el tramo " + to_string(i + 1) + " cruza un obstaculo";
            return v;
        }

        double d = distancia(ruta[i].p, ruta[i + 1].p);

        v.costo += d;
        acumulado += d;
        v.maxSinRecarga = max(v.maxSinRecarga, acumulado);

        // Al llegar a una estacion, se recupera la autonomia.
        if(ruta[i + 1].tipo == 'E'){
            acumulado = 0;
        }
    }

    // 6. Comparar el costo calculado con el informado.
    if(fabs(v.costo - s.costo) > 1e-6 * max(1.0, v.costo)){
        v.motivo = "el costo informado no coincide con el de la ruta";
        return v;
    }

    // 7. Verificar autonomia. El 1e-6 es un margen para que un redondeo de los
    //    double no invalide una ruta que mide justo lo que da la bateria.
    if(v.maxSinRecarga > dataset.autonomia + 1e-6){
        v.motivo = "la ruta supera la autonomia maxima";
        return v;
    }

    v.valida = true;
    return v;
}
