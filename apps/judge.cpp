#include <bits/stdc++.h>
#include "dataset.hpp"
#include "solution.hpp"
#include "validator.hpp"
#include "args.hpp"
using namespace std;
namespace fs = filesystem;   // alias corto para std::filesystem (C++17)

/*
Juez tipo competencia + benchmark.

    judge --datasets datasets [--salida resultados]
          [--algoritmos backtracking,heldkarp,greedy,2opt,random]
          [--solver bin/solve.exe] [--sin-svg]

Para cada dataset y cada algoritmo:
  1. corre el solver como un proceso aparte, con el limite de tiempo y memoria de la categoria
  2. lee la ruta que dejo el solver y la valida por su cuenta
  3. da un veredicto: AC, WA, TLE, MLE o RE
Al final compara los algoritmos y exporta todo a CSV.

Veredictos:
  AC   ruta valida dentro de los limites, o "no hay ruta" cuando esta demostrado
  WA   ruta invalida, o el algoritmo no entrego ruta ni demostro que no exista,
       o dijo algo que otro algoritmo desmiente
  TLE  se paso del tiempo
  MLE  se paso de la memoria (o no pudo correr porque no le alcanzaba)
  RE   el solver termino con error
*/

struct Fila{
    string dataset, categoria, tipo, algoritmo;
    int clientes = 0, obstaculos = 0, estaciones = 0;
    double autonomia = 0;
    Solucion sol;
    Validacion val;
    string veredicto;         // AC, WA, TLE, MLE, RE
    bool tieneCosto = false;  // entrego una ruta y el validador la acepto
    double gap = -1;          // % sobre el optimo conocido, -1 si no hay referencia
};

vector<string> separar(const string &texto, char separador){
    vector<string> partes;
    stringstream ss(texto);
    string parte;
    while(getline(ss, parte, separador)){   // getline con 3er parametro corta en ese caracter en vez de en '\n'
        if(!parte.empty()) partes.push_back(parte);
    }
    return partes;
}

// Corre el solver en otro proceso y devuelve su codigo de salida
int ejecutarSolver(const string &solver, const string &entrada, const string &algoritmo,
                   Limites lim, const string &salida, const string &svg){
    string cmd = "\"" + solver + "\" --entrada \"" + entrada + "\" --algoritmo " + algoritmo
               + " --limite-ms " + to_string(lim.tiempoMs) + " --limite-mem " + to_string(lim.memoriaMiB)
               + " --salida \"" + salida + "\" --silencioso";
    if(!svg.empty()){
        cmd += " --svg \"" + svg + "\"";
    }
#ifdef _WIN32
    cmd = "\"" + cmd + "\"";   // en Windows cmd.exe pide comillas extra alrededor de todo si adentro hay varias
#endif
    return system(cmd.c_str());
}

// Dos costos son el mismo si difieren en menos de una millonesima (redondeo de los double)
bool mismoCosto(double a, double b){
    return fabs(a - b) <= 1e-6 * max(1.0, fabs(b));
}

