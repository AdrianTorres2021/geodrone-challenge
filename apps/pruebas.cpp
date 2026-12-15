#include "planner.hpp"   // primero (trae metrics.hpp con windows.h)
#include <bits/stdc++.h>
#include "geometry.hpp"
#include "dataset.hpp"
#include "generator.hpp"
#include "graph.hpp"
#include "energy.hpp"
#include "solver.hpp"
#include "solution.hpp"
#include "validator.hpp"
using namespace std;
using namespace Geometry;

/*
Pruebas del proyecto.    pruebas [carpeta_datasets]

La idea es no confiar en un solo algoritmo sino cruzar dos que hagan lo mismo
por caminos distintos:
    - geometria: casos chicos con respuesta conocida (incluye los de borde)
    - casos especiales: resultado calculado a mano
    - Dijkstra vs Floyd-Warshall
    - recargas de un orden: planificarRecargas vs probar todas las combinaciones
    - backtracking con bateria vs fuerza bruta sobre todas las permutaciones
    - busqueda binaria: con la autonomia minima se puede, con un poco menos no
    - el validador tiene que aceptar rutas buenas y rechazar rutas trucadas
    - el generador siempre entrega datasets que se pueden resolver
Sale con codigo 0 si pasa todo y 1 si algo falla.
*/

int totalPruebas = 0;
int fallidas = 0;

void comprobar(bool condicion, const string &descripcion){
    totalPruebas++;
    if(!condicion){
        fallidas++;
        cout << "  FALLA: " << descripcion << '\n';
    }
}

// comparar doubles con tolerancia relativa (nunca con ==)
bool casiIgual(double a, double b, double tolerancia = 1e-6){
    return fabs(a - b) <= tolerancia * max(1.0, fabs(b));
}

vector<string> ALGORITMOS = {"backtracking", "heldkarp", "greedy", "2opt", "random"};

/*
Version ingenua para comprobar planificarRecargas: prueba a lo bruto todas las
formas de intercalar estaciones en un orden dado (sin repetir estacion dentro
de un mismo tramo) y se queda con la mas barata. Solo sirve con pocas estaciones.
*/
void recargasIngenuo(Energia &e, vector<int> &orden, int k, int punto, double bateria, double costo, int usadas, double &mejor){
    if(k == (int)orden.size() - 1){
        mejor = min(mejor, costo);   // se llego al ultimo punto del orden
        return;
    }

    // ir directo al siguiente punto del orden
    int destino = orden[k + 1];
    double d = e.dist[punto][destino];
    if(d <= bateria + TOL){
        recargasIngenuo(e, orden, k + 1, destino, bateria - d, costo + d, 0, mejor);
    }

    // o pasar antes por una estacion que no se haya usado en este tramo
    for(int a = 0; a < e.s; a++){
        if(usadas & (1 << a)) continue;
        double da = e.dist[punto][e.n + 1 + a];
        if(da <= bateria + TOL){
            recargasIngenuo(e, orden, k, e.n + 1 + a, e.autonomia, costo + da, usadas | (1 << a), mejor);
        }
    }
}

// Fuerza bruta con bateria: todas las permutaciones, cada una con sus mejores recargas.
// Devuelve INF si ningun orden se puede volar
double fuerzaBrutaBateria(Energia &e, bool retorna){
    vector<int> perm(e.n);
    iota(perm.begin(), perm.end(), 1);

    double mejor = INF;
    do{
        vector<int> orden = {0};
        for(int v : perm) orden.push_back(v);
        if(retorna && e.n > 0) orden.push_back(0);

        vector<int> paradas;
        double costo;
        if(planificarRecargas(e, orden, paradas, costo)){
            mejor = min(mejor, costo);
        }
    }while(next_permutation(perm.begin(), perm.end()));
    return mejor;
}

