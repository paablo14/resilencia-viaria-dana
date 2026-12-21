#!/usr/bin/env python3
"""
Fase A (T3.1) - Construccion del grafo viario a partir de un extracto OSM.

Entrada : fichero .osm.pbf de la Region de Murcia
Salida  : datasets/procesado/
            nodos.csv        id, osm_id, x, y, lon, lat      (x,y en EPSG:25830)
            aristas.csv      id, u, v, longitud_m, vel_kmh, tiempo_s, sentido_unico,
                             puente, tunel, highway, nombre, ref
            aristas_geom.gpkg  geometria de cada arista (EPSG:25830)
            hospitales.csv   osm_id, nombre, categoria, nodo, lon, lat, dist_snap_m
            nucleos.csv      nombre, tipo, poblacion, nodo, lon, lat, dist_snap_m
            resumen_grafo.json  estadisticas de construccion

Modelo:
  * Nodo = interseccion o extremo de via (los nodos intermedios de una curva
    no son nodos del grafo, solo aportan longitud y geometria).
  * Arista = tramo de carretera entre dos nodos. Si es de sentido unico se
    recorre solo de u a v; en otro caso en ambos sentidos.
  * Se conserva solo la mayor componente conexa de la red base.
"""
import argparse
import csv
import json
import math
import os
from collections import defaultdict

import numpy as np
import osmium
from pyproj import Transformer
from scipy.spatial import cKDTree
from shapely.geometry import LineString

# Caja de la comarca (lon_min, lat_min, lon_max, lat_max): Mar Menor y Campo
# de Cartagena. Es un subconjunto de la caja usada en recortar_snczi.py
# (-1.40, 37.50, -0.65, 37.95), por lo que los poligonos de inundacion la cubren.
BBOX = (-1.25, 37.50, -0.65, 37.90)

# Hospitales del estudio (id de OSM). "referencia" son los dos de la definicion
# del objetivo (T1); "ampliado" se usa en la variante con tres hospitales.
HOSPITALES = {
    234124256: ("Hospital General Universitario Los Arcos del Mar Menor", "referencia"),
    296661857: ("Hospital General Universitario Santa Lucia", "referencia"),
    221251477: ("Hospital General Universitario Santa Maria del Rosell", "ampliado"),
}
POBLACION_MIN_BARRIO = 1000  # barrios (place=neighbourhood) con al menos esta poblacion

VIAS = {
    "motorway", "motorway_link", "trunk", "trunk_link", "primary", "primary_link",
    "secondary", "secondary_link", "tertiary", "tertiary_link", "unclassified",
    "residential", "living_street", "service",
}
VEL_DEFECTO = {  # km/h cuando la via no tiene maxspeed
    "motorway": 120, "motorway_link": 60, "trunk": 100, "trunk_link": 60,
    "primary": 80, "primary_link": 50, "secondary": 70, "secondary_link": 40,
    "tertiary": 60, "tertiary_link": 40, "unclassified": 50, "residential": 40,
    "living_street": 20, "service": 20,
}
SERVICE_EXCLUIDOS = {"parking_aisle", "driveway", "drive-through"}
ACCESO_NO = {"no", "private", "customers", "delivery", "agricultural", "forestry"}
SENTIDO_UNICO_IMPLICITO = {"motorway", "motorway_link"}
# place=city se excluye: su poblacion es la del municipio y duplicaria la de barrios y pedanias.
TIPOS_NUCLEO = {"town", "village", "hamlet", "suburb", "neighbourhood"}