int main(int argc, char** argv) {
    ios::sync_with_stdio(false);
    cin.tie(nullptr);

    map<string, string> args = leerArgumentos(argc, argv);
    string carpetaDatos = argTexto(args, "datasets", "datasets");
    string carpetaSalida = argTexto(args, "salida", "resultados");
    vector<string> algoritmos = separar(argTexto(args, "algoritmos", "backtracking,heldkarp,greedy,2opt,random"), ',');
    bool conSvg = !args.count("sin-svg");

    // Por defecto el solver esta al lado del juez
    fs::path solver = fs::path(argv[0]).parent_path() / "solve";
#ifdef _WIN32
    solver += ".exe";
#endif
    if(args.count("solver")){
        solver = args["solver"];
    }
    solver = fs::absolute(solver);   // ruta completa, asi funciona desde cualquier carpeta
    solver.make_preferred();         // pone las barras del sistema (\ en Windows)

    if(!fs::exists(solver)){
        cerr << "Error: no encuentro el solver en " << solver.string() << " (compilar primero o usar --solver)\n";
        return 1;
    }
    if(!fs::is_directory(carpetaDatos)){
        cerr << "Error: no existe la carpeta " << carpetaDatos << '\n';
        return 1;
    }

    fs::create_directories(carpetaSalida + "/rutas");
    if(conSvg){
        fs::create_directories(carpetaSalida + "/svg");
    }

    // Todos los .txt de la carpeta y sus subcarpetas
    vector<fs::path> archivos;
    for(auto &entrada : fs::recursive_directory_iterator(carpetaDatos)){
        if(entrada.is_regular_file() && entrada.path().extension() == ".txt"){
            archivos.push_back(entrada.path());
        }
    }
    sort(archivos.begin(), archivos.end());

    if(archivos.empty()){
        cerr << "Error: no hay datasets .txt en " << carpetaDatos << '\n';
        return 1;
    }

    cout<< "========== JUEZ GEODRONE ==========\n";
    cout<< archivos.size() << " datasets x " << algoritmos.size() << " algoritmos\n\n";

    // left / right + setw(n): alinear las columnas de la tabla
    cout << left << setw(30) << "dataset" << right << setw(4) << "n" << "  " << left << setw(14) << "algoritmo"
         << setw(5) << "ver" << setw(14) << "estado" << right << setw(11) << "costo" << setw(8) << "gap%"
         << setw(6) << "rec" << setw(10) << "ms" << setw(8) << "MiB" << '\n';
    cout << string(110, '-') << '\n';

    vector<Fila> filas;
    for(auto &archivo : archivos){
        Dataset dataset;
        string error;
        if(!cargarDataset(archivo.string(), dataset, error) || !validarDataset(dataset, error)){
            cout << left << setw(30) << archivo.stem().string() << "  dataset invalido (" << error << "), se salta\n";
            continue;
        }

        Limites lim = limitesDe(dataset.categoria);
        int primera = filas.size();

        for(auto &alg : algoritmos){
            Fila f;
            f.dataset = archivo.stem().string();   // stem = nombre del archivo sin la extension
            f.categoria = dataset.categoria;
            f.tipo = dataset.tipo;
            f.algoritmo = alg;
            f.clientes = dataset.clientes.size();
            f.obstaculos = dataset.obstaculos.size();
            f.estaciones = dataset.estaciones.size();
            f.autonomia = dataset.autonomia;

            fs::path rutaSol = fs::path(carpetaSalida) / "rutas" / (f.dataset + "__" + alg + ".sol");
            fs::path rutaSvg = fs::path(carpetaSalida) / "svg" / (f.dataset + "__" + alg + ".svg");
            rutaSol.make_preferred();
            rutaSvg.make_preferred();
            fs::remove(rutaSol);   // por si quedo un resultado viejo
            fs::remove(rutaSvg);

            int codigo = ejecutarSolver(solver.string(), archivo.string(), alg, lim, rutaSol.string(),
                                        conSvg ? rutaSvg.string() : "");

            // Veredicto. INFACTIBLE y SIN_RUTA se deciden mas abajo, cuando ya se
            // sabe que dijeron los demas algoritmos sobre este dataset.
            if(codigo != 0 || !cargarSolucion(rutaSol.string(), f.sol)){
                f.veredicto = "RE";
                f.sol.nota = "el solver termino con error";
            }else if(f.sol.estado == "NO_EJECUTADO"){
                f.veredicto = "MLE";   // no entra en el limite de memoria
            }else if(f.sol.estado == "OPTIMO" || f.sol.estado == "FACTIBLE"){
                f.val = validarSolucion(dataset, f.sol);
                f.tieneCosto = f.val.valida;
                if(!f.val.valida){
                    f.veredicto = "WA";
                    f.sol.nota = f.val.motivo;
                }else if(f.sol.limiteExcedido || f.sol.tTotalMs > lim.tiempoMs){
                    f.veredicto = "TLE";
                }else if(f.sol.memoriaMiB > lim.memoriaMiB){
                    f.veredicto = "MLE";
                }else{
                    f.veredicto = "AC";
                }
            }
            filas.push_back(f);
        }

        // Lo que se sabe del dataset juntando a todos los algoritmos
        bool hayRutaValida = false;          // alguno entrego una ruta que paso el validador
        bool infactibleDemostrado = false;   // alguno demostro que no existe ruta
        double mejorValido = -1;             // la ruta valida mas barata
        for(int i = primera; i < (int)filas.size(); i++){
            Fila &f = filas[i];
            if(f.tieneCosto){
                hayRutaValida = true;
                if(mejorValido < 0 || f.sol.costo < mejorValido) mejorValido = f.sol.costo;
            }
            if(f.veredicto.empty() && f.sol.estado == "INFACTIBLE"){
                infactibleDemostrado = true;
            }
        }

        bool hayOptimo = false;
        for(int i = primera; i < (int)filas.size(); i++){
            Fila &f = filas[i];

            if(f.veredicto.empty() && f.sol.estado == "INFACTIBLE"){
                if(hayRutaValida){
                    // dijo que no habia ruta y otro algoritmo entrego una valida
                    f.veredicto = "WA";
                    cout << "  OJO: " << f.algoritmo << " dice INFACTIBLE en " << f.dataset << " pero hay una ruta valida\n";
                }else{
                    f.veredicto = "AC";   // la respuesta correcta es "no hay ruta"
                }
            }else if(f.veredicto.empty()){
                // SIN_RUTA: no entrego ruta y tampoco demostro que no exista
                if(f.sol.limiteExcedido) f.veredicto = "TLE";
                else if(infactibleDemostrado && !hayRutaValida) f.veredicto = "AC";   // no habia ruta que encontrar
                else f.veredicto = "WA";
            }

            // Un "optimo" que otro algoritmo mejora no es optimo
            if(f.tieneCosto && f.sol.estado == "OPTIMO"){
                if(f.sol.costo > mejorValido && !mismoCosto(f.sol.costo, mejorValido)){
                    f.veredicto = "WA";
                    f.sol.nota = "declara OPTIMO pero otro algoritmo encontro una ruta mas barata";
                    cout << "  OJO: " << f.algoritmo << " declara optimo " << f.sol.costo << " en " << f.dataset
                         << " y existe una ruta de " << mejorValido << '\n';
                }else if(f.veredicto == "AC"){
                    hayOptimo = true;
                }
            }
        }

        // Si hay un optimo demostrado, el gap de cada ruta se mide contra el
        double optimo = hayOptimo ? mejorValido : -1;

        for(int i = primera; i < (int)filas.size(); i++){
            Fila &f = filas[i];
            if(optimo > 0 && f.tieneCosto){
                f.gap = max(0.0, (f.sol.costo - optimo) / optimo * 100);
            }

            cout << left << setw(30) << f.dataset << right << setw(4) << f.clientes << "  " << left << setw(14)
                 << f.algoritmo << setw(5) << f.veredicto << setw(14) << f.sol.estado << right << fixed;
            if(f.tieneCosto) cout << setw(11) << setprecision(2) << f.sol.costo;
            else cout << setw(11) << "-";
            if(f.gap >= 0) cout << setw(8) << setprecision(2) << f.gap;
            else cout << setw(8) << "-";
            if(f.tieneCosto) cout << setw(6) << f.val.recargas;
            else cout << setw(6) << "-";
            cout << setw(10) << setprecision(2) << f.sol.tTotalMs << setw(8) << setprecision(1) << f.sol.memoriaMiB << '\n';
        }
        cout.flush();   // que se vea el avance aunque la salida este en buffer
    }

    // ---------- resultados.csv: una fila por dataset y algoritmo ----------
    ofstream csv(carpetaSalida + "/resultados.csv");
    csv << "dataset,categoria,tipo,clientes,obstaculos,estaciones,nodos,aristas,componentes,puentes,"
        << "algoritmo,veredicto,estado,costo,gap_pct,recargas,t_grafo_ms,t_caminos_ms,t_solver_ms,t_total_ms,"
        << "memoria_mib,estados,max_sin_recarga,autonomia,autonomia_minima_orden,red_soporte,red_eslabon,nota\n";
    csv << fixed;
    for(auto &f : filas){
        csv << f.dataset << ',' << f.categoria << ',' << f.tipo << ',' << f.clientes << ',' << f.obstaculos << ','
            << f.estaciones << ',' << f.sol.nodos << ',' << f.sol.aristas << ',' << f.sol.componentes << ','
            << f.sol.puentes << ',' << f.algoritmo << ',' << f.veredicto << ',' << f.sol.estado << ',';
        if(f.tieneCosto) csv << setprecision(4) << f.sol.costo;
        csv << ',';
        if(f.gap >= 0) csv << setprecision(4) << f.gap;
        csv << ',';
        if(f.tieneCosto) csv << f.val.recargas;
        csv << ',' << setprecision(3) << f.sol.tGrafoMs << ',' << f.sol.tCaminosMs << ',' << f.sol.tSolverMs << ','
            << f.sol.tTotalMs << ',' << f.sol.memoriaMiB << ',' << f.sol.estados << ',';
        if(f.tieneCosto) csv << setprecision(4) << f.val.maxSinRecarga;
        csv << ',' << setprecision(0) << f.autonomia << ',';
        if(f.sol.autonomiaMinima > 0) csv << setprecision(4) << f.sol.autonomiaMinima;
        csv << ',';
        if(f.sol.redSoporte > 0) csv << setprecision(4) << f.sol.redSoporte;
        csv << ',';
        if(f.sol.redSoporte > 0) csv << setprecision(4) << f.sol.redEslabon;
        string nota = f.sol.nota;
        replace(nota.begin(), nota.end(), ',', ';');   // una coma en la nota romperia las columnas del CSV
        csv << ',' << nota << '\n';
    }

    // ---------- resumen.csv: comparacion por grupo y algoritmo ----------
    struct Resumen{
        int casos = 0, ac = 0, wa = 0, tle = 0, mle = 0, re = 0, conGap = 0;
        double sumaTiempo = 0, maxTiempo = 0, sumaGap = 0, maxGap = 0, maxMemoria = 0;
    };
    map<pair<string,string>, Resumen> resumen;   // (grupo, algoritmo) -> acumulados
    for(auto &f : filas){
        string grupo = (f.tipo == "especial") ? "especial" : f.categoria;   // los casos a mano van aparte
        Resumen &r = resumen[{grupo, f.algoritmo}];
        r.casos++;
        if(f.veredicto == "AC") r.ac++;
        else if(f.veredicto == "WA") r.wa++;
        else if(f.veredicto == "TLE") r.tle++;
        else if(f.veredicto == "MLE") r.mle++;
        else r.re++;
        r.sumaTiempo += f.sol.tTotalMs;
        r.maxTiempo = max(r.maxTiempo, f.sol.tTotalMs);
        r.maxMemoria = max(r.maxMemoria, f.sol.memoriaMiB);
        if(f.gap >= 0){
            r.conGap++;
            r.sumaGap += f.gap;
            r.maxGap = max(r.maxGap, f.gap);
        }
    }

    ofstream res(carpetaSalida + "/resumen.csv");
    res << "grupo,algoritmo,casos,AC,WA,TLE,MLE,RE,t_medio_ms,t_max_ms,gap_medio_pct,gap_max_pct,casos_con_gap,memoria_max_mib\n";
    res << fixed << setprecision(3);

    cout<< "\n========== RESUMEN ==========\n";
    cout << left << setw(10) << "grupo" << setw(14) << "algoritmo" << right << setw(6) << "casos" << setw(5) << "AC"
         << setw(5) << "WA" << setw(5) << "TLE" << setw(5) << "MLE" << setw(5) << "RE" << setw(12) << "t_medio_ms"
         << setw(11) << "t_max_ms" << setw(11) << "gap_medio%" << setw(10) << "gap_max%" << setw(9) << "MiB_max" << '\n';
    cout << string(108, '-') << '\n';

    // grupos de menor a mayor tamano, y los casos a mano al final
    vector<string> ordenGrupos = {"small", "medium", "large", "extreme", "especial"};
    for(auto &par : resumen){
        // por si un dataset hecho a mano trae otra categoria
        if(find(ordenGrupos.begin(), ordenGrupos.end(), par.first.first) == ordenGrupos.end()){
            ordenGrupos.push_back(par.first.first);
        }
    }
    for(auto &grupo : ordenGrupos){
        for(auto &alg : algoritmos){
            if(!resumen.count({grupo, alg})) continue;
            Resumen &r = resumen[{grupo, alg}];
            double tMedio = r.sumaTiempo / r.casos;

            res << grupo << ',' << alg << ',' << r.casos << ',' << r.ac << ',' << r.wa << ',' << r.tle << ',' << r.mle << ','
                << r.re << ',' << tMedio << ',' << r.maxTiempo << ',';
            if(r.conGap) res << r.sumaGap / r.conGap << ',' << r.maxGap;
            else res << ',';
            res << ',' << r.conGap << ',' << r.maxMemoria << '\n';

            cout << left << setw(10) << grupo << setw(14) << alg << right << setw(6) << r.casos << setw(5) << r.ac
                 << setw(5) << r.wa << setw(5) << r.tle << setw(5) << r.mle << setw(5) << r.re << fixed
                 << setw(12) << setprecision(2) << tMedio << setw(11) << r.maxTiempo;
            if(r.conGap) cout << setw(11) << r.sumaGap / r.conGap << setw(10) << r.maxGap;
            else cout << setw(11) << "-" << setw(10) << "-";
            cout << setw(9) << setprecision(1) << r.maxMemoria << '\n';
        }
    }

    cout<< "\nTablas: " << carpetaSalida << "/resultados.csv y " << carpetaSalida << "/resumen.csv\n";
    cout<< "Rutas: " << carpetaSalida << "/rutas";
    if(conSvg) cout << " | Dibujos: " << carpetaSalida << "/svg";
    cout << '\n';

    return 0;
}
