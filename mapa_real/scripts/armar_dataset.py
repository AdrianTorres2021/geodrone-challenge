# Convierte los datos de OpenStreetMap de un distrito en datasets para GeoDrone.
#
#   python armar_dataset.py <osm.json> <carpeta mapa_real>
#
# Escribe:
#   datasets/lamolina_08.txt, lamolina_16.txt, lamolina_40.txt   (formato del motor, 1 unidad = 1 metro)
#   datos/lamolina_geo.json    lo necesario para volver de metros a latitud y longitud
#   datos/vista_previa.svg     dibujo rapido para revisar el resultado
#
# Como se arman los obstaculos:
#   1. Se pintan en una grilla las zonas no sobrevolables (cerros y zonas sensibles).
#   2. Se cierran los huecos de una celda y se rellenan los bolsones encerrados.
#   3. De cada mancha se saca el contorno y se simplifica: eso es un obstaculo.
# Asi las zonas que se tocan o se superponen quedan unidas en un solo poligono.
import json
import math
import random
import sys
from collections import deque
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8")
osm = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))["elements"]
carpeta = Path(sys.argv[2])

# ---------------- parametros del modelo ----------------
CELDA = 25              # metros por celda de la grilla
TOLERANCIA = 30         # cuanto se puede alejar el contorno simplificado del original, en metros
MARGEN = 200            # borde libre alrededor de todo, en metros
AUTONOMIA = 6000        # metros que vuela el dron con una bateria
VELOCIDAD = 15          # metros por segundo
SEMILLA = 2026
ESTACIONES = 5
TAMANOS = [8, 16, 40]   # clientes de cada dataset (cada uno contiene al anterior)
SEPARACION = 150        # distancia minima entre dos clientes, en metros

CERROS = {"scree", "sand", "heath", "bare_rock"}
SENSIBLES = {"school", "kindergarten", "hospital", "clinic", "prison"}
LOCALES = {"restaurant", "cafe", "pharmacy", "bank", "fast_food"}


# ---------------- de latitud y longitud a metros ----------------
distrito = next(e for e in osm if e["type"] == "relation" and e.get("tags", {}).get("boundary") == "administrative")
LAT0 = (distrito["bounds"]["minlat"] + distrito["bounds"]["maxlat"]) / 2
LON0 = (distrito["bounds"]["minlon"] + distrito["bounds"]["maxlon"]) / 2
KX = 111320 * math.cos(math.radians(LAT0))     # metros por grado de longitud a esta latitud
KY = 110574                                    # metros por grado de latitud


def metros(p):
    return ((p["lon"] - LON0) * KX, (p["lat"] - LAT0) * KY)


def piezas(e):
    """Las lineas de un elemento, en metros: una para un way, varias para una relacion."""
    if e["type"] == "way" and "geometry" in e:
        return [[metros(p) for p in e["geometry"]]]
    if e["type"] == "relation":
        return [[metros(p) for p in m["geometry"]] for m in e.get("members", []) if "geometry" in m]
    return []


def area(pts):
    s = 0
    for i in range(len(pts)):
        s += pts[i][0] * pts[(i + 1) % len(pts)][1] - pts[(i + 1) % len(pts)][0] * pts[i][1]
    return s / 2


def tipo_zona(e):
    t = e.get("tags", {})
    if t.get("natural") in CERROS:
        if e["type"] == "way" and abs(area(piezas(e)[0])) < 5000:    # menos de media hectarea: no es un cerro
            return None
        return "cerro"
    if t.get("amenity") in SENSIBLES or t.get("landuse") == "military" or "military" in t:
        return "sensible"
    return None


zonas = []     # (tipo, piezas, nombre)
for e in osm:
    if e is distrito or e["type"] == "node":
        continue
    tipo = tipo_zona(e)
    if tipo and piezas(e):
        zonas.append((tipo, piezas(e), e.get("tags", {}).get("name", "")))

