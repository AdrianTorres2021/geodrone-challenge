#pragma once

#include <bits/stdc++.h>
#include "geometry.hpp"
#include "dataset.hpp"
#include "solution.hpp"
using namespace std;
using namespace Geometry;

/*
Dibuja el mapa y la ruta en un archivo SVG (se abre con cualquier navegador).
Es solo para las capturas del informe, el resultado oficial es el del motor.
*/
bool exportarSVG(const string &ruta, Dataset &dataset, Solucion &s){
    ofstream svg(ruta);
    if(!svg){
        return false;
    }

    double lienzo = 760, margen = 40, cabecera = 46;   // medidas en pixeles
    double escala = lienzo / max(dataset.ancho, dataset.alto);

    // En SVG la Y crece hacia abajo, por eso se invierte
    auto X = [&](double x){ return margen + x * escala; };
    auto Y = [&](double y){ return cabecera + margen + (dataset.alto - y) * escala; };

    double W = dataset.ancho * escala + 2 * margen;
    double H = dataset.alto * escala + 2 * margen + cabecera;

    svg << fixed << setprecision(1);
    svg << "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" << W << "\" height=\"" << H
        << "\" viewBox=\"0 0 " << W << " " << H << "\" font-family=\"Arial, sans-serif\">\n";
    svg << "<rect width=\"100%\" height=\"100%\" fill=\"#ffffff\"/>\n";

    // titulo
    svg << "<text x=\"" << margen << "\" y=\"22\" font-size=\"15\" font-weight=\"bold\">"
        << dataset.nombre << " - " << s.algoritmo << " - " << s.estado << "</text>\n";
    svg << "<text x=\"" << margen << "\" y=\"40\" font-size=\"12\" fill=\"#555555\">costo " << s.costo
        << " | clientes " << dataset.clientes.size() << " | obstaculos " << dataset.obstaculos.size()
        << " | estaciones " << dataset.estaciones.size() << "</text>\n";

    // borde del mapa
    svg << "<rect x=\"" << X(0) << "\" y=\"" << Y(dataset.alto) << "\" width=\"" << dataset.ancho * escala
        << "\" height=\"" << dataset.alto * escala << "\" fill=\"none\" stroke=\"#cccccc\"/>\n";

    // obstaculos
    for(auto &poly : dataset.obstaculos){
        svg << "<polygon points=\"";
        for(auto &p : poly){
            svg << X(p.x) << "," << Y(p.y) << " ";
        }
        svg << "\" fill=\"#f2c4c4\" stroke=\"#b23b3b\" stroke-width=\"1.2\"/>\n";
    }

    // ruta
    if(s.ruta.size() >= 2){
        svg << "<polyline points=\"";
        for(auto &pr : s.ruta){
            svg << X(pr.p.x) << "," << Y(pr.p.y) << " ";
        }
        svg << "\" fill=\"none\" stroke=\"#1f6feb\" stroke-width=\"2\"/>\n";
    }

    // estaciones: cuadrados verdes
    for(auto &p : dataset.estaciones){
        svg << "<rect x=\"" << X(p.x) - 5 << "\" y=\"" << Y(p.y) - 5
            << "\" width=\"10\" height=\"10\" fill=\"#2da44e\"/>\n";
    }

    // clientes: circulos con su numero
    for(int i = 0; i < (int)dataset.clientes.size(); i++){
        Point p = dataset.clientes[i];
        svg << "<circle cx=\"" << X(p.x) << "\" cy=\"" << Y(p.y)
            << "\" r=\"5\" fill=\"#ffffff\" stroke=\"#222222\" stroke-width=\"1.6\"/>\n";
        svg << "<text x=\"" << X(p.x) + 7 << "\" y=\"" << Y(p.y) - 6 << "\" font-size=\"11\">C" << i + 1 << "</text>\n";
    }

    // base: rombo naranja
    svg << "<path d=\"M " << X(dataset.base.x) << " " << Y(dataset.base.y) - 8 << " l 8 8 l -8 8 l -8 -8 z\""
        << " fill=\"#f59e0b\" stroke=\"#92400e\"/>\n";
    svg << "<text x=\"" << X(dataset.base.x) + 10 << "\" y=\"" << Y(dataset.base.y) + 14
        << "\" font-size=\"11\" font-weight=\"bold\" fill=\"#92400e\">Base</text>\n";

    svg << "</svg>\n";
    return true;
}
