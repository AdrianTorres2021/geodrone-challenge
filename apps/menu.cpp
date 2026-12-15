#include <bits/stdc++.h>
#include "dataset.hpp"
#include "generator.hpp"
using namespace std;
namespace fs = filesystem;   // alias corto para std::filesystem (C++17)

/*
Menu de consola de GeoDrone.

En vez de acordarse de los comandos, se elige una opcion y el menu pregunta
lo que hace falta. Por debajo llama a los mismos programas (gen, solve, judge,
pruebas) y muestra el comando equivalente, por si despues se quiere usar directo.
*/

fs::path carpetaBin;   // carpeta donde estan los .exe

// OJO: aca no usamos cin.tie(nullptr) porque queremos que cada pregunta se
// muestre antes de esperar la respuesta

string leerLinea(const string &mensaje){
    cout << mensaje;
    cout.flush();

    string linea;
    if(!getline(cin, linea)){
        cout << '\n';
        exit(0);   // se cerro la entrada (Ctrl+Z / Ctrl+D)
    }

    // quitar espacios del inicio y del final
    while(!linea.empty() && isspace((unsigned char)linea.back())){
        linea.pop_back();
    }
    int inicio = 0;
    while(inicio < (int)linea.size() && isspace((unsigned char)linea[inicio])){
        inicio++;
    }
    return linea.substr(inicio);
}

// Convierte texto a entero. Devuelve false si no es un numero entero
bool aEntero(const string &texto, int &valor){
    try{
        size_t usados = 0;
        valor = stoi(texto, &usados);       // stoi = string to int, lanza excepcion si no es numero
        return usados == texto.size();      // que no sobre nada, ej: "12abc"
    }catch(...){
        return false;
    }
}

// Pide un entero entre minimo y maximo. Con Enter se queda con el valor por defecto
int leerEntero(const string &mensaje, int defecto, int minimo, int maximo){
    while(true){
        string linea = leerLinea(mensaje + " [" + to_string(defecto) + "]: ");
        if(linea.empty()){
            return defecto;
        }
        int valor;
        if(aEntero(linea, valor) && valor >= minimo && valor <= maximo){
            return valor;
        }
        cout << "  Tiene que ser un numero entre " << minimo << " y " << maximo << '\n';
    }
}

// Igual pero con Enter devuelve -1, que significa "que lo elija el generador"
int leerOpcional(const string &mensaje, int minimo, int maximo){
    while(true){
        string linea = leerLinea(mensaje + " (" + to_string(minimo) + " a " + to_string(maximo) + ", Enter = al azar): ");
        if(linea.empty()){
            return -1;
        }
        int valor;
        if(aEntero(linea, valor) && valor >= minimo && valor <= maximo){
            return valor;
        }
        cout << "  Tiene que ser un numero entre " << minimo << " y " << maximo << '\n';
    }
}

void pausa(){
    leerLinea("\nEnter para volver al menu...");
}

// Corre uno de los programas de bin/ y devuelve su codigo de salida
int ejecutar(const string &programa, const string &argumentos){
    fs::path exe = carpetaBin / programa;
#ifdef _WIN32
    exe += ".exe";
#endif
    exe.make_preferred();   // pone las barras del sistema (\ en Windows)

    if(!fs::exists(exe)){
        cout << "No encuentro " << exe.string() << ", hay que compilar primero\n";
        return -1;
    }

    cout << "\nComando equivalente:\n  " << programa << ' ' << argumentos << "\n\n";
    cout.flush();   // que salga lo nuestro antes de lo que imprima el otro programa

    string cmd = "\"" + exe.string() + "\" " + argumentos;
#ifdef _WIN32
    cmd = "\"" + cmd + "\"";   // en Windows cmd.exe pide comillas extra alrededor de todo
#endif
    return system(cmd.c_str());
}

// Todos los .txt que hay dentro de datasets/
vector<fs::path> buscarDatasets(){
    vector<fs::path> archivos;
    if(!fs::is_directory("datasets")){
        return archivos;
    }
    for(auto &entrada : fs::recursive_directory_iterator("datasets")){
        if(entrada.is_regular_file() && entrada.path().extension() == ".txt"){
            archivos.push_back(entrada.path());
        }
    }
    sort(archivos.begin(), archivos.end());
    return archivos;
}