todos = [p for _, ps, _ in zonas for pieza in ps for p in pieza] + [p for pieza in piezas(distrito) for p in pieza]
DX = MARGEN - min(p[0] for p in todos)
DY = MARGEN - min(p[1] for p in todos)
ANCHO = int(math.ceil((max(p[0] for p in todos) + DX + MARGEN) / CELDA)) * CELDA
ALTO = int(math.ceil((max(p[1] for p in todos) + DY + MARGEN) / CELDA)) * CELDA
NC, NF = ANCHO // CELDA, ALTO // CELDA
mover = lambda p: (p[0] + DX, p[1] + DY)
print(f"mapa de {ANCHO} x {ALTO} m, grilla de {NC} x {NF} celdas de {CELDA} m; {len(zonas)} zonas de OpenStreetMap")


# ---------------- 1. pintar las zonas en la grilla ----------------
def pintar(grilla, lineas):
    """Relleno por barrido (regla par-impar). Una celda se pinta si su centro cae dentro."""
    por_fila = {}
    for linea in lineas:
        for i in range(len(linea) - 1):
            (x1, y1), (x2, y2) = linea[i], linea[i + 1]
            if y1 == y2:
                continue
            f1 = int(math.ceil(min(y1, y2) / CELDA - 0.5))
            f2 = int(math.floor(max(y1, y2) / CELDA - 0.5))
            for f in range(max(f1, 0), min(f2, NF - 1) + 1):
                yc = (f + 0.5) * CELDA
                if (y1 <= yc) != (y2 <= yc):
                    por_fila.setdefault(f, []).append(x1 + (yc - y1) * (x2 - x1) / (y2 - y1))
    for f, xs in por_fila.items():
        xs.sort()
        for k in range(0, len(xs) - 1, 2):
            c1 = int(math.ceil(xs[k] / CELDA - 0.5))
            c2 = int(math.floor(xs[k + 1] / CELDA - 0.5))
            for c in range(max(c1, 0), min(c2, NC - 1) + 1):
                grilla[f][c] = 1


es_cerro = [bytearray(NC) for _ in range(NF)]
es_sensible = [bytearray(NC) for _ in range(NF)]
for tipo, ps, _ in zonas:
    pintar(es_cerro if tipo == "cerro" else es_sensible, [[mover(p) for p in pieza] for pieza in ps])
ocupada = [bytearray(a | b for a, b in zip(es_cerro[f], es_sensible[f])) for f in range(NF)]

OCHO = [(-1, -1), (-1, 0), (-1, 1), (0, -1), (0, 1), (1, -1), (1, 0), (1, 1)]
CUATRO = [(-1, 0), (1, 0), (0, -1), (0, 1)]


def vecinas(f, c, lista):
    for df, dc in lista:
        if 0 <= f + df < NF and 0 <= c + dc < NC:
            yield f + df, c + dc


# ---------------- 2. cerrar huecos de una celda y rellenar bolsones ----------------
crecida = [bytearray(NC) for _ in range(NF)]
for f in range(NF):
    for c in range(NC):
        if ocupada[f][c] or any(ocupada[a][b] for a, b in vecinas(f, c, OCHO)):
            crecida[f][c] = 1
for f in range(NF):
    for c in range(NC):
        # vuelve a encoger: queda ocupada si ella y todas sus vecinas estaban en la version crecida
        if not ocupada[f][c] and crecida[f][c] and all(crecida[a][b] for a, b in vecinas(f, c, OCHO)):
            ocupada[f][c] = 1


def rellenar_bolsones():
    """Lo libre que no se alcanza desde el borde del mapa esta encerrado: se marca como ocupado."""
    visto = [bytearray(NC) for _ in range(NF)]
    cola = deque()
    for f in range(NF):
        for c in range(NC):
            if (f in (0, NF - 1) or c in (0, NC - 1)) and not ocupada[f][c]:
                visto[f][c] = 1
                cola.append((f, c))
    while cola:
        f, c = cola.popleft()
        for a, b in vecinas(f, c, CUATRO):
            if not ocupada[a][b] and not visto[a][b]:
                visto[a][b] = 1
                cola.append((a, b))
    cuantas = 0
    for f in range(NF):
        for c in range(NC):
            if not ocupada[f][c] and not visto[f][c]:
                ocupada[f][c] = 1
                cuantas += 1
    return cuantas


