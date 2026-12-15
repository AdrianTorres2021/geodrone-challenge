# GeoDrone Challenge

Motor en C++17 que planifica rutas de reparto con un dron: sale de una base, visita a todos los clientes sin cruzar obstáculos, recarga donde la batería lo exige y vuelve. Incluye un juez tipo competencia que valida cada ruta y compara cinco algoritmos, y una versión sobre el mapa real de La Molina (Lima).

**[Ver el mapa interactivo](https://adriantorres2021.github.io/geodrone-challenge/)**

![Vuelo simulado sobre La Molina](mapa_real/imagenes/vuelo_lamolina_16.gif)

*In English: a C++17 route planner for delivery drones with polygonal obstacles, limited battery and recharge stations. It builds a visibility graph, reduces the map to a distance matrix with Dijkstra, and orders the visits with an exact branch-and-bound search or with heuristics. An independent validator and a contest-style judge check every route. The same engine, unchanged, runs on real OpenStreetMap data of a district of Lima.*

## Sobre el mapa real

El motor no sabe que está en una ciudad: un script convierte los datos de OpenStreetMap al mismo formato de dataset que usan los escenarios de prueba, y otro devuelve la ruta a latitud y longitud.

- Obstáculos: los cerros que rodean el distrito y las zonas sensibles (colegios, hospitales y clínicas). De 94 zonas salen 58 polígonos cóncavos con 932 vértices.
- Base en un campus universitario, 5 grifos reales como estaciones de cambio de batería y hasta 40 locales y direcciones reales como clientes.
- Dron con 6 km de autonomía a 15 m/s.

| Escenario | backtracking | heldkarp | greedy | 2opt | random |
|---|---|---|---|---|---|
| 8 clientes | **12.48 km** (óptimo demostrado) | 12.48 km | 13.47 km | 12.48 km | 12.48 km |
| 16 clientes | 24.21 km (tiempo agotado) | 24.55 km | 28.79 km | 25.76 km | 24.34 km |
| 40 clientes | 38.15 km (tiempo agotado) | no entra en memoria | 42.14 km | 41.35 km | **34.82 km** |

El grafo de visibilidad tiene cerca de 950 nodos y entre 20 000 y 24 000 aristas, y se construye en unos 1.5 segundos. Las 14 rutas entregadas pasan el validador independiente.

![40 clientes, vista satelital](mapa_real/imagenes/lamolina_40_satelite.png)

El [mapa interactivo](https://adriantorres2021.github.io/geodrone-challenge/) (también en `docs/index.html`) deja elegir escenario y algoritmo, compara con el greedy, lista las paradas con su nombre real y simula el vuelo con el nivel de batería. Los detalles y los supuestos están en [mapa_real/LEEME.md](mapa_real/LEEME.md).

Lo que es real y lo que no: la geografía, los cerros, los colegios, los grifos y los locales son reales; los pedidos son simulados; el dron vuela en línea recta a altura fija, sin viento, sin edificios y sin normativa aérea.

## Cómo resuelve una misión

1. **Grafo de visibilidad.** Los nodos son la base, los clientes, las estaciones y los vértices de los obstáculos. Hay arista entre dos nodos si el segmento que los une no cruza el interior de ningún obstáculo.
2. **DFS.** Si un cliente no queda en la componente de la base, la misión es infactible y se corta ahí.
3. **Dijkstra** desde cada punto de interés: el mapa queda reducido a una matriz de distancias de vuelo.
4. **Orden de visita y recargas**, con el algoritmo elegido.
5. **Armado de la ruta** punto por punto, con los vértices por donde se rodea cada obstáculo.
6. **Búsqueda binaria** de la autonomía mínima con la que ese orden todavía se puede volar.

Toda la geometría usa coordenadas enteras y producto cruz exacto, sin tolerancias: rozar el borde de un obstáculo es válido, cruzar su interior no.

Las recargas se planifican guardando, para cada punto del recorrido, las opciones (costo, batería) que no están dominadas por otra. Así se decide al final qué convenía, en vez de aplicar una regla del tipo "recargar cuando quede poco".

| Algoritmo | Qué hace | Tiempo |
|---|---|---|
| `greedy` | Vecino más cercano | O(n²) |
| `2opt` | Greedy con mejora local: invierte tramos mientras acorte | O(n²) por pasada |
| `random` | Greedy aleatorizado + 2-opt, 30 repeticiones con semilla | O(n² log n) por repetición |
| `heldkarp` | Programación dinámica con máscaras de bits: orden óptimo sin batería | O(n² · 2ⁿ) |
| `backtracking` | Búsqueda exacta con poda, llevando las opciones (costo, batería) | O(n!) en el peor caso |

Los cuatro primeros deciden el orden y después se les agregan las recargas óptimas para ese orden. El backtracking decide el orden y las recargas a la vez, y por eso es el único que demuestra el óptimo real.

Otras piezas: envolvente convexa (Andrew) para generar obstáculos, árbol de expansión mínima con Prim para la red mínima entre base y estaciones, DFS para puentes y componentes, y Floyd-Warshall solo como comprobación en las pruebas.

## Resultados del benchmark

42 escenarios (28 generados con semilla en cuatro categorías y 14 casos especiales hechos a mano) por 5 algoritmos, cada uno con el límite de tiempo y memoria de su categoría:

| Ejecuciones | AC | TLE | MLE | WA | RE |
|---|---|---|---|---|---|
| 210 | 185 | 13 | 12 | 0 | 0 |

Los TLE y MLE son de los métodos exactos: el backtracking agota el tiempo desde 18 clientes y la tabla de Held-Karp no entra en memoria desde 20. Brecha contra el óptimo demostrado, en los 15 escenarios donde se conoce:

| | greedy | 2opt | heldkarp | random |
|---|---|---|---|---|
| Small (media / máxima) | 9.31 % / 32.20 % | 3.93 % / 25.68 % | 3.82 % / 25.68 % | 0 % / 0 % |
| Medium (media / máxima) | 11.46 % / 29.73 % | 4.19 % / 14.54 % | 1.01 % / 3.90 % | 0.23 % / 1.13 % |

Held-Karp es exacto en distancia y aun así queda hasta 25.68 % arriba: el orden más corto sin batería no es el mejor cuando hay que recargar. El escenario más grande (400 clientes, 160 obstáculos, 1330 nodos) se resuelve en cerca de un segundo.

<img src="resultados/svg/small_07__backtracking.svg" width="380" alt="Ruta óptima de un escenario pequeño"> <img src="resultados/svg/extreme_03__random.svg" width="380" alt="Ruta con 400 clientes">

## Compilar y ejecutar

Hace falta g++ con C++17. En Windows (MSYS2/MinGW):

```
compilar.bat
bin\pruebas.exe datasets
bin\menu.exe
```

`pruebas` corre 2158 comprobaciones que cruzan algoritmos distintos para el mismo resultado: Dijkstra contra Floyd-Warshall, el backtracking contra fuerza bruta, las recargas contra la enumeración completa y Prim contra un DFS con umbral. También prueba el validador con rutas trucadas, que tiene que rechazar.

| Programa | Uso |
|---|---|
| `gen` | Genera escenarios con semilla: `bin\gen.exe --categoria medium --seed 42 --salida datasets\extra.txt` |
| `solve` | Resuelve uno: `bin\solve.exe --entrada datasets\small\small_07.txt --algoritmo backtracking` |
| `judge` | Corre todos los algoritmos sobre una carpeta, valida y exporta CSV: `bin\judge.exe --datasets datasets` |
| `pruebas` | Pruebas automáticas |
| `menu` | Todo lo anterior desde un menú |

Para rehacer el mapa real (necesita Python 3, sin librerías externas):

```
cd mapa_real
correr.bat
```

## Estructura

```
src/          motor: geometría, grafo, batería, algoritmos, validador, generador
apps/         los cinco programas
datasets/     42 escenarios de prueba
resultados/   tablas del benchmark y algunos dibujos
mapa_real/    conversión de OpenStreetMap, escenarios de La Molina y sus resultados
docs/         el mapa interactivo, listo para publicarse como página
```

## Límites

No modela ventanas de tiempo ni prioridades de entrega, tiempo de recarga, viento, peso de la carga ni varios drones. El costo dominante en mapas grandes es construir el grafo de visibilidad, O(V² · K): un distrito entra bien; una ciudad entera necesitaría obstáculos más gruesos o acelerar esa etapa.

## Créditos

Proyecto en equipo del curso Programación Competitiva (Universidad San Ignacio de Loyola, 2026-2). Datos del mapa © colaboradores de OpenStreetMap, bajo licencia ODbL; imágenes satelitales del visor: Esri.
