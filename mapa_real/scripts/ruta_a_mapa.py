# Lleva las rutas que dejo el juez (en metros) de vuelta a latitud y longitud.
#
#   python ruta_a_mapa.py <carpeta mapa_real>
#
# Lee   datos/lamolina_geo.json, resultados/resultados.csv y resultados/rutas/*.sol
# Deja  visor.html                 mapa interactivo (Leaflet) con todo adentro
#       ../docs/index.html         copia del visor, para publicarlo como pagina web
#       resultados/geojson/*.geojson   una ruta por archivo, para abrir en cualquier visor de mapas
import csv
import json
import sys
from pathlib import Path

sys.stdout.reconfigure(encoding="utf-8")
carpeta = Path(sys.argv[1])
geo = json.loads((carpeta / "datos" / "lamolina_geo.json").read_text(encoding="utf-8"))


def latlon(x, y):
    return [round(geo["lat0"] + (y - geo["dy"]) / geo["ky"], 6), round(geo["lon0"] + (x - geo["dx"]) / geo["kx"], 6)]


def con_latlon(p):
    lat, lon = latlon(p["x"], p["y"])
    return {**p, "lat": lat, "lon": lon}


NOTAS = {"backtracking": "exacto, con batería", "heldkarp": "exacto sin batería, luego recargas", "greedy": "vecino más cercano",
         "2opt": "greedy con mejora local", "random": "greedy aleatorizado + 2-opt, 30 repeticiones"}


def leer_ruta(archivo):
    """Los puntos de la ruta de un .sol: tipo (B base, C cliente, E estacion, V vertice de paso), numero, x, y."""
    lineas = archivo.read_text(encoding="utf-8").split("\n")
    for i, l in enumerate(lineas):
        if l.startswith("RUTA "):
            return [(t, int(n), float(x), float(y)) for t, n, x, y in (lineas[i + 1 + k].split() for k in range(int(l.split()[1])))]
    return []


corridas = []
(carpeta / "resultados" / "geojson").mkdir(parents=True, exist_ok=True)
for f in csv.DictReader((carpeta / "resultados" / "resultados.csv").open(encoding="utf-8")):
    n = int(f["clientes"])
    ruta = []
    sol = carpeta / "resultados" / "rutas" / f"{f['dataset']}__{f['algoritmo']}.sol"
    if f["costo"] and sol.exists():
        for tipo, num, x, y in leer_ruta(sol):
            lat, lon = latlon(x, y)
            # en el .sol las estaciones van numeradas despues de los clientes: n + 1 es la primera
            ruta.append({"tipo": tipo, "id": num - n - 1 if tipo == "E" else num, "x": x, "y": y, "lat": lat, "lon": lon})
    corridas.append({"dataset": f["dataset"], "clientes": n, "algoritmo": f["algoritmo"], "veredicto": f["veredicto"], "estado": f["estado"],
                     "costo": float(f["costo"]) if f["costo"] else None, "recargas": int(f["recargas"]) if f["recargas"] else None,
                     "ms": float(f["t_total_ms"]), "nodos": int(f["nodos"]), "aristas": int(f["aristas"]), "nota": NOTAS.get(f["algoritmo"], ""), "ruta": ruta})
    if ruta:
        puntos = [{"type": "Feature", "properties": {"tipo": {"B": "base", "C": "cliente", "E": "recarga"}[p["tipo"]], "numero": p["id"]},
                   "geometry": {"type": "Point", "coordinates": [p["lon"], p["lat"]]}} for p in ruta[:-1] if p["tipo"] != "V"]
        linea = {"type": "Feature", "properties": {"dataset": f["dataset"], "algoritmo": f["algoritmo"], "estado": f["estado"],
                                                   "distancia_m": round(float(f["costo"]), 2), "recargas": int(f["recargas"])},
                 "geometry": {"type": "LineString", "coordinates": [[p["lon"], p["lat"]] for p in ruta]}}
        (carpeta / "resultados" / "geojson" / f"{f['dataset']}__{f['algoritmo']}.geojson").write_text(
            json.dumps({"type": "FeatureCollection", "features": [linea] + puntos}, ensure_ascii=False), encoding="utf-8")

datos = {
    "autonomia": geo["autonomia"], "velocidad": geo["velocidad"], "semilla": geo["semilla"],
    "base": con_latlon(geo["base"]),
    "estaciones": [con_latlon(e) for e in geo["estaciones"]],
    "clientes": [con_latlon(c) for c in geo["clientes"]],
    "obstaculos": [{"tipo": o["tipo"], "puntos": [latlon(x, y) for x, y in o["puntos"]]} for o in geo["obstaculos"]],
    "vertices": sum(len(o["puntos"]) for o in geo["obstaculos"]),
    "limite": [[latlon(x, y) for x, y in pieza] for pieza in geo["limite"]],
    "corridas": corridas,
}
plantilla = (Path(__file__).parent / "visor_plantilla.html").read_text(encoding="utf-8")
pagina = plantilla.replace("/*DATOS*/", json.dumps(datos, ensure_ascii=False))
(carpeta / "visor.html").write_text(pagina, encoding="utf-8")
publicado = carpeta.resolve().parent / "docs"      # la misma pagina, donde la sirve GitHub Pages
publicado.mkdir(exist_ok=True)
(publicado / "index.html").write_text(pagina, encoding="utf-8")
print(f"{len(corridas)} corridas, {sum(1 for c in corridas if c['ruta'])} con ruta")
print("visor.html, ../docs/index.html y resultados/geojson/ listos")
