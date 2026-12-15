#pragma once

#include <bits/stdc++.h>
using namespace std;

/*
Lee los argumentos de consola con la forma  --clave valor
Una clave sin valor (ej: --silencioso) queda guardada con "1".
*/
map<string, string> leerArgumentos(int argc, char** argv){
    map<string, string> args;
    for(int i = 1; i < argc; i++){
        string clave = argv[i];
        if(clave.substr(0, 2) != "--") continue;
        clave = clave.substr(2);

        bool tieneValor = (i + 1 < argc) && string(argv[i + 1]).substr(0, 2) != "--";
        if(tieneValor){
            args[clave] = argv[++i];
        }else{
            args[clave] = "1";
        }
    }
    return args;
}

string argTexto(map<string, string> &args, const string &clave, const string &defecto){
    if(args.count(clave)) return args[clave];
    return defecto;
}

double argNumero(map<string, string> &args, const string &clave, double defecto){
    if(!args.count(clave)) return defecto;
    try{
        return stod(args[clave]);
    }catch(...){
        return defecto;
    }
}
