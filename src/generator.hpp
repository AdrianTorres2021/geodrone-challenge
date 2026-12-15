#pragma once
#include <bits/stdc++.h>
#include "geometry.hpp"
#include "dataset.hpp"
#include "solver.hpp"   // para calcular la autonomia: grafo, greedy y busqueda binaria
using namespace std;
using namespace Geometry;

struct GeneradorConfig{
    string nombre = "dataset";
    string categoria = "small";
    string tipo = "aleatorio";   // aleatorio, agrupado (clientes en grupos), muros (obstaculos largos)

    double ancho, alto;

    int numObstaculos;
    int numEstaciones;
    int numClientes;

    // ancho y el alto de la caja delimitadora (rectangulo)
    double minTamObstaculo;
    double maxTamObstaculo;

    double obstaculoGap;   // separacion minima entre las cajas delimitadoras de los obstaculos
    double distMinPuntos;

    // la autonomia sale de: (minima necesaria) x (holgura sorteada entre estos dos valores)
    double minHolgura;
    double maxHolgura;

    int maxIntentos;

};

// Rangos de cada categoria (tabla del avance 1). Small pide al menos 1 estacion:
// como la base no recarga, sin estaciones no habria nada que planificar.
struct RangoCategoria{
    int minClientes, maxClientes;
    int minObstaculos, maxObstaculos;
    int minEstaciones, maxEstaciones;
    double lado;   // el mapa es un cuadrado lado x lado
};

RangoCategoria rangoDe(const string &categoria){
    if(categoria == "medium")  return {9, 30, 6, 20, 1, 5, 2000};
    if(categoria == "large")   return {31, 120, 21, 60, 3, 12, 4000};
    if(categoria == "extreme") return {121, 400, 61, 160, 8, 30, 8000};
    return {2, 8, 0, 5, 1, 2, 1000};   // small
}

/*
Arma la configuracion tipica de una categoria. Las cantidades salen al azar
dentro del rango (usando la seed), despues se pueden pisar a mano.
Mientras mas obstaculos lleva la categoria, mas chicos son respecto al mapa,
si no no entran todos.
*/
GeneradorConfig configPorCategoria(const string &categoria, const string &tipo, unsigned int seed){
    RangoCategoria r = rangoDe(categoria);
    mt19937_64 rng(seed);
    auto entre = [&](int a, int b){
        uniform_int_distribution<int> distribucion(a, b);   // entero uniforme en [a, b], sin el sesgo de usar %
        return distribucion(rng);
    };

    GeneradorConfig config;
    config.categoria = categoria;
    config.tipo = tipo;
    config.ancho = r.lado;
    config.alto = r.lado;
    config.numClientes = entre(r.minClientes, r.maxClientes);
    config.numObstaculos = entre(r.minObstaculos, r.maxObstaculos);
    config.numEstaciones = entre(r.minEstaciones, r.maxEstaciones);

    double minProporcion = 0.06, maxProporcion = 0.20;                                   // small
    if(categoria == "medium")  { minProporcion = 0.04;  maxProporcion = 0.15; }
    if(categoria == "large")   { minProporcion = 0.025; maxProporcion = 0.09; }
    if(categoria == "extreme") { minProporcion = 0.015; maxProporcion = 0.055; }
    config.minTamObstaculo = r.lado * minProporcion;
    config.maxTamObstaculo = r.lado * maxProporcion;

    config.obstaculoGap = r.lado * 0.01;
    config.distMinPuntos = r.lado * 0.005;
    config.minHolgura = 1.1;   // entre 10% y 60% por encima de la autonomia minima
    config.maxHolgura = 1.6;
    config.maxIntentos = 1000;
    return config;
}

class GeneradorDataset{
private:
    GeneradorConfig config;
    mt19937_64 generador;   // Mersenne Twister de 64 bits: misma seed = misma secuencia
    unsigned int seed;

    double randomReal(double min, double max){
        uniform_real_distribution<double> distribucion(min, max);
        return distribucion(generador);
    }