// Muestra la lista numerada y devuelve los archivos en ese mismo orden
vector<fs::path> mostrarDatasets(){
    vector<fs::path> archivos = buscarDatasets();
    if(archivos.empty()){
        cout << "No hay datasets todavia. Usa la opcion 1 o la 2 para generarlos.\n";
        return archivos;
    }

    // left / right + setw(n): alinear las columnas
    cout << right << setw(4) << "N" << "  " << left << setw(52) << "archivo" << right << setw(9) << "clientes"
         << setw(11) << "obstaculos" << setw(11) << "estaciones" << '\n';
    cout << string(89, '-') << '\n';

    for(int i = 0; i < (int)archivos.size(); i++){
        Dataset dataset;
        string error;
        cout << right << setw(4) << i + 1 << "  " << left << setw(52) << archivos[i].generic_string();   // generic_string: siempre con /
        if(cargarDataset(archivos[i].string(), dataset, error)){
            cout << right << setw(9) << dataset.clientes.size() << setw(11) << dataset.obstaculos.size()
                 << setw(11) << dataset.estaciones.size() << '\n';
        }else{
            cout << "  (no se pudo leer)\n";
        }
    }
    return archivos;
}

void opcionGenerar(){
    cout << "\n========== GENERAR DATASET ==========\n";

    vector<string> categorias = {"small", "medium", "large", "extreme"};
    vector<string> tipos = {"aleatorio", "agrupado", "muros"};

    cout << "Categoria: 1 = small, 2 = medium, 3 = large, 4 = extreme\n";
    string categoria = categorias[leerEntero("Categoria", 1, 1, 4) - 1];

    cout << "Tipo: 1 = aleatorio, 2 = agrupado (clientes en grupos), 3 = muros (obstaculos largos)\n";
    string tipo = tipos[leerEntero("Tipo", 1, 1, 3) - 1];

    int seed = leerEntero("Seed", 1, 0, 2000000000);

    // los rangos salen de la tabla de categorias del generador
    RangoCategoria r = rangoDe(categoria);
    int clientes = leerOpcional("Clientes", r.minClientes, r.maxClientes);
    int obstaculos = leerOpcional("Obstaculos", r.minObstaculos, r.maxObstaculos);
    int estaciones = leerOpcional("Estaciones", r.minEstaciones, r.maxEstaciones);

    string nombrePorDefecto = categoria + "_" + tipo + "_seed" + to_string(seed);
    string nombre = leerLinea("Nombre del dataset [" + nombrePorDefecto + "]: ");
    if(nombre.empty()){
        nombre = nombrePorDefecto;
    }
    replace(nombre.begin(), nombre.end(), ' ', '_');   // sin espacios, para que no rompa el comando

    // los datasets hechos desde el menu van a su propia carpeta para no mezclarlos con el lote
    fs::create_directories("datasets/propios");
    string salida = "datasets/propios/" + nombre + ".txt";

    string argumentos = "--categoria " + categoria + " --tipo " + tipo + " --seed " + to_string(seed);
    if(clientes >= 0)   argumentos += " --clientes " + to_string(clientes);
    if(obstaculos >= 0) argumentos += " --obstaculos " + to_string(obstaculos);
    if(estaciones >= 0) argumentos += " --estaciones " + to_string(estaciones);
    argumentos += " --nombre " + nombre + " --salida " + salida;

    ejecutar("gen", argumentos);
}

