# GeoDrone sobre el mapa real de La Molina

El mismo motor en C++ del trabajo final, sin cambiarle una línea, resolviendo un reparto con dron sobre el distrito de La Molina (Lima). Esta carpeta no forma parte de la entrega del curso.

![Ruta óptima con 8 clientes](imagenes/lamolina_08_optimo.png)

## Cómo funciona

1. `scripts/descargar.py` baja de OpenStreetMap el límite del distrito, los cerros, los colegios, los centros de salud, los grifos y los locales.
2. `scripts/armar_dataset.py` convierte eso en datasets con el formato del motor (1 unidad = 1 metro, coordenadas enteras).
3. El juez del proyecto (`bin/judge.exe`) resuelve cada dataset con los cinco algoritmos y valida cada ruta.
4. `scripts/ruta_a_mapa.py` devuelve las rutas a latitud y longitud y arma `visor.html`.

## Cómo repetirlo

Con el programa ya compilado (`compilar.bat` en la carpeta de arriba) y Python 3, desde esta carpeta:

```
correr.bat
```

Eso rehace los datasets, corre el juez y regenera `visor.html`. Para bajar de nuevo los datos del mapa (no hace falta, ya están en `datos/`):

```
python scripts\descargar.py 1944745 datos\osm_lamolina.json
```

`visor.html` se abre con doble clic; necesita internet para el fondo del mapa. Se puede abrir directo en un escenario: `visor.html#lamolina_40/random/satelite`.

## El modelo

| En el motor | En La Molina |
|---|---|
| Obstáculos | Cerros (`natural` = scree, sand, heath, bare_rock) y zonas sensibles (colegios, hospitales y clínicas) |
| Base | Campus de la USIL |
| Estaciones | 5 grifos reales, elegidos lo más repartidos posible |
| Clientes | Locales y direcciones reales de OpenStreetMap, sorteados con semilla y separados al menos 150 m |
| Autonomía | 6000 m |
| Velocidad | 15 m/s |

Los obstáculos se arman así: las zonas se pintan en una grilla de 25 m, se cierran los huecos de una celda, se rellenan los bolsones encerrados y de cada mancha se saca el contorno, que se simplifica con una tolerancia de 30 m. Así las zonas que se tocan o se superponen quedan unidas en un solo polígono, que puede ser cóncavo. De 94 zonas de OpenStreetMap salen 58 polígonos con 932 vértices.

## Resultados

Grafo de visibilidad: 946 a 978 nodos y entre 20 000 y 24 000 aristas; se construye en unos 1.5 s.

| Escenario | backtracking | heldkarp | greedy | 2opt | random |
|---|---|---|---|---|---|
| 8 clientes | **12.48 km** (óptimo) | 12.48 km | 13.47 km | 12.48 km | 12.48 km |
| 16 clientes | 24.21 km (TLE) | 24.55 km | 28.79 km | 25.76 km | 24.34 km |
| 40 clientes | 38.15 km (TLE) | no entra en memoria | 42.14 km | 41.35 km | **34.82 km** |

Las 14 rutas entregadas pasan el validador independiente. Con 16 y 40 clientes el backtracking agota los 15 segundos y entrega la mejor ruta que llevaba, sin demostrar que sea la óptima.

## Qué es real y qué no

- Reales: el mapa, los cerros, los colegios, los centros de salud, los grifos y los locales.
- Simulados: los pedidos (lugares sorteados) y el uso de los grifos como puntos de cambio de batería.
- Simplificaciones: el dron vuela en línea recta a altura fija, sin viento, sin edificios y sin normativa aérea. Los cerros se tratan como muros: no se pasan por encima.

## Archivos

- `datos/osm_lamolina.json`: lo descargado de OpenStreetMap.
- `datos/lamolina_geo.json`: lo necesario para pasar de metros a latitud y longitud, con los nombres reales de cada punto.
- `datasets/`: los tres escenarios en el formato del motor.
- `resultados/`: tablas del juez, rutas (`rutas/`), dibujos del motor (`svg/`) y una ruta por archivo en GeoJSON (`geojson/`).
- `imagenes/`: capturas del visor.

Datos del mapa © colaboradores de OpenStreetMap, licencia ODbL. Imágenes satelitales del visor: Esri.