    // Coordenada entera al azar (ver la nota de geometry.hpp)
    double randomCoord(double min, double max){
        return round(randomReal(min, max));
    }

    bool comprobarDistPunto(Point &p, vector<Point>& ubicaciones){
        for(auto &x : ubicaciones){
            if(distancia(p, x) < config.distMinPuntos){
                return false;
            }
        }
        return true;
    }

    bool generarPunto(Dataset &dataset, Point &p, vector<Point>& ubicaciones){
        for(int i = 0; i < config.maxIntentos; i++){
            Point candidato( randomCoord(0, config.ancho), randomCoord(0, config.alto));
            if(!ubicacionValida(candidato, dataset)){
                continue;
            }

            if(!comprobarDistPunto(candidato, ubicaciones)){
                continue;
            }
            p = candidato;
            return true;
        }
        return false;
    }

    // Igual que generarPunto pero cerca de un centro (para el tipo "agrupado")
    bool generarPuntoCerca(Dataset &dataset, Point &p, vector<Point>& ubicaciones, Point centro, double radio){
        for(int i = 0; i < config.maxIntentos; i++){
            Point candidato( randomCoord(centro.x - radio, centro.x + radio), randomCoord(centro.y - radio, centro.y + radio));
            if(!ubicacionValida(candidato, dataset)){
                continue;
            }

            if(!comprobarDistPunto(candidato, ubicaciones)){
                continue;
            }
            p = candidato;
            return true;
        }
        return false;
    }


    bool rectangulosSeparados(vector<double>& r1, vector<double>& r2) {
        double gap = config.obstaculoGap;

        return (
            r1[2] + gap <= r2[0] ||
            r2[2] + gap <= r1[0] ||
            r1[3] + gap <= r2[1] ||
            r2[3] + gap <= r1[1]
        );
    }


    bool generarObstaculo(Dataset& dataset, vector<vector<double>>& rectangulos) {

        for(int i = 0; i < config.maxIntentos; i++){

            double ancho = randomCoord(config.minTamObstaculo, config.maxTamObstaculo);
            double alto = randomCoord(config.minTamObstaculo, config.maxTamObstaculo);

            if(config.tipo == "muros"){
                // un lado bien largo y el otro delgado, echado o parado al azar
                double largo = randomCoord(config.maxTamObstaculo * 1.5, config.maxTamObstaculo * 3);
                double fino = randomCoord(config.minTamObstaculo * 0.3, config.minTamObstaculo * 0.7);
                if(randomReal(0, 1) < 0.5){
                    ancho = largo; alto = fino;
                }else{
                    ancho = fino; alto = largo;
                }
            }

            double minX = 0, minY = 0;
            double maxX = config.ancho - ancho, maxY = config.alto - alto;

            if (maxX < minX || maxY < minY) {
                return false;
            }

            double x = randomCoord(minX, maxX);
            double y = randomCoord(minY, maxY);

            vector<double> rectangulo_actual = {x, y, x + ancho, y + alto};
            bool valido = true;

            for(auto& otro : rectangulos) {
                if (!rectangulosSeparados(rectangulo_actual, otro)) {
                    valido = false;
                    break;
                }
            }

            if(!valido) {
                continue;
            }

            vector<Point> puntos;
            double dx = ancho * 0.15;
            double dy = alto * 0.15;

            // Puntos en los extremos
            puntos.push_back({ randomCoord(x, x + dx), randomCoord(y, y + dy) });
            puntos.push_back({ randomCoord(x + ancho - dx, x + ancho), randomCoord(y, y + dy)});
            puntos.push_back({ randomCoord(x + ancho - dx, x + ancho), randomCoord(y + alto - dy, y + alto)});
            puntos.push_back({ randomCoord(x, x + dx), randomCoord(y + alto - dy, y + alto)});

            // Generamos 8 puntos adicionales.
            for (int k = 0; k < 8; ++k) {
                puntos.push_back({ randomCoord(x, x + ancho), randomCoord(y, y + alto)});
            }

            vector<Point> hull = convexHull(puntos);

            if (hull.size() < 3) {
                continue;
            }

            Polygon obstaculo = hull;

            dataset.obstaculos.push_back(obstaculo);
            rectangulos.push_back(rectangulo_actual);

            return true;
        }

        return false;
    }