void pruebasGeometria(){
    cout << "[Geometria]\n";

    // ejemplos de la clase de geometria
    comprobar(orientacion({0, 0}, {4, 4}, {1, 2}) == 1, "orientacion antihoraria");
    comprobar(orientacion({0, 0}, {4, 4}, {2, 1}) == -1, "orientacion horaria");
    comprobar(orientacion({0, 0}, {4, 4}, {2, 2}) == 0, "orientacion colineal");
    comprobar(casiIgual(distancia({2, 3}, {5, 7}), 5), "distancia 3-4-5");
    comprobar(segmentosIntersectan({1, 1}, {4, 4}, {1, 4}, {4, 1}), "segmentos en cruz");
    comprobar(!segmentosIntersectan({0, 0}, {1, 1}, {2, 2}, {3, 3}), "colineales separados");
    comprobar(segmentosIntersectan({0, 0}, {2, 2}, {1, 1}, {3, 3}), "colineales solapados");
    comprobar(segmentosIntersectan({0, 0}, {2, 0}, {2, 0}, {2, 5}), "se tocan en un extremo");
    comprobar(!cruceEstricto({0, 0}, {2, 0}, {2, 0}, {2, 5}), "tocarse en un extremo no es cruce estricto");
    comprobar(cruceEstricto({1, 1}, {4, 4}, {1, 4}, {4, 1}), "la cruz si es cruce estricto");
    comprobar(!segmentosIntersectan({0, 0}, {4, 0}, {0, 1}, {4, 1}), "paralelos");

    // convex hull: el ejemplo de clase
    vector<Point> hull = convexHull({{0, 3}, {2, 2}, {1, 1}, {2, 1}, {3, 0}, {0, 0}, {3, 3}});
    comprobar(hull.size() == 4, "convex hull del ejemplo tiene 4 vertices");
    comprobar(hull.size() == 4 && hull[0] == Point(0, 0) && hull[1] == Point(3, 0) && hull[2] == Point(3, 3) && hull[3] == Point(0, 3),
              "convex hull en antihorario");
    comprobar(area2(hull) == 18, "area del cuadrado 3x3 (el doble es 18)");
    comprobar(poligonoSimple(hull), "el cuadrado es un poligono simple");
    Polygon cruzado = {{0, 0}, {4, 4}, {4, 0}, {0, 4}};
    comprobar(!poligonoSimple(cruzado), "poligono con lados cruzados");

    // punto en poligono
    Polygon cuadrado = {{1, 1}, {3, 1}, {3, 3}, {1, 3}};
    comprobar(puntoDentroPoligono(cuadrado, {2, 2}) == DENTRO, "punto adentro");
    comprobar(puntoDentroPoligono(cuadrado, {1, 2}) == BORDE, "punto sobre un lado");
    comprobar(puntoDentroPoligono(cuadrado, {3, 3}) == BORDE, "punto en un vertice");
    comprobar(puntoDentroPoligono(cuadrado, {0, 2}) == FUERA, "punto afuera");
    comprobar(puntoDentroPoligono(cuadrado, {5, 1}) == FUERA, "punto afuera alineado con un lado");

    // poligono no convexo (una U): el hueco de la U esta FUERA
    Polygon u = {{80, 50}, {160, 50}, {160, 150}, {140, 150}, {140, 70}, {100, 70}, {100, 150}, {80, 150}};
    comprobar(poligonoSimple(u), "la U es un poligono simple");
    comprobar(puntoDentroPoligono(u, {120, 100}) == FUERA, "el hueco de la U esta afuera");
    comprobar(puntoDentroPoligono(u, {90, 100}) == DENTRO, "el brazo de la U esta adentro");
    comprobar(segmentCrossesInterior(u, {120, 100}, {120, 20}), "salir de la U por abajo cruza la base de la U");
    comprobar(!segmentCrossesInterior(u, {120, 100}, {120, 180}), "salir de la U por arriba esta libre");
    comprobar(!segmentCrossesInterior(u, {100, 150}, {140, 150}), "cruzar la boca de la U esta libre");
    comprobar(segmentCrossesInterior(u, {80, 150}, {100, 70}), "atajo por dentro del brazo");

    // validacion de trayectorias contra el cuadrado [1,3] x [1,3]
    comprobar(segmentCrossesInterior(cuadrado, {0, 2}, {4, 2}), "atraviesa el obstaculo");
    comprobar(!segmentCrossesInterior(cuadrado, {0, 0}, {4, 0}), "pasa lejos");
    comprobar(!segmentCrossesInterior(cuadrado, {0, 1}, {4, 1}), "va pegado a un lado");
    comprobar(segmentCrossesInterior(cuadrado, {0, 0}, {4, 4}), "pasa por dos vertices opuestos (diagonal)");
    comprobar(segmentCrossesInterior(cuadrado, {1, 1}, {3, 3}), "une dos vertices opuestos");
    comprobar(!segmentCrossesInterior(cuadrado, {1, 1}, {3, 1}), "une dos vertices vecinos (un lado)");
    comprobar(!segmentCrossesInterior(cuadrado, {0, 2}, {1, 2}), "termina tocando un lado desde afuera");
    comprobar(segmentCrossesInterior(cuadrado, {0, 4}, {2, 2}), "termina adentro");
    comprobar(!segmentCrossesInterior(cuadrado, {0, 0}, {1, 1}), "llega a un vertice desde afuera");
    comprobar(!segmentCrossesInterior(cuadrado, {0, 2}, {2, 0}), "roza un vertice sin entrar");
    comprobar(segmentCrossesInterior(cuadrado, {0, 3}, {3, 0}), "corta una esquina por adentro");
    comprobar(segmentCrossesInterior(cuadrado, {0, 2}, {100, 2}), "segmento largo que recorta el obstaculo");
    comprobar(segmentCrossesInterior(cuadrado, {1, 2}, {3, 2}), "une dos lados por adentro");
    comprobar(segmentCrossesInterior(cuadrado, {2, 2}, {2, 2}), "un solo punto adentro");
    comprobar(!segmentCrossesInterior(cuadrado, {3, 0}, {3, 4}), "recorre un lado y sigue de largo");
}