def quitar_contactos_en_diagonal():
    """Dos celdas ocupadas que solo se tocan por la esquina darian un poligono que se toca a si mismo."""
    cuantas = 0
    for f in range(NF - 1):
        for c in range(NC - 1):
            a, b, d, e = ocupada[f][c], ocupada[f][c + 1], ocupada[f + 1][c], ocupada[f + 1][c + 1]
            if a and e and not b and not d:
                ocupada[f][c + 1] = 1
                cuantas += 1
            elif b and d and not a and not e:
                ocupada[f][c] = 1
                cuantas += 1
    return cuantas


bolsones = rellenar_bolsones()
while quitar_contactos_en_diagonal():
    bolsones += rellenar_bolsones()
print(f"celdas ocupadas: {sum(sum(fila) for fila in ocupada)} de {NF * NC} ({bolsones} eran bolsones encerrados)")

# ---------------- 3. contorno de cada mancha ----------------
mancha = [[-1] * NC for _ in range(NF)]
manchas = []
for f in range(NF):
    for c in range(NC):
        if ocupada[f][c] and mancha[f][c] < 0:
            k = len(manchas)
            celdas = []
            mancha[f][c] = k
            cola = deque([(f, c)])
            while cola:
                a, b = cola.popleft()
                celdas.append((a, b))
                for g, h in vecinas(a, b, CUATRO):
                    if ocupada[g][h] and mancha[g][h] < 0:
                        mancha[g][h] = k
                        cola.append((g, h))
            manchas.append(celdas)


def libre(f, c):
    return not (0 <= f < NF and 0 <= c < NC) or not ocupada[f][c]


def contorno(celdas):
    """Recorre el borde dejando la mancha a la izquierda (sentido antihorario). Devuelve vertices en metros."""
    siguiente = {}
    for f, c in celdas:
        if libre(f - 1, c): siguiente[(c, f)] = (c + 1, f)
        if libre(f, c + 1): siguiente[(c + 1, f)] = (c + 1, f + 1)
        if libre(f + 1, c): siguiente[(c + 1, f + 1)] = (c, f + 1)
        if libre(f, c - 1): siguiente[(c, f + 1)] = (c, f)
    inicio = min(siguiente)
    pts, p = [], inicio
    while True:
        pts.append(p)
        p = siguiente[p]
        if p == inicio:
            break
    assert len(pts) == len(siguiente), "la mancha tiene mas de un contorno"
    limpio = []      # sin los vertices que quedan en medio de un tramo recto
    for i, p in enumerate(pts):
        a, b = pts[i - 1], pts[(i + 1) % len(pts)]
        if (p[0] - a[0]) * (b[1] - p[1]) != (p[1] - a[1]) * (b[0] - p[0]):
            limpio.append((p[0] * CELDA, p[1] * CELDA))
    return limpio


# ---------------- geometria con enteros (las mismas pruebas que usa el motor) ----------------
def cruz(o, a, b):
    return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])


def signo(v):
    return (v > 0) - (v < 0)


