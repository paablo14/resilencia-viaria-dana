#!/usr/bin/env python3
"""
Fase E4 - Validacion con cortes de carretera documentados en prensa.
Para cada corte observado se seleccionan los tramos de esa carretera (campo ref de OSM) dentro de una
ventana alrededor de las localidades citadas y se mira si el modelo los marca como cortados.
Coordenadas de las localidades: tomadas del propio .pbf (place=*).
"""
import sys, itertools
import numpy as np, pandas as pd, osmium
from pyproj import Transformer

PBF, PROC = sys.argv[1], "datasets/procesado"
BUSCAR = {"Los Urrutias", "Bahía Bella", "Islas Menores", "Los Belones", "Los Nietos", "Los Alcázares"}
lugares = {}
for o in osmium.FileProcessor(PBF, osmium.osm.NODE).with_filter(osmium.filter.KeyFilter("place")):
    nm = o.tags.get("name")
    if nm in BUSCAR and nm not in lugares and 37.4 < o.lat < 38.0 and -1.4 < o.lon < -0.6:
        lugares[nm] = (o.lon, o.lat)
print("localidades encontradas:", {k: (round(v[0], 4), round(v[1], 4)) for k, v in lugares.items()})
tr = Transformer.from_crs("EPSG:4326", "EPSG:25830", always_xy=True)
P = {k: np.array(tr.transform(*v)) for k, v in lugares.items()}

ar = pd.read_csv(f"{PROC}/aristas.csv"); nod = pd.read_csv(f"{PROC}/nodos.csv").set_index("id")
ar["mx"] = (nod.x[ar.u].values + nod.x[ar.v].values) / 2; ar["my"] = (nod.y[ar.u].values + nod.y[ar.v].values) / 2
ar["ref"] = ar.ref.fillna("")
frac = {e: pd.read_csv(f"{PROC}/aristas_fraccion_{e}.csv").set_index("id").frac for e in ["T10", "T50", "T100", "T500"]}
cort0 = {e: set(pd.read_csv(f"{PROC}/aristas_cortadas_{e}.csv").id) for e in frac}

PRINCIPALES = ["trunk", "primary", "secondary", "tertiary"]

def ventana(refs, lugares_, radio_extra):
    """Tramos de las carreteras `refs` (por ref de OSM) o, si refs esta vacio, todas las
    carreteras principales, dentro de una ventana alrededor de las localidades citadas."""
    pts = np.array([P[l] for l in lugares_ if l in P]); c = pts.mean(0)
    r = max(np.linalg.norm(pts - c, axis=1).max(), 0) + radio_extra
    en_ventana = np.hypot(ar.mx - c[0], ar.my - c[1]) <= r
    m = en_ventana & (ar.ref.str.contains("|".join(refs), regex=True) if refs else ar.highway.isin(PRINCIPALES))
    return ar[m]

EVENTOS = [
    ("N-332 junto a Bahia Bella, entre Los Urrutias y Los Alcazares (2-oct-2026, Infobae); en OSM ya no lleva ref N-332: se usan las carreteras principales de la franja", [], ["Los Urrutias", "Los Alcázares"], 1500),
    ("RM-F54 Los Belones - Islas Menores - Los Nietos (10-oct-2025, Euronews)", ["RM-F54"], ["Los Belones", "Los Nietos", "Islas Menores"], 1500),
]
filas = []
for nombre, refs, lug, extra in EVENTOS:
    sel = ventana(refs, lug, extra)
    for e in ["T10", "T50", "T100", "T500"]:
        for crit, umb in [("cualquier contacto", 0), ("fraccion >= 50 %", .5), ("fraccion >= 90 %", .9)]:
            if umb == 0: cut = sel.id.isin(cort0[e])
            else: cut = sel.id.map(frac[e]).fillna(0) >= umb
            filas.append(dict(evento=nombre, escenario=e, criterio=crit, tramos=len(sel), tramos_cortados=int(cut.sum()),
                              longitud_cortada_m=round(sel.longitud_m[cut].sum()), detectado=bool(cut.any())))
# A-30: toda la autovia dentro de la comarca (el articulo no precisa el punto)
a30 = ar[ar.ref.str.contains("A-30", regex=False)]
for e in ["T10", "T50", "T100", "T500"]:
    for crit, umb in [("cualquier contacto", 0), ("fraccion >= 50 %", .5), ("fraccion >= 90 %", .9)]:
        cut = a30.id.isin(cort0[e]) if umb == 0 else a30.id.map(frac[e]).fillna(0) >= umb
        filas.append(dict(evento="A-30 hacia Cartagena anegada (2-oct-2026, Infobae); punto exacto no indicado", escenario=e, criterio=crit,
                          tramos=len(a30), tramos_cortados=int(cut.sum()), longitud_cortada_m=round(a30.longitud_m[cut].sum()), detectado=bool(cut.any())))
out = pd.DataFrame(filas)
out["pct_tramos_cortados"] = (100 * out.tramos_cortados / out.tramos).round(1)
glob = {(e, c): (100 * (len(cort0[e]) if u == 0 else (frac[e] >= u).sum()) / len(ar)) for e in frac for c, u in [("cualquier contacto", 0), ("fraccion >= 50 %", .5), ("fraccion >= 90 %", .9)]}
out["pct_toda_la_red"] = [round(glob[(e, c)], 1) for e, c in zip(out.escenario, out.criterio)]
out.to_csv("resultados/validacion_eventos.csv", index=False)
pd.set_option("display.width", 220); pd.set_option("display.max_colwidth", 40)
print(out[out.criterio=="fraccion >= 50 %"].assign(ev=out.evento.str[:10]).drop(columns=["evento","criterio","longitud_cortada_m"]).to_string(index=False))