void pruebasCasosEspeciales(const string &carpeta){
    cout << "[Casos especiales]\n";

    struct Caso{
        string archivo;
        string estado;     // lo que tiene que decir el backtracking
        double costo;      // costo optimo calculado a mano
        int recargas;
        int inalcanzable;  // cliente que debe figurar como inalcanzable (0 = ninguno)
    };
    vector<Caso> casos = {
        {"esp_01_sin_obstaculos", "OPTIMO", 400, 0, 0},
        {"esp_02_muro", "OPTIMO", 4 * sqrt(40.0 * 40 + 50 * 50) + 40, 0, 0},
        {"esp_03_tangente", "OPTIMO", 200, 0, 0},
        {"esp_04_diagonal", "OPTIMO", 4 * sqrt(60.0 * 60 + 40 * 40), 0, 0},
        {"esp_05_cliente_encerrado", "INFACTIBLE", 0, 0, 1},
        {"esp_06_greedy_adverso", "OPTIMO", 1300, 0, 0},
        {"esp_07_corredor", "OPTIMO", 100 + 2 * sqrt(50.0 * 50 + 150 * 150), 0, 0},
        {"esp_08_puntos_coincidentes", "OPTIMO", 200, 0, 0},
        {"esp_09_obstaculo_concavo", "OPTIMO", 2 * (50 + 100 + 20 + sqrt(20.0 * 20 + 50 * 50)), 0, 0},
        {"esp_10_recarga_obligatoria", "OPTIMO", 320, 2, 0},
        {"esp_11_estacion_lejana", "OPTIMO", 200, 0, 0},
        {"esp_12_fuera_de_alcance", "INFACTIBLE", 0, 0, 2},
        {"esp_13_clientes_en_linea", "OPTIMO", 2 * sqrt(32.0), 0, 0},
        {"esp_14_bateria_insuficiente", "INFACTIBLE", 0, 0, 0},
    };

    for(auto &c : casos){
        Dataset dataset;
        string error;
        string ruta = carpeta + "/especiales/" + c.archivo + ".txt";
        if(!cargarDataset(ruta, dataset, error)){
            comprobar(false, "no se pudo leer " + ruta);
            continue;
        }
        comprobar(validarDataset(dataset, error), c.archivo + ": dataset valido (" + error + ")");

        Solucion bt = planificarMision(dataset, "backtracking", 2000, 256);
        comprobar(bt.estado == c.estado, c.archivo + ": backtracking dice " + c.estado + " (dijo " + bt.estado + ")");

        if(c.estado == "INFACTIBLE"){
            if(c.inalcanzable > 0){
                comprobar(bt.inalcanzables.size() == 1 && bt.inalcanzables[0] == c.inalcanzable,
                          c.archivo + ": dice cual cliente es inalcanzable");
            }else{
                comprobar(bt.inalcanzables.empty(), c.archivo + ": ningun cliente es inalcanzable por separado");
            }
            comprobar(bt.ruta.empty(), c.archivo + ": no entrega ruta");
            continue;
        }

        comprobar(casiIgual(bt.costo, c.costo), c.archivo + ": backtracking da el costo esperado");
        Validacion v = validarSolucion(dataset, bt);
        comprobar(v.valida, c.archivo + ": el juez valida la ruta (" + v.motivo + ")");
        comprobar(v.recargas == c.recargas, c.archivo + ": cantidad de recargas esperada");

        // ningun otro algoritmo puede dar una ruta invalida ni mas barata que el optimo
        for(auto &alg : ALGORITMOS){
            Solucion s = planificarMision(dataset, alg, 2000, 256);
            comprobar(!s.ruta.empty(), c.archivo + ": " + alg + " encuentra ruta");
            Validacion vs = validarSolucion(dataset, s);
            comprobar(vs.valida, c.archivo + ": el juez valida la ruta de " + alg + " (" + vs.motivo + ")");
            comprobar(s.costo >= c.costo - 1e-6, c.archivo + ": " + alg + " no baja del optimo");
        }
    }

    Dataset dataset;
    string error;

    // el greedy cae en la trampa: 1500 contra el optimo de 1300
    if(cargarDataset(carpeta + "/especiales/esp_06_greedy_adverso.txt", dataset, error)){
        Solucion gr = planificarMision(dataset, "greedy", 2000, 256);
        comprobar(casiIgual(gr.costo, 1500), "greedy_adverso: el vecino mas cercano cuesta 1500");
    }

    // sin poder demostrar nada, un heuristico dice SIN_RUTA y no INFACTIBLE
    if(cargarDataset(carpeta + "/especiales/esp_14_bateria_insuficiente.txt", dataset, error)){
        Solucion gr = planificarMision(dataset, "greedy", 2000, 256);
        comprobar(gr.estado == "SIN_RUTA", "bateria_insuficiente: el greedy dice SIN_RUTA");
        comprobar(gr.autonomiaMinima > dataset.autonomia, "bateria_insuficiente: informa que haria falta mas autonomia");
    }

    // la ruta puede medir justo lo que da la bateria; con una unidad menos ya no hay ruta
    if(cargarDataset(carpeta + "/especiales/esp_01_sin_obstaculos.txt", dataset, error)){
        dataset.autonomia = 400;
        Solucion justo = planificarMision(dataset, "backtracking", 2000, 256);
        comprobar(justo.estado == "OPTIMO" && casiIgual(justo.costo, 400), "bateria justa (400): hay ruta");
        comprobar(validarSolucion(dataset, justo).valida, "bateria justa (400): el juez la valida");

        dataset.autonomia = 399;
        Solucion corto = planificarMision(dataset, "backtracking", 2000, 256);
        comprobar(corto.estado == "INFACTIBLE", "bateria 399: demuestra que no hay ruta");
    }
}