def sobre(a, b, p):
    return cruz(a, b, p) == 0 and min(a[0], b[0]) <= p[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= p[1] <= max(a[1], b[1])


def se_tocan(a, b, c, d):
    """Verdadero si los segmentos ab y cd comparten algun punto."""
    o1, o2, o3, o4 = signo(cruz(a, b, c)), signo(cruz(a, b, d)), signo(cruz(c, d, a)), signo(cruz(c, d, b))
    if o1 != o2 and o3 != o4:
        return True
    return sobre(a, b, c) or sobre(a, b, d) or sobre(c, d, a) or sobre(c, d, b)


def dentro(poli, p):
    """1 dentro, 0 en el borde, -1 fuera (trazado de rayos)."""
    adentro = False
    for i in range(len(poli)):
        a, b = poli[i], poli[(i + 1) % len(poli)]
        if sobre(a, b, p):
            return 0
        if (a[1] > p[1]) != (b[1] > p[1]) and p[0] < a[0] + (p[1] - a[1]) * (b[0] - a[0]) / (b[1] - a[1]):
            adentro = not adentro
    return 1 if adentro else -1


def es_simple(poli):
    n = len(poli)
    if n < 3 or area(poli) == 0:
        return False
    for i in range(n):
        for j in range(i + 1, n):
            if j == i + 1 or (i == 0 and j == n - 1):      # lados vecinos: solo comparten un vertice
                continue
            if se_tocan(poli[i], poli[(i + 1) % n], poli[j], poli[(j + 1) % n]):
                return False
    for i in range(n):       # dos lados vecinos no pueden volver uno sobre el otro
        if cruz(poli[i - 1], poli[i], poli[(i + 1) % n]) == 0:
            return False
    return True


def caja(poli):
    return (min(p[0] for p in poli), min(p[1] for p in poli), max(p[0] for p in poli), max(p[1] for p in poli))


def chocan(p, q):
    a, b = caja(p), caja(q)
    if a[2] < b[0] or b[2] < a[0] or a[3] < b[1] or b[3] < a[1]:
        return False
    for i in range(len(p)):
        for j in range(len(q)):
            if se_tocan(p[i], p[(i + 1) % len(p)], q[j], q[(j + 1) % len(q)]):
                return True
    return dentro(q, p[0]) >= 0 or dentro(p, q[0]) >= 0


def simplificar(pts, tol):
    """Douglas-Peucker sobre un contorno cerrado: se parte en dos cadenas entre dos vertices extremos."""
    if tol <= 0 or len(pts) <= 4:
        return pts

    def cadena(tramo):
        quedan = [False] * len(tramo)
        quedan[0] = quedan[-1] = True
        pila = [(0, len(tramo) - 1)]
        while pila:
            i, j = pila.pop()
            a, b = tramo[i], tramo[j]
            largo = math.hypot(b[0] - a[0], b[1] - a[1]) or 1
            lejos, donde = 0, -1
            for k in range(i + 1, j):
                dist = abs(cruz(a, b, tramo[k])) / largo
                if dist > lejos:
                    lejos, donde = dist, k
            if lejos > tol:
                quedan[donde] = True
                pila += [(i, donde), (donde, j)]
        return [p for p, q in zip(tramo, quedan) if q]

    i = min(range(len(pts)), key=lambda k: pts[k])
    j = max(range(len(pts)), key=lambda k: (pts[k][0] - pts[i][0]) ** 2 + (pts[k][1] - pts[i][1]) ** 2)
    i, j = min(i, j), max(i, j)
    return cadena(pts[i:j + 1])[:-1] + cadena(pts[j:] + pts[:i + 1])[:-1]


obstaculos = []     # (poligono, tipo)
antes = 0
for celdas in sorted(manchas, key=len, reverse=True):
    borde = contorno(celdas)
    antes += len(borde)
    elegido = None
    for tol in (TOLERANCIA, TOLERANCIA * 0.6, TOLERANCIA * 0.3, 0):
        cand = simplificar(borde, tol)
        if es_simple(cand) and not any(chocan(cand, o) for o, _ in obstaculos):
            elegido = cand
            break
    if elegido is None:
        print(f"  aviso: una mancha de {len(celdas)} celdas choca con otra aun sin simplificar; se descarta")
        continue
    cerro = sum(es_cerro[f][c] for f, c in celdas) * 2 >= len(celdas)
    obstaculos.append((elegido, "cerro" if cerro else "zona sensible"))
print(f"obstaculos: {len(obstaculos)} poligonos con {sum(len(o) for o, _ in obstaculos)} vertices (el contorno sin simplificar tenia {antes})")


# ---------------- 4. base, estaciones y clientes ----------------
def punto_valido(p):
    """Dentro del mapa, con las celdas de alrededor libres y fuera de todos los obstaculos."""
    f, c = int(p[1] // CELDA), int(p[0] // CELDA)
    if not (1 <= f < NF - 1 and 1 <= c < NC - 1) or ocupada[f][c]:
        return False
    if any(ocupada[a][b] for a, b in vecinas(f, c, OCHO)):
        return False
    return all(dentro(o, p) < 0 for o, _ in obstaculos)


def centro(e):
    if e["type"] == "node":
        return mover(metros(e))
    pts = [p for pieza in piezas(e) for p in pieza]
    return mover((sum(p[0] for p in pts) / len(pts), sum(p[1] for p in pts) / len(pts)))


def entero(p):
    return (int(round(p[0])), int(round(p[1])))


usil = next(e for e in osm if "USIL" in e.get("tags", {}).get("name", ""))
base = entero(centro(usil))
if not punto_valido(base):      # el campus toca una zona ocupada: la celda libre mas cercana
    f0, c0 = base[1] // CELDA, base[0] // CELDA
    base = min(((int((c + 0.5) * CELDA), int((f + 0.5) * CELDA)) for f in range(max(1, f0 - 12), min(NF - 1, f0 + 13)) for c in range(max(1, c0 - 12), min(NC - 1, c0 + 13))
                if punto_valido((int((c + 0.5) * CELDA), int((f + 0.5) * CELDA)))), key=lambda p: (p[0] - base[0]) ** 2 + (p[1] - base[1]) ** 2)
nombre_base = usil["tags"]["name"]

# celdas a las que se llega desde la base sin pisar nada ocupado
alcanzable = [bytearray(NC) for _ in range(NF)]
fb, cb = base[1] // CELDA, base[0] // CELDA
alcanzable[fb][cb] = 1
cola = deque([(fb, cb)])
while cola:
    f, c = cola.popleft()
    for a, b in vecinas(f, c, CUATRO):
        if not ocupada[a][b] and not alcanzable[a][b]:
            alcanzable[a][b] = 1
            cola.append((a, b))


def sirve(p):
    return punto_valido(p) and alcanzable[p[1] // CELDA][p[0] // CELDA]


def lejania(p, otros):
    return min(math.hypot(p[0] - q[0], p[1] - q[1]) for q in otros)


# estaciones: grifos reales, elegidos lo mas repartidos posible
grifos = []
for e in osm:
    if e.get("tags", {}).get("amenity") == "fuel":
        p = entero(centro(e))
        if sirve(p):
            grifos.append((p, e["tags"].get("name") or e["tags"].get("brand") or "Grifo"))
grifos = [g for k, g in enumerate(grifos) if all(math.hypot(g[0][0] - h[0][0], g[0][1] - h[0][1]) > 100 for h in grifos[:k])]
estaciones = []
while len(estaciones) < ESTACIONES and len(estaciones) < len(grifos):
    ya = [base] + [p for p, _ in estaciones]
    estaciones.append(max((g for g in grifos if g not in estaciones), key=lambda g: lejania(g[0], ya)))

# clientes: locales y direcciones reales, sorteados con semilla y separados entre si
candidatos = []
for e in osm:
    t = e.get("tags", {})
    if e["type"] != "node":
        continue
    if (t.get("amenity") in LOCALES and "name" in t) or ("shop" in t and "name" in t) or "addr:housenumber" in t:
        p = entero(centro(e))
        if sirve(p):
            nombre = t.get("name") or (t.get("addr:street", "Direccion") + " " + t["addr:housenumber"])
            candidatos.append((p, nombre, e["id"]))
candidatos.sort(key=lambda c: c[2])
random.Random(SEMILLA).shuffle(candidatos)
clientes = []
ocupados = [base] + [p for p, _ in estaciones]
for p, nombre, _ in candidatos:
    if len(clientes) == max(TAMANOS):
        break
    if lejania(p, ocupados) >= SEPARACION:
        clientes.append((p, nombre))
        ocupados.append(p)
print(f"base: {nombre_base} en {base} | estaciones: {len(estaciones)} de {len(grifos)} grifos | clientes: {len(clientes)} de {len(candidatos)} lugares que sirven")

# ---------------- 5. escribir ----------------
(carpeta / "datasets").mkdir(parents=True, exist_ok=True)
(carpeta / "datos").mkdir(parents=True, exist_ok=True)
for n in TAMANOS:
    if n > len(clientes):
        print(f"  no alcanzan los clientes para el dataset de {n}")
        continue
    nombre = f"lamolina_{n:02d}"
    lineas = ["# GeoDrone Challenge - mapa real de La Molina (datos de OpenStreetMap, 1 unidad = 1 metro)",
              f"NOMBRE {nombre}", "CATEGORIA extreme", "TIPO real", f"SEED {SEMILLA}", f"MAPA {ANCHO} {ALTO}",
              f"AUTONOMIA {AUTONOMIA}", f"VELOCIDAD {VELOCIDAD}", "RETORNA 1", "BASE", f"{base[0]} {base[1]}", "CLIENTES", str(n)]
    lineas += [f"{p[0]} {p[1]}" for p, _ in clientes[:n]]
    lineas += ["ESTACIONES", str(len(estaciones))] + [f"{p[0]} {p[1]}" for p, _ in estaciones]
    lineas += ["OBSTACULOS", str(len(obstaculos))]
    lineas += [f"{len(o)} " + " ".join(f"{x} {y}" for x, y in o) for o, _ in obstaculos]
    (carpeta / "datasets" / f"{nombre}.txt").write_text("\n".join(lineas) + "\n", encoding="ascii")
    print(f"  datasets/{nombre}.txt")

geo = {
    "fuente": "OpenStreetMap (ODbL)", "distrito": distrito["tags"]["name"],
    "lat0": LAT0, "lon0": LON0, "kx": KX, "ky": KY, "dx": DX, "dy": DY, "ancho": ANCHO, "alto": ALTO, "celda": CELDA,
    "autonomia": AUTONOMIA, "velocidad": VELOCIDAD, "semilla": SEMILLA,
    "base": {"nombre": nombre_base, "x": base[0], "y": base[1]},
    "estaciones": [{"nombre": n, "x": p[0], "y": p[1]} for p, n in estaciones],
    "clientes": [{"nombre": n, "x": p[0], "y": p[1]} for p, n in clientes],
    "obstaculos": [{"tipo": t, "puntos": o} for o, t in obstaculos],
    "limite": [[[round(x, 1), round(y, 1)] for x, y in map(mover, pieza)] for pieza in piezas(distrito)],
}
(carpeta / "datos" / "lamolina_geo.json").write_text(json.dumps(geo, ensure_ascii=False), encoding="utf-8")

# dibujo rapido para revisar
K = 1500 / ANCHO
T = lambda p: f"{p[0] * K:.1f},{(ALTO - p[1]) * K:.1f}"
s = f'<svg xmlns="http://www.w3.org/2000/svg" width="1500" height="{ALTO * K:.0f}"><rect width="100%" height="100%" fill="#fafafa"/>'
for o, t in obstaculos:
    color = "#8d6e63" if t == "cerro" else "#e53935"
    s += f'<polygon points="{" ".join(T(p) for p in o)}" fill="{color}" fill-opacity="0.5" stroke="{color}" stroke-width="1"/>'
for pieza in geo["limite"]:
    s += f'<polyline points="{" ".join(T(p) for p in pieza)}" fill="none" stroke="#000" stroke-width="2"/>'
for p, _ in clientes:
    s += f'<circle cx="{T(p).split(",")[0]}" cy="{T(p).split(",")[1]}" r="5" fill="#fff" stroke="#000" stroke-width="2"/>'
for p, _ in estaciones:
    s += f'<rect x="{float(T(p).split(",")[0]) - 7:.1f}" y="{float(T(p).split(",")[1]) - 7:.1f}" width="14" height="14" fill="#00c853" stroke="#000"/>'
s += f'<circle cx="{T(base).split(",")[0]}" cy="{T(base).split(",")[1]}" r="10" fill="#ffab00" stroke="#000" stroke-width="2"/></svg>'
(carpeta / "datos" / "vista_previa.svg").write_text(s, encoding="utf-8")
print(f"  datos/lamolina_geo.json y datos/vista_previa.svg ({1500}x{ALTO * K:.0f})")