void opcionResolver(){
    cout << "\n========== RESOLVER DATASET ==========\n";

    vector<fs::path> archivos = mostrarDatasets();
    if(archivos.empty()){
        return;
    }

    int elegido = leerEntero("\nNumero del dataset", 1, 1, archivos.size());
    fs::path archivo = archivos[elegido - 1];

    vector<string> algoritmos = {"auto", "backtracking", "heldkarp", "greedy", "2opt", "random"};
    cout << "Algoritmo: 1 = auto, 2 = backtracking, 3 = Held-Karp, 4 = greedy, 5 = 2-opt, 6 = greedy-random\n";
    string algoritmo = algoritmos[leerEntero("Algoritmo", 1, 1, 6) - 1];

    // la ruta y el dibujo se guardan en resultados/menu
    fs::create_directories("resultados/menu");
    string base = "resultados/menu/" + archivo.stem().string() + "__" + algoritmo;   // stem = nombre sin extension
    string svg = base + ".svg";
    fs::remove(svg);   // por si quedo un dibujo viejo

    string argumentos = "--entrada " + archivo.generic_string() + " --algoritmo " + algoritmo
                      + " --salida " + base + ".sol --svg " + svg;
    ejecutar("solve", argumentos);

    if(fs::exists(svg)){
        string respuesta = leerLinea("\nAbrir el dibujo de la ruta? (s/n) [s]: ");
        if(respuesta.empty() || respuesta[0] == 's' || respuesta[0] == 'S'){
            fs::path ruta = fs::absolute(svg);
            ruta.make_preferred();
#ifdef _WIN32
            string cmd = "start \"\" \"" + ruta.string() + "\"";   // start abre el archivo con su programa por defecto (el navegador)
#else
            string cmd = "xdg-open \"" + ruta.string() + "\"";
#endif
            system(cmd.c_str());
        }
        cout << "Dibujo guardado en " << svg << '\n';
    }
}

void opcionJuez(){
    cout << "\n========== JUEZ ==========\n";
    cout << "1 = todos los datasets (actualiza las tablas de resultados/)\n";
    cout << "2 = solo small\n";
    cout << "3 = solo medium\n";
    cout << "4 = solo large\n";
    cout << "5 = solo extreme\n";
    cout << "6 = solo especiales\n";
    cout << "7 = solo los propios (generados desde este menu)\n";
    int opcion = leerEntero("Cuales", 1, 1, 7);

    vector<string> carpetas = {"", "small", "medium", "large", "extreme", "especiales", "propios"};
    string sub = carpetas[opcion - 1];

    string datos = "datasets";
    string salida = "resultados";
    if(!sub.empty()){
        datos += "/" + sub;
        salida += "/solo_" + sub;   // aparte, para no pisar las tablas del avance
    }
    if(!fs::is_directory(datos)){
        cout << "No existe la carpeta " << datos << '\n';
        return;
    }

    cout << "Esto puede tardar unos minutos: el backtracking usa todo su tiempo limite en los datasets\n";
    cout << "grandes (4 s en medium, 8 s en large y 15 s en extreme).\n";
    ejecutar("judge", "--datasets " + datos + " --salida " + salida);
}

int main(int argc, char** argv) {
    (void)argc;   // no se usa, esto evita el warning

    // Los .exe estan en la misma carpeta que este programa
    carpetaBin = fs::absolute(argv[0]).parent_path();

    // Si se abrio con doble clic estamos parados en bin/, y los datasets estan una carpeta mas arriba
    if(!fs::is_directory("datasets") && fs::is_directory(carpetaBin.parent_path() / "datasets")){
        fs::current_path(carpetaBin.parent_path());   // current_path(x) = cambiar de carpeta, como un cd
    }

    while(true){
        cout << "\n========== GEODRONE CHALLENGE ==========\n";
        cout << "1. Generar un dataset nuevo\n";
        cout << "2. Regenerar el lote oficial (10 small, 10 medium, 5 large y 3 extreme)\n";
        cout << "3. Ver los datasets que hay\n";
        cout << "4. Resolver un dataset\n";
        cout << "5. Correr el juez (comparar algoritmos)\n";
        cout << "6. Correr las pruebas\n";
        cout << "0. Salir\n";

        string linea = leerLinea("Opcion: ");
        int opcion;
        if(!aEntero(linea, opcion) || opcion < 0 || opcion > 6){
            cout << "Opcion invalida\n";
            continue;
        }

        if(opcion == 0){
            break;
        }else if(opcion == 1){
            opcionGenerar();
        }else if(opcion == 2){
            cout << "\n========== LOTE OFICIAL ==========\n";
            ejecutar("gen", "--lote datasets");
        }else if(opcion == 3){
            cout << "\n========== DATASETS ==========\n";
            mostrarDatasets();
        }else if(opcion == 4){
            opcionResolver();
        }else if(opcion == 5){
            opcionJuez();
        }else if(opcion == 6){
            cout << "\n========== PRUEBAS ==========\n";
            ejecutar("pruebas", "datasets");
        }
        pausa();
    }

    return 0;
}