    /*
    La autonomia no se sortea a ciegas, porque asi podia salir una mision imposible.
    1. Se toma el orden del vecino mas cercano.
    2. Busqueda binaria: la autonomia minima con la que ese orden se puede volar.
    3. Se le suma una holgura al azar y se redondea hacia arriba.
    Asi el dataset siempre tiene solucion (al menos ese orden) y la bateria
    queda lo bastante justa como para que haya que recargar.
    */
    bool calcularAutonomia(Dataset &dataset){
        Grafo g = construirGrafo(dataset);
        vector<vector<int>> previo;
        Energia e = prepararEnergia(dataset, g, previo);
        Matriz D = matrizClientes(e);

        for(auto &fila : D){
            for(double d : fila){
                if(d >= INF) return false;   // quedo un cliente sin camino: no deberia pasar con obstaculos separados
            }
        }

        Tour t = greedy(D, dataset.retorna);
        double minima = autonomiaMinima(e, t.orden);
        dataset.autonomia = ceil(minima * randomReal(config.minHolgura, config.maxHolgura));   // ceil redondea hacia arriba
        return true;
    }

public:
    GeneradorDataset(GeneradorConfig &config, unsigned int seed){
        this->config = config;
        this->seed = seed;
        this->generador = mt19937_64(seed);
    }

    bool generar(Dataset &dataset){
        Dataset tmp;
        tmp.nombre = config.nombre;
        tmp.categoria = config.categoria;
        tmp.tipo = config.tipo;
        tmp.ancho = config.ancho;
        tmp.alto = config.alto;
        tmp.seed = seed;
        tmp.velocidad = 10;
        tmp.retorna = true;


        //generar obstaculos
        vector<std::vector<double>> rectangulos;

        for(int i = 0; i < config.numObstaculos; ++i) {
            if(!generarObstaculo(tmp, rectangulos)) {
                return false;
            }
        }

        //preparar ubicaciones
        vector<Point> ubicaciones;

        //generar base
        Point base;
        if(!generarPunto(tmp, base, ubicaciones)){
            return false;
        }
        tmp.base = base;
        ubicaciones.push_back(base);

        //generar clientes
        if(config.tipo == "agrupado"){
            // primero los centros de los grupos, luego cada cliente cerca de un centro al azar
            int numGrupos = max(2, min(12, config.numClientes / 6));
            double radio = config.ancho / 12;
            vector<Point> centros;
            vector<Point> sinRestriccion;   // los centros no son ubicaciones reales, no ocupan sitio
            for(int i = 0; i < numGrupos; i++){
                Point centro;
                if(!generarPunto(tmp, centro, sinRestriccion)){
                    return false;
                }
                centros.push_back(centro);
            }
            for(int i = 0; i < config.numClientes; i++){
                Point cliente;
                Point centro = centros[(int)randomReal(0, numGrupos) % numGrupos];
                if(!generarPuntoCerca(tmp, cliente, ubicaciones, centro, radio)){
                    return false;
                }
                tmp.clientes.push_back(cliente);
                ubicaciones.push_back(cliente);
            }
        }else{
            for(int i = 0; i < config.numClientes; i++){
                Point cliente;
                if(!generarPunto(tmp, cliente, ubicaciones)){
                    return false;
                }
                tmp.clientes.push_back(cliente);
                ubicaciones.push_back(cliente);
            }
        }

        //generar estaciones
        for(int i = 0; i < config.numEstaciones; i++){
            Point estacion;
            if(!generarPunto(tmp, estacion, ubicaciones)){
                return false;
            }
            tmp.estaciones.push_back(estacion);
            ubicaciones.push_back(estacion);
        }

        if(!calcularAutonomia(tmp)){
            return false;
        }

        dataset = move(tmp);
        return true;
    }

};
