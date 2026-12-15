@echo off
rem GeoDrone sobre el mapa real de La Molina: rehace todo desde los datos ya descargados.
rem Se corre desde la carpeta mapa_real. Hace falta Python 3 y el programa ya compilado (..\bin).

if not exist ..\bin\judge.exe (
    echo Falta compilar el programa: en la carpeta de arriba, correr compilar.bat
    exit /b 1
)

echo 1. Convirtiendo el mapa a datasets...
python scripts\armar_dataset.py datos\osm_lamolina.json .
if errorlevel 1 exit /b 1

echo.
echo 2. Resolviendo con los cinco algoritmos (el juez valida cada ruta)...
..\bin\judge.exe --datasets datasets --salida resultados --solver ..\bin\solve.exe
if errorlevel 1 exit /b 1

echo.
echo 3. Llevando las rutas al mapa...
python scripts\ruta_a_mapa.py .
if errorlevel 1 exit /b 1

echo.
echo Listo: abrir visor.html en el navegador