void pruebasRecargas(const string &carpeta){
    cout << "[Recargas y busqueda binaria]\n";

    Dataset dataset;
    string error;

    // esp_10: base (20,100), estacion (100,100), cliente (180,100)
    if(cargarDataset(carpeta + "/especiales/esp_10_recarga_obligatoria.txt", dataset, error)){
        Grafo g = construirGrafo(dataset);
        vector<vector<int>> previo;
        Energia e = prepararEnergia(dataset, g, previo);
        vector<int> orden = {0, 1, 0};

        vector<int> paradas;
        double costo = 0;
        bool ok = planificarRecargas(e, orden, paradas, costo);
        vector<int> esperadas = {0, 2, 1, 2, 0};   // base, estacion, cliente, estacion, base
        comprobar(ok && casiIgual(costo, 320), "esp_10: recargando el orden cuesta 320");
        comprobar(paradas == esperadas, "esp_10: para dos veces en la misma estacion");

        // de la estacion al cliente y de vuelta son 160: con menos no se puede
        comprobar(casiIgual(autonomiaMinima(e, orden), 160), "esp_10: la autonomia minima es 160");
    }

    // sin estaciones, la autonomia minima es el largo del recorrido
    if(cargarDataset(carpeta + "/especiales/esp_01_sin_obstaculos.txt", dataset, error)){
        Grafo g = construirGrafo(dataset);
        vector<vector<int>> previo;
        Energia e = prepararEnergia(dataset, g, previo);
        vector<int> orden = {0, 1, 2, 3, 0};
        comprobar(casiIgual(autonomiaMinima(e, orden), 400), "esp_01: sin estaciones la autonomia minima es 400");
    }
}

// Tramo mas largo en el camino que une a con b por la red (DFS con pila sobre los tramos)
double mayorTramoEntre(Energia &e, RedSoporte &red, int a, int b){
    int total = 1 + e.n + e.s;
    vector<vector<int>> ady(total);
    for(auto &t : red.tramos){
        ady[t.first].push_back(t.second);
        ady[t.second].push_back(t.first);
    }

    vector<double> mayor(total, -1);   // -1 = todavia sin visitar
    vector<int> pila = {a};
    mayor[a] = 0;
    while(!pila.empty()){
        int u = pila.back();
        pila.pop_back();
        for(int v : ady[u]){
            if(mayor[v] < 0){
                mayor[v] = max(mayor[u], e.dist[u][v]);
                pila.push_back(v);
            }
        }
    }
    return mayor[b];
}

// Estaciones a las que se llega desde la base saltando tramos de a lo sumo "autonomia"
// (el mismo criterio de la red de recargas, resuelto con DFS)
int estacionesAlcanzables(Energia &e, double autonomia){
    Grafo red;   // nodo 0 = base, nodo k = estacion k
    red.puntos.resize(e.s + 1);
    red.ady.assign(e.s + 1, {});
    for(int a = 0; a <= e.s; a++){
        for(int b = a + 1; b <= e.s; b++){
            int pa = (a == 0) ? 0 : e.n + a;
            int pb = e.n + b;
            if(e.dist[pa][pb] <= autonomia){
                red.ady[a].push_back({b, e.dist[pa][pb]});
                red.ady[b].push_back({a, e.dist[pa][pb]});
            }
        }
    }

    vector<int> comp;
    componentesConexas(red, comp);
    int alcanzables = 0;
    for(int k = 1; k <= e.s; k++){
        if(comp[k] == comp[0]) alcanzables++;
    }
    return alcanzables;
}

