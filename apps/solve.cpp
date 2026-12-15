#include "planner.hpp"   // primero (trae metrics.hpp con windows.h)
#include <bits/stdc++.h>
#include "dataset.hpp"
#include "solution.hpp"
#include "validator.hpp"
#include "svg.hpp"
#include "args.hpp"
using namespace std;

/*
Solver de una mision.

    solve --entrada dataset.txt [--algoritmo auto|backtracking|heldkarp|greedy|2opt|random]
          [--limite-ms N] [--limite-mem MiB] [--salida ruta.sol] [--svg ruta.svg] [--silencioso]

Codigo de salida: 0 = corrio bien, 1 = problema con los argumentos o archivos, 2 = dataset invalido
*/

string etiqueta(Dataset &dataset, int i){
    if(i == 0) return "Base";
    if(dataset.tipoPunto(i) == 'C') return "C" + to_string(i);
    return "E" + to_string(i - (int)dataset.clientes.size());
}

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    map<string, string> args = leerArgumentos(argc, argv);
    if(!args.count("entrada")){
        cerr << "uso: solve --entrada dataset.txt [--algoritmo auto|backtracking|heldkarp|greedy|2opt|random]\n";
        cerr << "             [--limite-ms N] [--limite-mem MiB] [--salida ruta.sol] [--svg ruta.svg] [--silencioso]\n";
        return 1;
    }

    Dataset dataset;
    string error;
    if(!cargarDataset(args["entrada"], dataset, error)){
        cerr << "Error: " << error << '\n';
        return 1;
    }
    if(!validarDataset(dataset, error)){
        cerr << "Dataset invalido: " << error << '\n';
        return 2;
    }

    Limites limites = limitesDe(dataset.categoria);
    double limiteMs = argNumero(args, "limite-ms", limites.tiempoMs);
    double limiteMem = argNumero(args, "limite-mem", limites.memoriaMiB);
    string algoritmo = argTexto(args, "algoritmo", "auto");

    Solucion s = planificarMision(dataset, algoritmo, limiteMs, limiteMem);

    if(args.count("salida") && !guardarSolucion(args["salida"], s)){
        cerr << "Error: no se pudo escribir " << args["salida"] << '\n';
        return 1;
    }
    if(args.count("svg") && !s.ruta.empty() && !exportarSVG(args["svg"], dataset, s)){
        cerr << "Error: no se pudo escribir " << args["svg"] << '\n';
        return 1;
    }
    if(args.count("silencioso")){
        return 0;
    }

    cout << fixed << setprecision(2);
    cout<< "========== DATASET ==========\n";
    cout<< "Nombre: " << dataset.nombre << " (" << dataset.categoria << ", " << dataset.tipo << ", seed " << dataset.seed << ")\n";
    cout<< "Clientes: " << dataset.clientes.size() << " | Estaciones: " << dataset.estaciones.size()
        << " | Obstaculos: " << dataset.obstaculos.size() << " | Autonomia: " << dataset.autonomia << '\n';
    if(hayObstaculosSuperpuestos(dataset)){
        cout<< "Aviso: hay obstaculos superpuestos, la ruta es valida pero puede no ser la mas corta\n";
    }

    cout<< "\n========== GRAFO ==========\n";
    cout<< "Nodos: " << s.nodos << " | Aristas: " << s.aristas << " | Componentes conexas: " << s.componentes
        << " | Puentes: " << s.puentes << '\n';
    if(s.redSoporte > 0){
        cout<< "Red minima de soporte (MST base + estaciones): largo " << s.redSoporte
            << " | tramo mas largo " << s.redEslabon << '\n';
    }

    cout<< "\n========== RESULTADO ==========\n";
    cout<< "Algoritmo: " << s.algoritmo << " -> " << s.estado << '\n';
    if(!s.nota.empty()){
        cout<< "Nota: " << s.nota << '\n';
    }
    if(!s.inalcanzables.empty()){
        cout<< "Clientes inalcanzables:";
        for(int c : s.inalcanzables) cout << " C" << c;
        cout << '\n';
    }

    if(!s.ruta.empty()){
        cout<< "Costo (distancia total): " << s.costo << " | tiempo de vuelo: " << s.costo / dataset.velocidad << '\n';

        cout<< "Orden de visita: ";
        for(int i = 0; i < (int)s.orden.size(); i++){
            if(i > 0) cout << " -> ";
            cout << etiqueta(dataset, s.orden[i]);
        }
        cout << '\n';

        cout<< "\n========== RUTA ==========\n";
        for(int i = 0; i < (int)s.ruta.size(); i++){
            PuntoRuta &pr = s.ruta[i];
            string nombre = (pr.tipo == 'V') ? "paso" : etiqueta(dataset, pr.id);
            // setw(n) reserva n espacios para alinear las columnas
            cout << setw(3) << i + 1 << ". " << setw(5) << nombre << "  (" << (long long)pr.p.x << ", " << (long long)pr.p.y << ")";
            if(pr.tipo == 'E') cout << "  <- recarga";
            cout << '\n';
        }

        Validacion v = validarSolucion(dataset, s);
        cout<< "\n========== VALIDACION ==========\n";
        if(v.valida){
            cout<< "Ruta valida\n";
            cout<< "Recargas: " << v.recargas << '\n';
            cout<< "Tramo mas largo sin recargar: " << v.maxSinRecarga << " de " << dataset.autonomia << " de autonomia\n";
            cout<< "Autonomia minima para volar este orden: " << s.autonomiaMinima << '\n';
        }else{
            cout<< "RUTA INVALIDA: " << v.motivo << '\n';
        }
    }

    cout<< "\n========== METRICAS ==========\n";
    cout << setprecision(3);
    cout<< "Tiempo (ms): grafo " << s.tGrafoMs << " | caminos " << s.tCaminosMs << " | solver " << s.tSolverMs
        << " | total " << s.tTotalMs << " (limite " << limiteMs << ")\n";
    cout<< "Memoria pico: " << s.memoriaMiB << " MiB (limite " << limiteMem << ")\n";
    cout<< "Estados explorados: " << s.estados << '\n';

    return 0;
}
