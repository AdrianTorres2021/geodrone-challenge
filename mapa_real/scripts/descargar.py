# Descarga de OpenStreetMap lo que hace falta de un distrito: su limite, las zonas
# que pueden ser obstaculos y los lugares que pueden ser base, estaciones o clientes.
#
#   python descargar.py <id de la relacion del distrito> <archivo de salida .json>
#
# La Molina es la relacion 1944745. Los datos son de OpenStreetMap (licencia ODbL).
import json
import sys
import urllib.parse
import urllib.request

SERVIDORES = [
    "https://overpass.openstreetmap.fr/api/interpreter",
    "https://overpass-api.de/api/interpreter",
    "https://overpass.kumi.systems/api/interpreter",
]

relacion = int(sys.argv[1])
salida = sys.argv[2]
area = 3600000000 + relacion      # asi numera Overpass el area de una relacion

consulta = f"""
[out:json][timeout:180];
area({area})->.a;
(
  relation({relacion});

  // zonas que pueden ser obstaculos
  way(area.a)["landuse"~"^(military|cemetery|quarry)$"];
  relation(area.a)["landuse"~"^(military|cemetery|quarry)$"];
  way(area.a)["military"];
  way(area.a)["amenity"~"^(school|kindergarten|college|university|hospital|clinic|prison)$"];
  relation(area.a)["amenity"~"^(school|kindergarten|college|university|hospital|clinic|prison)$"];
  way(area.a)["natural"];
  relation(area.a)["natural"];
  way(area.a)["leisure"~"^(golf_course|stadium|nature_reserve)$"];
  relation(area.a)["leisure"~"^(golf_course|stadium|nature_reserve)$"];
  way(area.a)["aeroway"];
  way(area.a)["power"~"^(substation|plant)$"];

  // lugares para la base, las estaciones y los clientes
  nwr(area.a)["amenity"="fuel"];
  nwr(area.a)["shop"~"^(mall|supermarket)$"];
  node(area.a)["addr:housenumber"];
  node(area.a)["amenity"~"^(restaurant|cafe|pharmacy|bank|fast_food)$"]["name"];
  node(area.a)["shop"]["name"];
);
out geom;
"""

datos = urllib.parse.urlencode({"data": consulta}).encode()
ultimo = None
for servidor in SERVIDORES:
    try:
        pedido = urllib.request.Request(servidor, data=datos, headers={"User-Agent": "geodrone-mapa-demo/1.0"})
        with urllib.request.urlopen(pedido, timeout=240) as r:
            texto = r.read().decode("utf-8")
        respuesta = json.loads(texto)      # si el servidor devolvio un error en HTML, esto falla y se prueba el siguiente
        if not respuesta.get("elements"):
            raise ValueError("respuesta sin elementos")
        with open(salida, "w", encoding="utf-8") as f:
            f.write(texto)
        print(f"{len(respuesta['elements'])} elementos de {servidor}")
        print(f"guardado en {salida} ({len(texto) // 1024} KiB)")
        break
    except Exception as e:
        ultimo = e
        print(f"no respondio {servidor}: {e}")
else:
    sys.exit(f"ningun servidor respondio: {ultimo}")