void pruebasRedSoporte(const string &carpeta){
    cout << "[Red minima de soporte (MST)]\n";

    Dataset dataset;
    string error;

    // esp_10: base (20,100) y una sola estacion en (100,100): la red es ese unico tramo
    if(cargarDataset(carpeta + "/especiales/esp_10_recarga_obligatoria.txt", dataset, error)){
        Grafo g = construirGrafo(dataset);
        vector<vector<int>> previo;
        Energia e = prepararEnergia(dataset, g, previo);
        RedSoporte red = redMinimaSoporte(e);
        comprobar(casiIgual(red.costo, 80) && casiIgual(red.eslabon, 80), "esp_10: la red es el tramo base-estacion, de 80");
        comprobar(red.tramos.size() == 1, "esp_10: la red tiene un solo tramo");
    }

    // sin estaciones no hay nada que unir
    if(cargarDataset(carpeta + "/especiales/esp_01_sin_obstaculos.txt", dataset, error)){
        Grafo g = construirGrafo(dataset);
        vector<vector<int>> previo;
        Energia e = prepararEnergia(dataset, g, previo);
        RedSoporte red = redMinimaSoporte(e);
        comprobar(red.tramos.empty() && red.costo == 0, "esp_01: sin estaciones la red queda vacia");
    }

    // caso a mano, sin obstaculos: base (0,0) y estaciones en (100,0), (100,100) y (400,0).
    // El arbol minimo es base-E1 (100), E1-E2 (100) y E1-E3 (300): 500 en total
    {
        Dataset d;
        d.ancho = 500;
        d.alto = 500;
        d.autonomia = 1000;
        d.base = Point(0, 0);
        d.clientes = {Point(50, 50)};
        d.estaciones = {Point(100, 0), Point(100, 100), Point(400, 0)};

        Grafo g = construirGrafo(d);
        vector<vector<int>> previo;
        Energia e = prepararEnergia(d, g, previo);
        RedSoporte red = redMinimaSoporte(e);
        comprobar(casiIgual(red.costo, 500), "caso a mano: la red minima mide 500");
        comprobar(casiIgual(red.eslabon, 300), "caso a mano: el tramo mas largo mide 300");
        comprobar(red.tramos.size() == 3, "caso a mano: 4 puntos se unen con 3 tramos");
    }

    // datasets aleatorios: la red de Prim contra las dos propiedades que la definen
    for(int k = 0; k < 30; k++){
        unsigned int seed = 7000 + k;
        GeneradorConfig config = configPorCategoria("medium", "aleatorio", seed);
        config.nombre = "red_" + to_string(k);
        config.numClientes = 4;
        config.numEstaciones = 1 + (k % 5);   // de 1 a 5 estaciones

        GeneradorDataset generador(config, seed);
        Dataset d;
        string id = config.nombre;
        if(!generador.generar(d)){
            comprobar(false, id + ": el generador no pudo armar el dataset");
            continue;
        }

        Grafo g = construirGrafo(d);
        vector<vector<int>> previo;
        Energia e = prepararEnergia(d, g, previo);
        RedSoporte red = redMinimaSoporte(e);

        comprobar((int)red.tramos.size() == e.s, id + ": la red une la base y las estaciones con un tramo menos que puntos");

        // es minima: ningun par de puntos esta mas cerca que el tramo mas largo que los une por la red
        bool minima = true;
        for(int a = 0; a <= e.s; a++){
            for(int b = a + 1; b <= e.s; b++){
                int pa = (a == 0) ? 0 : e.n + a;
                int pb = e.n + b;
                if(e.dist[pa][pb] < mayorTramoEntre(e, red, pa, pb) - 1e-9) minima = false;
            }
        }
        comprobar(minima, id + ": ningun tramo de la red se puede cambiar por otro mas corto");

        // contra el DFS: con una autonomia igual al tramo mas largo se llega a todas las estaciones,
        // y con un poco menos alguna queda sin alcanzar
        comprobar(estacionesAlcanzables(e, red.eslabon + 1e-9) == e.s, id + ": con el tramo mas largo de autonomia se alcanzan todas las estaciones");
        comprobar(estacionesAlcanzables(e, red.eslabon - 1e-6) < e.s, id + ": con menos autonomia alguna estacion queda fuera");
    }
}

