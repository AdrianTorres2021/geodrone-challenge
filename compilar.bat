@echo off
rem GeoDrone Challenge - compilar en Windows sin make (hace falta g++ con C++17 en el PATH)

if not exist bin mkdir bin

for %%P in (gen solve judge pruebas menu) do (
    echo Compilando %%P...
    g++ -std=c++17 -O2 -Wall -Wextra -Isrc -o bin\%%P.exe apps\%%P.cpp -static -lpsapi
    if errorlevel 1 (
        echo ERROR al compilar %%P
        exit /b 1
    )
)

echo.
echo Listo, los programas estan en la carpeta bin
echo Para usar el menu:  bin\menu.exe