def haversine(lon1, lat1, lon2, lat2):
    r = 6371008.8
    p1, p2 = math.radians(lat1), math.radians(lat2)
    dphi = p2 - p1
    dl = math.radians(lon2 - lon1)
    a = math.sin(dphi / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 2 * r * math.asin(math.sqrt(a))


def dentro(lon, lat):
    return BBOX[0] <= lon <= BBOX[2] and BBOX[1] <= lat <= BBOX[3]


def velocidad(tags, highway):
    """maxspeed numerico si existe; si no, la velocidad por defecto del tipo de via."""
    ms = tags.get("maxspeed", "")
    digitos = "".join(c for c in ms.split(" ")[0] if c.isdigit())
    if digitos:
        v = int(digitos)
        if "mph" in ms:
            v = round(v * 1.609)
        if 5 <= v <= 140:
            return float(v)
    return float(VEL_DEFECTO[highway])


def sentido(tags, highway):
    """Devuelve 0 (doble sentido), 1 (u->v) o -1 (v->u, hay que invertir)."""
    o = tags.get("oneway", "")
    if o in ("yes", "true", "1"):
        return 1
    if o == "-1":
        return -1
    if o == "no":
        return 0
    if tags.get("junction") in ("roundabout", "circular") or highway in SENTIDO_UNICO_IMPLICITO:
        return 1
    return 0


def leer_vias(pbf):
    """Primera pasada: devuelve lista de vias con sus nodos (id, lon, lat) dentro de la caja."""
    vias = []
    fp = osmium.FileProcessor(pbf, osmium.osm.NODE | osmium.osm.WAY).with_locations() \
        .with_filter(osmium.filter.KeyFilter("highway"))
    for o in fp:
        if not o.is_way():
            continue
        t = o.tags
        hw = t.get("highway")
        if hw not in VIAS:
            continue
        if hw == "service" and t.get("service") in SERVICE_EXCLUIDOS:
            continue
        if t.get("access") in ACCESO_NO or t.get("motor_vehicle") in ("no", "private"):
            continue
        if t.get("area") == "yes":
            continue
        pts = []
        for n in o.nodes:
            if n.location.valid():
                pts.append((n.ref, n.lon, n.lat))
        if len(pts) < 2:
            continue
        # trocear la via en tramos consecutivos que caen dentro de la caja
        tramo = []
        tramos = []
        for p in pts:
            if dentro(p[1], p[2]):
                tramo.append(p)
            else:
                if len(tramo) >= 2:
                    tramos.append(tramo)
                tramo = []
        if len(tramo) >= 2:
            tramos.append(tramo)
        if not tramos:
            continue
        sent = sentido(dict(t), hw)
        puente = 1 if t.get("bridge") not in (None, "no") else 0
        tunel = 1 if t.get("tunnel") not in (None, "no") else 0
        info = dict(
            highway=hw, vel=velocidad(dict(t), hw), sent=sent, puente=puente,
            tunel=tunel, nombre=t.get("name", ""), ref=t.get("ref", ""),
        )
        for tr in tramos:
            vias.append((tr[::-1] if sent == -1 else tr, info))
    return vias


def trocear_en_aristas(vias):
    """Convierte las vias en aristas entre intersecciones."""
    uso = defaultdict(int)
    for pts, _ in vias:
        for i, (nid, _, _) in enumerate(pts):
            uso[nid] += 2 if i in (0, len(pts) - 1) else 1
    aristas = []
    for pts, info in vias:
        inicio = 0
        for i in range(1, len(pts)):
            if uso[pts[i][0]] > 1 or i == len(pts) - 1:
                seg = pts[inicio:i + 1]
                if seg[0][0] != seg[-1][0]:  # se descartan bucles u==v
                    longitud = sum(haversine(seg[k][1], seg[k][2], seg[k + 1][1], seg[k + 1][2])
                                   for k in range(len(seg) - 1))
                    if longitud > 0:
                        aristas.append((seg, longitud, info))
                inicio = i
    return aristas


def mayor_componente(n_nodos, pares):
    padre = list(range(n_nodos))

    def find(x):
        while padre[x] != x:
            padre[x] = padre[padre[x]]
            x = padre[x]
        return x

    for a, b in pares:
        ra, rb = find(a), find(b)
        if ra != rb:
            padre[ra] = rb
    tam = defaultdict(int)
    for i in range(n_nodos):
        tam[find(i)] += 1
    mayor = max(tam, key=tam.get)
    return {i for i in range(n_nodos) if find(i) == mayor}, len(tam)


def leer_puntos_interes(pbf):
    hosp, nucleos = [], []
    fp = osmium.FileProcessor(pbf, osmium.osm.NODE | osmium.osm.WAY).with_locations() \
        .with_filter(osmium.filter.KeyFilter("amenity", "place"))
    for o in fp:
        t = o.tags
        if o.is_node():
            lon, lat = o.lon, o.lat
        elif o.is_way():
            locs = [(n.lon, n.lat) for n in o.nodes if n.location.valid()]
            if not locs:
                continue
            lon = sum(p[0] for p in locs) / len(locs)
            lat = sum(p[1] for p in locs) / len(locs)
        else:
            continue
        if not dentro(lon, lat):
            continue
        if t.get("amenity") == "hospital":
            hosp.append(dict(nombre=t.get("name", "(sin nombre)"), lon=lon, lat=lat,
                             emergency=t.get("emergency", ""), osm_id=o.id))
        elif o.is_node() and t.get("place") in TIPOS_NUCLEO and t.get("name"):
            pob = "".join(c for c in t.get("population", "") if c.isdigit())
            pob = int(pob) if pob else ""
            if t["place"] == "neighbourhood" and (pob == "" or pob < POBLACION_MIN_BARRIO):
                continue
            nucleos.append(dict(nombre=t["name"], tipo=t["place"], poblacion=pob,
                                lon=lon, lat=lat))
    return hosp, nucleos


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--pbf", required=True)
    ap.add_argument("--salida", required=True)
    args = ap.parse_args()
    os.makedirs(args.salida, exist_ok=True)

    print("1/5 Leyendo vias del .pbf ...")
    vias = leer_vias(args.pbf)
    print(f"    {len(vias)} tramos de via dentro de la caja")

    print("2/5 Troceando en aristas entre intersecciones ...")
    aristas = trocear_en_aristas(vias)
    nodos_osm = {}
    for seg, _, _ in aristas:
        for nid, lon, lat in (seg[0], seg[-1]):
            nodos_osm[nid] = (lon, lat)
    print(f"    {len(aristas)} aristas, {len(nodos_osm)} nodos (antes de filtrar componentes)")

    print("3/5 Conservando la mayor componente conexa ...")
    ids = sorted(nodos_osm)
    idx = {nid: i for i, nid in enumerate(ids)}
    pares = [(idx[s[0][0]], idx[s[-1][0]]) for s, _, _ in aristas]
    mantener, n_comp = mayor_componente(len(ids), pares)
    aristas = [a for a in aristas if idx[a[0][0][0]] in mantener]
    ids_final = sorted({a[0][0][0] for a in aristas} | {a[0][-1][0] for a in aristas})
    nuevo = {nid: i for i, nid in enumerate(ids_final)}
    print(f"    {n_comp} componentes en bruto; se conservan {len(ids_final)} nodos y {len(aristas)} aristas")

    tr = Transformer.from_crs("EPSG:4326", "EPSG:25830", always_xy=True)
    coords = {nid: nodos_osm[nid] for nid in ids_final}
    xs, ys = tr.transform([coords[n][0] for n in ids_final], [coords[n][1] for n in ids_final])

    print("4/5 Escribiendo nodos.csv, aristas.csv y geometrias ...")
    with open(os.path.join(args.salida, "nodos.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["id", "osm_id", "x", "y", "lon", "lat"])
        for i, nid in enumerate(ids_final):
            w.writerow([i, nid, f"{xs[i]:.2f}", f"{ys[i]:.2f}", f"{coords[nid][0]:.7f}", f"{coords[nid][1]:.7f}"])

    geoms, filas = [], []
    for eid, (seg, longitud, info) in enumerate(aristas):
        u, v = nuevo[seg[0][0]], nuevo[seg[-1][0]]
        tiempo = longitud / (info["vel"] / 3.6)
        filas.append([eid, u, v, f"{longitud:.2f}", f"{info['vel']:.0f}", f"{tiempo:.2f}",
                      1 if info["sent"] == 1 else 0, info["puente"], info["tunel"],
                      info["highway"], info["nombre"], info["ref"]])
        sx, sy = tr.transform([p[1] for p in seg], [p[2] for p in seg])
        geoms.append(LineString(list(zip(sx, sy))))
    with open(os.path.join(args.salida, "aristas.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["id", "u", "v", "longitud_m", "vel_kmh", "tiempo_s", "sentido_unico",
                    "puente", "tunel", "highway", "nombre", "ref"])
        w.writerows(filas)
    import geopandas as gpd
    gdf = gpd.GeoDataFrame({"id": range(len(geoms)), "puente": [f[7] for f in filas],
                            "highway": [f[9] for f in filas]}, geometry=geoms, crs="EPSG:25830")
    gdf.to_file(os.path.join(args.salida, "aristas_geom.gpkg"), driver="GPKG")

    print("5/5 Hospitales y nucleos de poblacion ...")
    hosp, nucleos = leer_puntos_interes(args.pbf)
    # Los puntos de interes se ajustan solo a nodos de la mayor componente
    # FUERTEMENTE conexa: asi un nucleo no cae en una "bolsa" de sentidos unicos
    # sin salida (artefacto de OSM) y en la red base todo es accesible.
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    orig, dest = [], []
    for f in filas:
        orig.append(f[1]); dest.append(f[2])
        if f[6] == 0:
            orig.append(f[2]); dest.append(f[1])
    mat = coo_matrix((np.ones(len(orig)), (orig, dest)), shape=(len(ids_final), len(ids_final)))
    n_scc, etiqueta = connected_components(mat, directed=True, connection="strong")
    mayor_scc = np.bincount(etiqueta).argmax()
    nodos_scc = np.where(etiqueta == mayor_scc)[0]
    print(f"    {n_scc} componentes fuertemente conexas; la mayor tiene {len(nodos_scc)} nodos")
    arbol = cKDTree(np.column_stack([np.array(xs)[nodos_scc], np.array(ys)[nodos_scc]]))

    def snap(lista):
        px, py = tr.transform([p["lon"] for p in lista], [p["lat"] for p in lista])
        dist, pos = arbol.query(np.column_stack([px, py]))
        for p, d, k in zip(lista, dist, pos):
            p["nodo"], p["dist_snap_m"] = int(nodos_scc[k]), round(float(d), 1)

    snap(hosp)
    snap(nucleos)
    elegidos = [h for h in hosp if h["osm_id"] in HOSPITALES]
    faltan = set(HOSPITALES) - {h["osm_id"] for h in elegidos}
    if faltan:
        raise SystemExit(f"No se encuentran hospitales con osm_id {faltan}")
    with open(os.path.join(args.salida, "hospitales.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["osm_id", "nombre", "categoria", "nodo", "lon", "lat", "dist_snap_m"])
        for h in sorted(elegidos, key=lambda h: h["osm_id"]):
            nombre, cat = HOSPITALES[h["osm_id"]]
            w.writerow([h["osm_id"], nombre, cat, h["nodo"], f"{h['lon']:.6f}", f"{h['lat']:.6f}", h["dist_snap_m"]])
    with open(os.path.join(args.salida, "hospitales_candidatos.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["osm_id", "nombre", "emergency", "nodo", "lon", "lat", "dist_snap_m"])
        for h in hosp:
            w.writerow([h["osm_id"], h["nombre"], h["emergency"], h["nodo"], f"{h['lon']:.6f}", f"{h['lat']:.6f}", h["dist_snap_m"]])
    with open(os.path.join(args.salida, "nucleos.csv"), "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(["nombre", "tipo", "poblacion", "nodo", "lon", "lat", "dist_snap_m"])
        for n in sorted(nucleos, key=lambda x: x["nombre"]):
            w.writerow([n["nombre"], n["tipo"], n["poblacion"], n["nodo"], f"{n['lon']:.6f}", f"{n['lat']:.6f}", n["dist_snap_m"]])

    resumen = dict(
        nodos=len(ids_final), aristas=len(aristas),
        aristas_sentido_unico=sum(1 for f in filas if f[6] == 1),
        aristas_puente=sum(f[7] for f in filas), aristas_tunel=sum(f[8] for f in filas),
        longitud_total_km=round(sum(a[1] for a in aristas) / 1000, 1),
        componentes_en_bruto=n_comp, componentes_fuertes=int(n_scc), nodos_mayor_scc=int(len(nodos_scc)), hospitales_candidatos=len(hosp), nucleos=len(nucleos),
        bbox_wgs84=BBOX,
    )
    with open(os.path.join(args.salida, "resumen_grafo.json"), "w") as f:
        json.dump(resumen, f, indent=2, ensure_ascii=False)
    print(json.dumps(resumen, indent=2, ensure_ascii=False))


if __name__ == "__main__":
    main()
