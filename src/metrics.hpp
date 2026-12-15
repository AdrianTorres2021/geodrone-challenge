#pragma once

// windows.h va ANTES que todo: si se incluye despues de "using namespace std"
// su tipo byte choca con std::byte de C++17
#ifdef _WIN32
    #define NOMINMAX              // evita que windows.h defina macros min y max que rompen std::min / std::max
    #define WIN32_LEAN_AND_MEAN   // carga solo lo basico de windows.h
    #define NOGDI                 // sin la parte grafica: ahi hay una funcion Polygon() que choca con nuestro Polygon
    #include <windows.h>
    #include <psapi.h>            // GetProcessMemoryInfo
#else
    #include <sys/resource.h>     // getrusage
#endif

#include <bits/stdc++.h>
using namespace std;

// Cronometro en milisegundos
struct Cronometro{
    chrono::steady_clock::time_point inicio = chrono::steady_clock::now();

    void reiniciar(){
        inicio = chrono::steady_clock::now();
    }

    double ms(){
        return chrono::duration<double, milli>(chrono::steady_clock::now() - inicio).count();
    }
};

// Memoria pico que uso el proceso, en MiB
double memoriaPicoMiB(){
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS pmc;
    if(GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))){
        return pmc.PeakWorkingSetSize / (1024.0 * 1024.0);   // viene en bytes: /1024 = KiB, /1024 otra vez = MiB
    }
    return 0;
#else
    struct rusage uso;
    getrusage(RUSAGE_SELF, &uso);
    return uso.ru_maxrss / 1024.0;   // en Linux viene en KiB
#endif
}
