#pragma once

#include <bits/stdc++.h>
using namespace std;


namespace Geometry{

struct Point{
    double x, y;

    Point() : x(0), y(0){}
    Point(double x, double y): x(x), y(y){}

    Point operator+(const Point &p) const{
        return {x + p.x, y + p.y};
    }

    Point operator-(const Point &p) const{
        return {x - p.x, y - p.y};
    }

    Point operator*(double e) const{
        return {x * e, y * e};
    }

    Point operator/(double e)const{
        return {x / e, y / e};
    }

    bool operator==(const Point& p) const {
        return x == p.x && y == p.y;
    }

    bool operator!=(const Point& p) const {
        return !(*this == p);
    }
};

/*
Producto punto
A = (ax, ay)
B = (bx, by)

A B = ax * bx + ay * by;

si dos vectores son perpendiculares el producto punto es 0

*/
double dot(const Point &a, const Point &b){
    return a.x * b.x + a.y * b.y;
}

/*
Distancia euclidiana entre dos vectores
*/
double distancia(const Point &A, const Point &B){
    //return sqrt((A.x - B.x)*(A.x - B.x) + (A.y - B.y)*(A.y - B.y));
    return hypot(A.x - B.x , A.y - B.y);   // hypot(dx, dy) = sqrt(dx*dx + dy*dy) pero sin overflow
}

/*
Producto cruz (cross-product) entre dos vectores
- Resultado positivo: giro antihorario
- Resultado negativo: giro horario
- Resultado cero: vectores colineales

A = (a.x, a.y)
B = (b.x, b.y)

M = |a.x  a.y|
    |b.x  b.y|

A x B = det(M)
*/
double cross(Point a, Point b){
    return a.x * b.y - a.y * b.x;
}

double cross(Point a, Point b, Point c) {
    return cross(b - a, c - a);
}

/*
1  -> sentido antihorario
-1 -> sentido horario
0  -> colineales
*/
int orientacion(const Point &a, const Point &b, const Point &c){
    double res = cross(b - a, c - a);

    if(res > 0){
        return 1;
    }else if(res < 0){
        return -1;
    }else{
        return 0;
    }
}


// p esta sobre el segmento ab (incluye los extremos)
bool sobreSegmento(Point a, Point b, Point p){
	if(orientacion(a, b, p) != 0){
		return false;
	}

	return p.x >= min(a.x, b.x) &&
	       p.x <= max(a.x, b.x) &&
		   p.y >= min(a.y, b.y) &&
		   p.y <= max(a.y, b.y);
}

// interseccion propia: se cortan en un punto que no es extremo de ninguno
bool cruceEstricto(const Point &a, const Point &b, const Point &c, const Point &d){
	int o1 = orientacion(a, b, c);
	int o2 = orientacion(a, b, d);
	int o3 = orientacion(c, d, a);
	int o4 = orientacion(c, d, b);
	return o1 * o2 < 0 && o3 * o4 < 0;
}

bool segmentosIntersectan(const Point &a, const Point &b, const Point &c, const Point &d){
	// interseccion propia
	if(cruceEstricto(a, b, c, d)){
		return true;
	}

	// a ---- c ---- b
	if(sobreSegmento(a, b, c)){
		return true;
	}
	if(sobreSegmento(a, b, d)){
		return true;
	}
	if(sobreSegmento(c, d, a)){
		return true;
	}
	if(sobreSegmento(c, d, b)){
		return true;
	}
	return false;
}


using Polygon = vector<Point>;

enum UbicacionPunto{
    FUERA,
    DENTRO,
    BORDE
};

// Ray casting: sirve para cualquier poligono simple, no solo convexos
int puntoDentroPoligono(Polygon &poligono, Point p){
    bool dentro = false;
    int n = poligono.size();
    for(int i = 0; i < n; i++){
        Point a = poligono[i];
        Point b = poligono[(i + 1) % n];

        if(sobreSegmento(a ,b, p)){
            return BORDE;
        }

        // el lado cruza la horizontal que pasa por p
        if((a.y > p.y) != (b.y > p.y)){
            double x = a.x + (p.y - a.y) * (b.x-a.x)/(b.y-a.y);

            if(p.x < x){
                dentro = !dentro;
            }
        }
    }

    if(dentro){
        return DENTRO;
    }else{
        return FUERA;
    }
}

/*
Formula del area de Gauss (shoelace). Devuelve el DOBLE del area con signo:
positivo si los vertices van en antihorario, negativo si van en horario.
*/
double area2(Polygon &poly){
    double suma = 0;
    int n = poly.size();
    for(int i = 0; i < n; i++){
        suma += cross(poly[i], poly[(i + 1) % n]);
    }
    return suma;
}

// Un poligono es simple si sus lados no se cruzan entre si
bool poligonoSimple(Polygon &poly){
    int n = poly.size();
    if(n < 3 || area2(poly) == 0){
        return false;
    }
    for(int i = 0; i < n; i++){
        for(int j = i + 1; j < n; j++){
            // los lados vecinos comparten un vertice, esos no cuentan
            if(j == i + 1 || (i == 0 && j == n - 1)){
                continue;
            }
            if(segmentosIntersectan(poly[i], poly[(i + 1) % n], poly[j], poly[(j + 1) % n])){
                return false;
            }
        }
    }
    return true;
}

/*
Dice si el segmento AB pasa por el INTERIOR del poligono.
Tocar el borde (rozar un vertice o ir pegado a un lado) no cuenta como cruzar.

1. Si A o B estan dentro -> cruza.
2. Si AB corta de verdad algun lado (cruce estricto) -> cruza.
3. Si no, AB solo puede tocar el borde en sus extremos o en vertices del
   poligono. Partimos AB en esos puntos y revisamos el punto medio de cada
   tramo: si alguno cae dentro, cruza. Esto atrapa el caso de la diagonal
   que une dos vertices pasando por adentro.

*/
bool segmentCrossesInterior(Polygon &poly, Point a, Point b) {

    if(puntoDentroPoligono(poly, a) == DENTRO ||
       puntoDentroPoligono(poly, b) == DENTRO){
        return true;
    }

    // Segmento degenerado: un solo punto.
    if(a.x == b.x && a.y == b.y) {
        return false;
    }

    int n = poly.size();
    for(int i = 0; i < n; i++) {
        if(cruceEstricto(a, b, poly[i], poly[(i + 1) % n])){
            return true;
        }
    }

    // Puntos donde AB toca el borde
    vector<Point> cortes = {a, b};
    for(auto &v : poly) {
        if(sobreSegmento(a, b, v)){
            cortes.push_back(v);
        }
    }

    // Ordenarlos a lo largo de AB: la proyeccion (producto punto) crece de A hacia B
    Point r = b - a;
    sort(cortes.begin(), cortes.end(), [&](const Point &p, const Point &q) {
        return dot(p - a, r) < dot(q - a, r);
    });

    // Examinar cada tramo entre cortes.
    for(int i = 1; i < (int)cortes.size(); i++) {
        Point mid = (cortes[i - 1] + cortes[i]) / 2.0;   // con enteros termina en .0 o .5, es exacto

        if(puntoDentroPoligono(poly, mid) == DENTRO) {
            return true;
        }
    }

    return false;
}

// Andrew Monotone Chain: O(n log n). Devuelve el hull en antihorario
vector<Point> convexHull(vector<Point> puntos) {

    if(puntos.size() <= 1) {
        return puntos;
    }

    // Ordenar por coordenadas.
    sort(puntos.begin(), puntos.end(),
         [](const Point &a, const Point &b) {
             if(a.x != b.x) {
                 return a.x < b.x;
             }
             return a.y < b.y;
         });

    // Eliminar puntos duplicados.
    puntos.erase(unique(puntos.begin(), puntos.end()), puntos.end());   // unique solo junta los repetidos al final, erase los borra

    if(puntos.size() <= 1) {
        return puntos;
    }

    vector<Point> hull;

    // Construir parte inferior.
    for(Point p : puntos) {
        while(hull.size() >= 2 && cross(hull[hull.size() - 2], hull.back(), p) <= 0) {
            hull.pop_back();
        }
        hull.push_back(p);
    }

    // Construir parte superior.
    int tamInferior = hull.size();
    for(int i = puntos.size() - 2; i >= 0; i--) {
        Point p = puntos[i];
        while((int)hull.size() > tamInferior && cross(hull[hull.size() - 2], hull.back(), p) <= 0) {
            hull.pop_back();
        }
        hull.push_back(p);
    }
    hull.pop_back();
    return hull;
}


}