void pruebasAleatorias(){
    cout << "[Algoritmos cruzados en datasets aleatorios]\n";

    vector<string> tipos = {"aleatorio", "agrupado", "muros"};
    for(int k = 0; k < 30; k++){
        string categoria = (k % 3 == 2) ? "medium" : "small";
        string tipo = tipos[k % 3];
        unsigned int seed = 5000 + k;

        GeneradorConfig config = configPorCategoria(categoria, tipo, seed);
        config.nombre = "prueba_" + to_string(k);
        config.numClientes = 2 + (k % 6);   // de 2 a 7 clientes, para que la fuerza bruta termine rapido
        if(tipo == "muros") config.numObstaculos = min(config.numObstaculos, 6);

        GeneradorDataset generador(config, seed);
        Dataset dataset;
        string id = config.nombre + " (" + tipo + ")";
        if(!generador.generar(dataset)){
            comprobar(false, id + ": el generador no pudo armar el dataset");
            continue;
        }

        string error;
        comprobar(validarDataset(dataset, error), id + ": el dataset generado es valido (" + error + ")");
        comprobar(!hayObstaculosSuperpuestos(dataset), id + ": los obstaculos no se superponen");
        comprobar((int)dataset.obstaculos.size() == config.numObstaculos, id + ": estan todos los obstaculos pedidos");

        Grafo g = construirGrafo(dataset);
        vector<int> comp;
        comprobar(componentesConexas(g, comp) == 1, id + ": el grafo es conexo");

        // los lados de cada obstaculo tienen que quedar como aristas (por ahi se rodea)
        bool ladosLibres = true;
        for(auto &poly : dataset.obstaculos){
            int m = poly.size();
            for(int i = 0; i < m; i++){
                if(segmentCrossesInterior(poly, poly[i], poly[(i + 1) % m])) ladosLibres = false;
            }
        }
        comprobar(ladosLibres, id + ": los lados de los obstaculos no cuentan como cruce");

        // Dijkstra vs Floyd-Warshall
        vector<vector<double>> fw = floydWarshall(g);
        bool iguales = true;
        for(int u = 0; u < g.numPuntosInteres && iguales; u++){
            vector<double> dist;
            vector<int> previoU;
            dijkstra(g, u, dist, previoU);
            for(int v = 0; v < (int)g.puntos.size(); v++){
                if(!casiIgual(dist[v], fw[u][v], 1e-9)) iguales = false;
            }
        }
        comprobar(iguales, id + ": Dijkstra = Floyd-Warshall");

        vector<vector<int>> previo;
        Energia e = prepararEnergia(dataset, g, previo);
        Matriz D = matrizClientes(e);

        // ningun camino puede ser mas corto que la linea recta
        bool cotaRecta = true;
        for(int u = 0; u < g.numPuntosInteres; u++){
            for(int v = 0; v < g.numPuntosInteres; v++){
                if(e.dist[u][v] + 1e-9 < distancia(g.puntos[u], g.puntos[v])) cotaRecta = false;
            }
        }
        comprobar(cotaRecta, id + ": ningun camino es mas corto que la linea recta");

        // sin bateria: Held-Karp = fuerza bruta, y el greedy nunca le gana
        Tour fb = fuerzaBruta(D, dataset.retorna);
        Tour hk = heldKarp(D, dataset.retorna);
        Tour gr = greedy(D, dataset.retorna);
        comprobar(casiIgual(hk.costo, fb.costo, 1e-9), id + ": Held-Karp = fuerza bruta (sin bateria)");
        comprobar(gr.costo + 1e-9 >= fb.costo, id + ": el greedy nunca le gana al optimo");

        // Con bateria se prueba con la autonomia del dataset y con dos mas cortas,
        // para que aparezcan casos con muchas recargas y casos sin solucion
        double autonomiaOriginal = dataset.autonomia;
        for(double factor : {1.0, 0.8, 0.6}){
            dataset.autonomia = floor(autonomiaOriginal * factor);
            e.autonomia = dataset.autonomia;
            construirRedRecargas(e);
            string idB = id + " x" + conDosDecimales(factor);

            // recargas de un orden fijo: planificarRecargas vs todas las combinaciones
            if(e.s <= 2){
                vector<int> paradas;
                double costo = INF;
                bool ok = planificarRecargas(e, gr.orden, paradas, costo);
                double ingenuo = INF;
                recargasIngenuo(e, gr.orden, 0, 0, e.autonomia, 0, 0, ingenuo);
                comprobar(ok == (ingenuo < INF), idB + ": planificarRecargas y la version ingenua coinciden en si se puede");
                if(ok && ingenuo < INF){
                    comprobar(casiIgual(costo, ingenuo, 1e-9), idB + ": planificarRecargas = version ingenua");
                }
            }

            // exacto: backtracking vs fuerza bruta
            double optimo = fuerzaBrutaBateria(e, dataset.retorna);
            Tour bt = backtracking(e, dataset.retorna, 5000);
            comprobar(bt.optimo, idB + ": el backtracking termina");
            if(optimo < INF){
                comprobar(!bt.orden.empty() && casiIgual(bt.costo, optimo, 1e-9), idB + ": backtracking = fuerza bruta");
            }else{
                comprobar(bt.orden.empty(), idB + ": backtracking y fuerza bruta coinciden en que no hay ruta");
            }

            // la mision completa con cada algoritmo
            for(auto &alg : ALGORITMOS){
                Solucion s = planificarMision(dataset, alg, 4000, 256);
                if(s.ruta.empty()){
                    comprobar(optimo == INF || alg != "backtracking", idB + ": backtracking encuentra la ruta que existe");
                    comprobar(s.estado != "OPTIMO" && s.estado != "FACTIBLE", idB + ": " + alg + " sin ruta no dice que la tiene");
                    if(optimo < INF){
                        comprobar(s.estado != "INFACTIBLE", idB + ": " + alg + " no dice INFACTIBLE habiendo ruta");
                    }
                    continue;
                }
                Validacion v = validarSolucion(dataset, s);
                comprobar(v.valida, idB + ": el juez valida la ruta de " + alg + " (" + v.motivo + ")");
                comprobar(s.costo >= optimo - 1e-6, idB + ": " + alg + " no baja del optimo");
                if(alg == "backtracking"){
                    comprobar(s.estado == "OPTIMO" && casiIgual(s.costo, optimo), idB + ": la mision con backtracking da el optimo");
                }
                if(s.estado == "OPTIMO"){
                    comprobar(casiIgual(s.costo, optimo), idB + ": " + alg + " solo dice OPTIMO cuando lo es");
                }
            }
        }

        // con la autonomia original el generador garantiza que el greedy tiene ruta
        dataset.autonomia = autonomiaOriginal;
        Solucion s = planificarMision(dataset, "greedy", 4000, 256);
        comprobar(!s.ruta.empty(), id + ": el dataset generado siempre se puede resolver");

        // busqueda binaria: con la autonomia minima se puede y con un poco menos no
        e.autonomia = autonomiaOriginal;
        double minima = autonomiaMinima(e, gr.orden);
        vector<int> paradas;
        double costo;
        e.autonomia = minima + 1e-6;
        construirRedRecargas(e);
        comprobar(planificarRecargas(e, gr.orden, paradas, costo), id + ": con la autonomia minima el orden se puede volar");
        e.autonomia = minima * 0.999;
        construirRedRecargas(e);
        comprobar(!planificarRecargas(e, gr.orden, paradas, costo), id + ": con menos de la minima no se puede");
        comprobar(autonomiaOriginal >= minima, id + ": la autonomia del dataset no baja de la minima");
    }
}

