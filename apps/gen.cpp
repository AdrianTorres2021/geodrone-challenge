#include <bits/stdc++.h>
#include "generator.hpp"
#include "dataset.hpp"
#include "args.hpp"
using namespace std;

/*
Generador de datasets reproducibles.

    gen --lote datasets
        genera el lote oficial (10 small, 10 medium, 5 large y 3 extreme) y datasets/manifest.csv

    gen --categoria medium --seed 42 --salida datasets/extra.txt
        [--tipo aleatorio|agrupado|muros] [--clientes N] [--obstaculos M] [--estaciones S] [--nombre x]
        genera un solo dataset. Misma seed y mismos parametros = mismo dataset
*/

void mostrarDataset(Dataset &dataset){
    cout<< "========== DATASET ==========\n";
    cout<< "Nombre: " << dataset.nombre << " (" << dataset.categoria << ", " << dataset.tipo << ")\n";
    cout<< "Mapa: "<< dataset.ancho<< " x "<< dataset.alto << '\n';
    cout<< "Seed: " << dataset.seed << '\n';
    cout<< "Obstaculos: "<< dataset.obstaculos.size() << '\n';
    cout<< "Clientes: "<< dataset.clientes.size() << '\n';
    cout<< "Estaciones: "<< dataset.estaciones.size() << '\n';
    cout<< "Autonomia: "<< dataset.autonomia << '\n';
}

struct CasoLote{
    string categoria, tipo;
    int clientes, obstaculos;
    unsigned int seed;
};

bool generarLote(const string &carpeta){
    // Las cantidades estan puestas a mano para cubrir todo el rango de cada categoria
    vector<CasoLote> casos = {
        {"small", "aleatorio", 2, 0, 1001},   {"small", "aleatorio", 3, 1, 1002},
        {"small", "aleatorio", 4, 2, 1003},   {"small", "aleatorio", 5, 3, 1004},
        {"small", "agrupado", 5, 2, 1005},    {"small", "muros", 6, 3, 1006},
        {"small", "aleatorio", 6, 4, 1007},   {"small", "agrupado", 7, 4, 1008},
        {"small", "muros", 8, 3, 1009},       {"small", "aleatorio", 8, 5, 1010},
        {"medium", "aleatorio", 9, 6, 2001},  {"medium", "aleatorio", 10, 8, 2002},
        {"medium", "agrupado", 12, 10, 2003}, {"medium", "muros", 14, 6, 2004},
        {"medium", "aleatorio", 16, 12, 2005},{"medium", "agrupado", 18, 14, 2006},
        {"medium", "aleatorio", 20, 16, 2007},{"medium", "muros", 24, 8, 2008},
        {"medium", "agrupado", 27, 18, 2009}, {"medium", "aleatorio", 30, 20, 2010},
        {"large", "aleatorio", 31, 21, 3001}, {"large", "agrupado", 50, 30, 3002},
        {"large", "muros", 75, 25, 3003},     {"large", "aleatorio", 100, 50, 3004},
        {"large", "aleatorio", 120, 60, 3005},
        {"extreme", "aleatorio", 121, 61, 4001}, {"extreme", "agrupado", 250, 100, 4002},
        {"extreme", "aleatorio", 400, 160, 4003},
    };

    // filesystem (C++17): crear carpetas sin depender del sistema operativo
    for(string categoria : {"small", "medium", "large", "extreme"}){
        filesystem::create_directories(carpeta + "/" + categoria);
    }

    ofstream manifest(carpeta + "/manifest.csv");
    if(!manifest){
        return false;
    }
    manifest << "archivo,categoria,tipo,seed,clientes,obstaculos,estaciones,autonomia,mapa\n";

    map<string, int> contador;
    for(auto &caso : casos){
        int numero = ++contador[caso.categoria];
        string nombre = caso.categoria + "_" + (numero < 10 ? "0" : "") + to_string(numero);

        GeneradorConfig config = configPorCategoria(caso.categoria, caso.tipo, caso.seed);
        config.nombre = nombre;
        config.numClientes = caso.clientes;
        config.numObstaculos = caso.obstaculos;

        GeneradorDataset generador(config, caso.seed);
        Dataset dataset;
        if(!generador.generar(dataset)){
            cerr << "Error: no se pudo generar " << nombre << '\n';
            return false;
        }

        string archivo = caso.categoria + "/" + nombre + ".txt";
        if(!guardarDataset(carpeta + "/" + archivo, dataset)){
            cerr << "Error: no se pudo escribir " << archivo << '\n';
            return false;
        }
        manifest << archivo << ',' << dataset.categoria << ',' << dataset.tipo << ',' << dataset.seed << ','
                 << dataset.clientes.size() << ',' << dataset.obstaculos.size() << ','
                 << dataset.estaciones.size() << ',' << dataset.autonomia << ','
                 << dataset.ancho << 'x' << dataset.alto << '\n';
    }
    return true;
}

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    map<string, string> args = leerArgumentos(argc, argv);

    if(args.count("lote")){
        string carpeta = args["lote"];
        if(!generarLote(carpeta)){
            cerr << "Error: no se pudo generar el lote\n";
            return 1;
        }
        cout << "Lote generado en " << carpeta << " (ver manifest.csv)\n";
        return 0;
    }

    if(!args.count("salida")){
        cerr << "uso: gen --lote <carpeta>\n";
        cerr << "     gen --categoria small|medium|large|extreme --seed N --salida archivo.txt\n";
        cerr << "         [--tipo aleatorio|agrupado|muros] [--clientes N] [--obstaculos M] [--estaciones S] [--nombre x]\n";
        return 1;
    }

    string categoria = argTexto(args, "categoria", "small");
    string tipo = argTexto(args, "tipo", "aleatorio");
    unsigned int seed = (unsigned int)argNumero(args, "seed", 1);

    if(tipo != "aleatorio" && tipo != "agrupado" && tipo != "muros"){
        cerr << "Error: tipo desconocido " << tipo << '\n';
        return 1;
    }

    // Configurar el generador
    GeneradorConfig config = configPorCategoria(categoria, tipo, seed);
    config.nombre = argTexto(args, "nombre", categoria + "_seed" + to_string(seed));
    if(args.count("clientes"))   config.numClientes = (int)argNumero(args, "clientes", 0);
    if(args.count("obstaculos")) config.numObstaculos = (int)argNumero(args, "obstaculos", 0);
    if(args.count("estaciones")) config.numEstaciones = (int)argNumero(args, "estaciones", 0);

    // Crear generador
    GeneradorDataset generador(config, seed);

    // Generar dataset
    Dataset dataset;

    if(!generador.generar(dataset)) {
        cerr << "Error: no se pudo generar el dataset (no entran tantos obstaculos o puntos en el mapa)\n";
        return 1;
    }

    if(!guardarDataset(args["salida"], dataset)){
        cerr << "Error: no se pudo escribir " << args["salida"] << '\n';
        return 1;
    }

    cout<< "Dataset generado correctamente\n\n";
    mostrarDataset(dataset);
    cout<< "Guardado en: " << args["salida"] << '\n';

    return 0;
}
