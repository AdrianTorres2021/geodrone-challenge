#pragma once

#include <bits/stdc++.h>
#include "geometry.hpp"
using namespace std;
using namespace Geometry;


struct Dataset{
    string nombre = "sin_nombre";
    string categoria = "small";   // small, medium, large, extreme
    string tipo = "manual";       // aleatorio, agrupado, muros, especial, manual

    double ancho = 0, alto = 0;
    unsigned int seed = 0;

    double autonomia = 0;   // distancia maxima que puede volar el dron sin recargar
    double velocidad = 1;
    bool retorna = true;    // el dron vuelve a la base al terminar

    vector<Point> clientes;
    vector<Point> estaciones;
    vector<Polygon> obstaculos;

    Point base;

    // Puntos de interes: 0 = base, 1..n = clientes, despues las estaciones
    int numPuntos(){
        return 1 + clientes.size() + estaciones.size();
    }

    Point punto(int i){
        int n = clientes.size();
        if(i == 0) return base;
        if(i <= n) return clientes[i - 1];
        return estaciones[i - 1 - n];
    }

    // 'B' base, 'C' cliente, 'E' estacion
    char tipoPunto(int i){
        if(i == 0) return 'B';
        if(i <= (int)clientes.size()) return 'C';
        return 'E';
    }
};

// Limites tipo juez para cada categoria (los definimos en el avance 1)
struct Limites{
    double tiempoMs;
    double memoriaMiB;
};

Limites limitesDe(const string &categoria){
    if(categoria == "medium")  return {4000, 256};
    if(categoria == "large")   return {8000, 512};
    if(categoria == "extreme") return {15000, 1024};
    return {2000, 256};   // small y casos especiales
}


bool pointInMap(Point& p, Dataset& dataset){
    if(p.x >= 0 && p.x <= dataset.ancho && p.y >= 0 && p.y <= dataset.alto){
        return true;
    }else{
        return false;
    }
}

// Punto dentro del mapa
// Comprobar que el punto no este dentro de ningun obstaculo --> punteoDentroPoligono
//int puntoDentroPoligono(Polygon &poligono, Point p)
//    FUERA, DENTRO, BORDE
bool ubicacionValida(Point&p, Dataset& dataset){
    if(!(pointInMap(p, dataset))){
        return false;
    }
    for(auto &x : dataset.obstaculos){
        if(puntoDentroPoligono(x, p) != FUERA){
            return false;
        }
    }
    return true;
}

bool esEntero(double v){
    return v == floor(v);
}

/*
Revisa que el dataset tenga sentido antes de usarlo:
- mapa, autonomia y velocidad positivos
- coordenadas enteras (la geometria exacta depende de eso)
- cada obstaculo es un poligono simple con area
- base, clientes y estaciones dentro del mapa y fuera de los obstaculos
*/
bool validarDataset(Dataset& dataset, string &error){
    if(dataset.ancho <= 0 || dataset.alto <= 0){
        error = "el mapa debe tener ancho y alto positivos";
        return false;
    }
    if(dataset.autonomia <= 0 || dataset.velocidad <= 0){
        error = "la autonomia y la velocidad deben ser positivas";
        return false;
    }

    for(int i = 0; i < (int)dataset.obstaculos.size(); i++){
        Polygon &poly = dataset.obstaculos[i];
        for(auto &v : poly){
            if(!esEntero(v.x) || !esEntero(v.y)){
                error = "el obstaculo " + to_string(i + 1) + " tiene coordenadas no enteras";
                return false;
            }
        }
        if(!poligonoSimple(poly)){
            error = "el obstaculo " + to_string(i + 1) + " no es un poligono valido";
            return false;
        }
    }

    for(int i = 0; i < dataset.numPuntos(); i++){
        Point p = dataset.punto(i);
        string nombre = string(1, dataset.tipoPunto(i)) + to_string(i);   // string(1, c) convierte un char a string
        if(!esEntero(p.x) || !esEntero(p.y)){
            error = "la ubicacion " + nombre + " tiene coordenadas no enteras";
            return false;
        }
        if(!ubicacionValida(p, dataset)){
            error = "la ubicacion " + nombre + " esta fuera del mapa o toca un obstaculo";
            return false;
        }
    }
    return true;
}

// El generador nunca superpone obstaculos, pero un dataset hecho a mano si podria
bool hayObstaculosSuperpuestos(Dataset& dataset){
    int m = dataset.obstaculos.size();
    for(int i = 0; i < m; i++){
        for(int j = i + 1; j < m; j++){
            Polygon &a = dataset.obstaculos[i];
            Polygon &b = dataset.obstaculos[j];
            for(auto &v : a){
                if(puntoDentroPoligono(b, v) == DENTRO) return true;
            }
            for(auto &v : b){
                if(puntoDentroPoligono(a, v) == DENTRO) return true;
            }
            for(int u = 0; u < (int)a.size(); u++){
                for(int v = 0; v < (int)b.size(); v++){
                    if(cruceEstricto(a[u], a[(u + 1) % a.size()], b[v], b[(v + 1) % b.size()])){
                        return true;
                    }
                }
            }
        }
    }
    return false;
}