void pruebasJuez(const string &carpeta){
    cout << "[Juez: rutas trucadas]\n";

    Dataset dataset;
    string error;
    if(!cargarDataset(carpeta + "/especiales/esp_02_muro.txt", dataset, error)){
        comprobar(false, "no se pudo leer esp_02_muro");
        return;
    }

    Solucion buena = planificarMision(dataset, "backtracking", 2000, 256);
    comprobar(validarSolucion(dataset, buena).valida, "acepta la ruta correcta");

    Solucion atajo = buena;   // vuelo directo atravesando el muro
    atajo.ruta = {{'B', 0, dataset.base}, {'C', 1, dataset.clientes[0]}, {'B', 0, dataset.base}};
    atajo.costo = 200;
    comprobar(!validarSolucion(dataset, atajo).valida, "rechaza la ruta que atraviesa el muro");

    Solucion sinCliente = buena;   // sale, da una vuelta y vuelve sin visitar al cliente
    Point esquina(90, 150);
    sinCliente.ruta = {{'B', 0, dataset.base}, {'V', -1, esquina}, {'B', 0, dataset.base}};
    sinCliente.costo = 2 * distancia(dataset.base, esquina);
    comprobar(!validarSolucion(dataset, sinCliente).valida, "rechaza la ruta que se salta un cliente");

    Solucion costoFalso = buena;
    costoFalso.costo = buena.costo - 10;
    comprobar(!validarSolucion(dataset, costoFalso).valida, "rechaza un costo que no coincide");

    Solucion sinRetorno = buena;
    sinRetorno.ruta.pop_back();
    comprobar(!validarSolucion(dataset, sinRetorno).valida, "rechaza la ruta que no vuelve a la base");

    // no alcanza con poner la etiqueta: el punto tiene que estar donde dice el dataset
    Solucion clienteFalso = buena;   // "atiende" al cliente sin moverse de la base
    clienteFalso.ruta = {{'B', 0, dataset.base}, {'C', 1, dataset.base}, {'B', 0, dataset.base}};
    clienteFalso.costo = 0;
    comprobar(!validarSolucion(dataset, clienteFalso).valida, "rechaza un cliente marcado en una coordenada que no es la suya");

    Solucion clienteDoble = buena;   // repite al cliente al final
    clienteDoble.ruta.insert(clienteDoble.ruta.end() - 1, clienteDoble.ruta[clienteDoble.ruta.size() / 2]);
    comprobar(!validarSolucion(dataset, clienteDoble).valida, "rechaza una ruta alterada con un punto repetido");

    Solucion estacionInventada = buena;   // marca como estacion un punto cualquiera (la estacion real es el punto 2)
    estacionInventada.ruta[1].tipo = 'E';
    estacionInventada.ruta[1].id = 2;
    comprobar(!validarSolucion(dataset, estacionInventada).valida, "rechaza una recarga donde no hay estacion");

    Solucion estacionInexistente = buena;
    estacionInexistente.ruta[1].tipo = 'E';
    estacionInexistente.ruta[1].id = 7;
    comprobar(!validarSolucion(dataset, estacionInexistente).valida, "rechaza una recarga en una estacion que no existe");

    Solucion baseEnMedio = buena;
    baseEnMedio.ruta[1].tipo = 'B';
    comprobar(!validarSolucion(dataset, baseEnMedio).valida, "rechaza la base como parada en medio de la ruta");

    Solucion tipoRaro = buena;
    tipoRaro.ruta[1].tipo = 'X';
    comprobar(!validarSolucion(dataset, tipoRaro).valida, "rechaza un punto de tipo desconocido");

    // la misma ruta deja de valer si la bateria no alcanza (ida y vuelta mide 296)
    Dataset pocaBateria = dataset;
    pocaBateria.autonomia = 250;
    comprobar(!validarSolucion(pocaBateria, buena).valida, "rechaza una ruta que supera la autonomia");

    // con recargas reales: esp_10 necesita parar dos veces en la estacion
    Dataset recarga;
    if(cargarDataset(carpeta + "/especiales/esp_10_recarga_obligatoria.txt", recarga, error)){
        Solucion conRecarga = planificarMision(recarga, "backtracking", 2000, 256);
        Validacion v = validarSolucion(recarga, conRecarga);
        comprobar(v.valida && v.recargas == 2, "acepta la ruta con dos recargas reales");

        // si las paradas se marcan como puntos de paso, ya no cuentan como recarga
        Solucion sinRecargar = conRecarga;
        for(auto &pr : sinRecargar.ruta){
            if(pr.tipo == 'E'){
                pr.tipo = 'V';
                pr.id = -1;
            }
        }
        comprobar(!validarSolucion(recarga, sinRecargar).valida, "pasar por una estacion sin parar no recarga");
    }

    // datasets mal armados
    Dataset malo = dataset;
    malo.clientes.push_back(Point(100, 100));   // justo adentro del muro
    comprobar(!validarDataset(malo, error), "rechaza un cliente dentro de un obstaculo");

    malo = dataset;
    malo.clientes.push_back(Point(10.5, 20));
    comprobar(!validarDataset(malo, error), "rechaza coordenadas no enteras");

    malo = dataset;
    malo.clientes.push_back(Point(500, 20));
    comprobar(!validarDataset(malo, error), "rechaza un cliente fuera del mapa");
}