/*
Formato del archivo (las lineas con # son comentarios):

NOMBRE small_01
CATEGORIA small
TIPO aleatorio
SEED 1001
MAPA 1000 1000
AUTONOMIA 2120
VELOCIDAD 10
RETORNA 1
BASE
90 228
CLIENTES
2
135 39
509 253
ESTACIONES
1
400 400
OBSTACULOS
1
4 40 40 60 40 60 60 40 60      <- cantidad de vertices y luego x y de cada uno
*/
bool cargarDataset(const string &ruta, Dataset& dataset, string &error){
    ifstream archivo(ruta);
    if(!archivo){
        error = "no se pudo abrir " + ruta;
        return false;
    }

    // Juntamos todas las palabras del archivo, saltando los comentarios
    vector<string> palabras;
    string linea;
    while(getline(archivo, linea)){
        size_t pos = linea.find('#');
        if(pos != string::npos){   // npos es lo que devuelve find cuando no encuentra nada
            linea = linea.substr(0, pos);
        }
        stringstream ss(linea);
        string palabra;
        while(ss >> palabra){
            palabras.push_back(palabra);
        }
    }

    int i = 0;
    int total = palabras.size();
    bool ok = true;

    auto leerTexto = [&](string &valor){
        if(i >= total){ ok = false; return; }
        valor = palabras[i++];
    };
    auto leerNumero = [&](double &valor){
        if(i >= total){ ok = false; return; }
        try{
            valor = stod(palabras[i++]);   // stod = string to double, lanza excepcion si no es un numero
        }catch(...){
            ok = false;
        }
    };
    auto leerPuntos = [&](vector<Point> &destino){
        double cantidad = 0;
        leerNumero(cantidad);
        for(int k = 0; ok && k < cantidad; k++){
            Point p;
            leerNumero(p.x);
            leerNumero(p.y);
            destino.push_back(p);
        }
    };

    Dataset tmp;
    while(ok && i < total){
        string clave = palabras[i++];
        double valor = 0;

        if(clave == "NOMBRE"){
            leerTexto(tmp.nombre);
        }else if(clave == "CATEGORIA"){
            leerTexto(tmp.categoria);
        }else if(clave == "TIPO"){
            leerTexto(tmp.tipo);
        }else if(clave == "SEED"){
            leerNumero(valor);
            tmp.seed = (unsigned int)valor;
        }else if(clave == "MAPA"){
            leerNumero(tmp.ancho);
            leerNumero(tmp.alto);
        }else if(clave == "AUTONOMIA"){
            leerNumero(tmp.autonomia);
        }else if(clave == "VELOCIDAD"){
            leerNumero(tmp.velocidad);
        }else if(clave == "RETORNA"){
            leerNumero(valor);
            tmp.retorna = (valor != 0);
        }else if(clave == "BASE"){
            leerNumero(tmp.base.x);
            leerNumero(tmp.base.y);
        }else if(clave == "CLIENTES"){
            leerPuntos(tmp.clientes);
        }else if(clave == "ESTACIONES"){
            leerPuntos(tmp.estaciones);
        }else if(clave == "OBSTACULOS"){
            double cantidad = 0;
            leerNumero(cantidad);
            for(int k = 0; ok && k < cantidad; k++){
                Polygon poly;
                leerPuntos(poly);
                tmp.obstaculos.push_back(poly);
            }
        }else{
            error = ruta + ": palabra desconocida '" + clave + "'";
            return false;
        }
    }

    if(!ok){
        error = ruta + ": archivo incompleto o con un valor que no es numero";
        return false;
    }

    dataset = move(tmp);
    return true;
}

bool guardarDataset(const string &ruta, Dataset& dataset){
    ofstream archivo(ruta);
    if(!archivo){
        return false;
    }

    archivo << "# GeoDrone Challenge - dataset\n";
    archivo << "NOMBRE " << dataset.nombre << '\n';
    archivo << "CATEGORIA " << dataset.categoria << '\n';
    archivo << "TIPO " << dataset.tipo << '\n';
    archivo << "SEED " << dataset.seed << '\n';
    // las coordenadas son enteras: las pasamos a long long para que no salgan como 1e+03
    archivo << "MAPA " << (long long)dataset.ancho << ' ' << (long long)dataset.alto << '\n';
    archivo << "AUTONOMIA " << (long long)dataset.autonomia << '\n';
    archivo << "VELOCIDAD " << dataset.velocidad << '\n';
    archivo << "RETORNA " << (dataset.retorna ? 1 : 0) << '\n';

    archivo << "BASE\n";
    archivo << (long long)dataset.base.x << ' ' << (long long)dataset.base.y << '\n';

    archivo << "CLIENTES\n" << dataset.clientes.size() << '\n';
    for(auto &p : dataset.clientes){
        archivo << (long long)p.x << ' ' << (long long)p.y << '\n';
    }

    archivo << "ESTACIONES\n" << dataset.estaciones.size() << '\n';
    for(auto &p : dataset.estaciones){
        archivo << (long long)p.x << ' ' << (long long)p.y << '\n';
    }

    archivo << "OBSTACULOS\n" << dataset.obstaculos.size() << '\n';
    for(auto &poly : dataset.obstaculos){
        archivo << poly.size();
        for(auto &p : poly){
            archivo << ' ' << (long long)p.x << ' ' << (long long)p.y;
        }
        archivo << '\n';
    }
    return true;
}