void pruebasGenerador(){
    cout << "[Generador: reproducibilidad, archivos y factibilidad]\n";

    GeneradorConfig config = configPorCategoria("medium", "agrupado", 12345);
    GeneradorDataset g1(config, 12345), g2(config, 12345), g3(config, 12346);
    Dataset a, b, c;
    bool ok = g1.generar(a) && g2.generar(b) && g3.generar(c);
    comprobar(ok, "el generador arma los tres datasets");
    comprobar(a.base == b.base && a.clientes == b.clientes && a.estaciones == b.estaciones &&
              a.obstaculos == b.obstaculos && a.autonomia == b.autonomia, "misma seed = mismo dataset");
    comprobar(!(a.clientes == c.clientes), "otra seed = otro dataset");

    RangoCategoria r = rangoDe("medium");
    comprobar((int)a.clientes.size() >= r.minClientes && (int)a.clientes.size() <= r.maxClientes,
              "la cantidad de clientes respeta el rango de la categoria");
    comprobar(rangoDe("small").minEstaciones >= 1, "todas las categorias piden al menos una estacion");

    // guardar y volver a cargar
    string temporal = "prueba_temporal.txt";
    string error;
    Dataset leido;
    bool cargado = guardarDataset(temporal, a) && cargarDataset(temporal, leido, error);
    comprobar(cargado && leido.base == a.base && leido.clientes == a.clientes && leido.estaciones == a.estaciones &&
              leido.obstaculos == a.obstaculos && leido.seed == a.seed && leido.categoria == a.categoria &&
              leido.autonomia == a.autonomia && leido.ancho == a.ancho,
              "guardar y volver a cargar deja el mismo dataset");
    remove(temporal.c_str());   // remove borra el archivo; pide un const char*, por eso el c_str()

    // en las cuatro categorias el dataset sale con solucion y la ruta pasa el validador
    vector<string> categorias = {"small", "medium", "large", "extreme"};
    for(int i = 0; i < (int)categorias.size(); i++){
        unsigned int seed = 7000 + i;
        GeneradorConfig cfg = configPorCategoria(categorias[i], "aleatorio", seed);
        cfg.nombre = "factible_" + categorias[i];
        GeneradorDataset generador(cfg, seed);
        Dataset d;
        if(!generador.generar(d)){
            comprobar(false, categorias[i] + ": el generador no pudo armar el dataset");
            continue;
        }
        Limites lim = limitesDe(categorias[i]);
        for(string alg : {"greedy", "random"}){
            Solucion s = planificarMision(d, alg, lim.tiempoMs, lim.memoriaMiB);
            Validacion v = validarSolucion(d, s);
            comprobar(v.valida, categorias[i] + ": " + alg + " resuelve el dataset generado (" + s.estado + " " + v.motivo + ")");
            comprobar(!s.limiteExcedido, categorias[i] + ": " + alg + " termina dentro del limite de tiempo");
        }
    }
}

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    string carpeta = (argc > 1) ? argv[1] : "datasets";

    pruebasGeometria();
    pruebasCasosEspeciales(carpeta);
    pruebasRecargas(carpeta);
    pruebasRedSoporte(carpeta);
    pruebasAleatorias();
    pruebasJuez(carpeta);
    pruebasGenerador();

    cout << '\n' << (totalPruebas - fallidas) << " de " << totalPruebas << " pruebas correctas\n";
    return (fallidas == 0) ? 0 : 1;
}
