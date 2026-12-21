#!/usr/bin/env python3
"""
Fase E1 - Fraccion inundada de cada arista y escenario.

Se muestrea cada arista cada ~15 m y se cuenta que proporcion de los puntos cae dentro de
las zonas inundables. Salida: datasets/procesado/aristas_fraccion_T*.csv  (id, puente, tunel, frac)
Permite cortar una arista solo si frac >= umbral (en lugar de "cualquier contacto").
Uso: python 06_fraccion_inundada.py <carpeta con inundable_T*.gpkg> [T10 T50 ...]
"""
import sys, time
import numpy as np, pandas as pd, geopandas as gpd, shapely

PROC, INUND, PASO = "datasets/procesado", sys.argv[1], 15.0
escenarios = sys.argv[2:] or ["T10", "T50", "T100", "T500"]
ar = gpd.read_file(f"{PROC}/aristas_geom.gpkg")
meta = pd.read_csv(f"{PROC}/aristas.csv")
geoms = ar.geometry.values
n_pts = np.maximum(2, np.ceil(shapely.length(geoms) / PASO).astype(int))
idx = np.repeat(np.arange(len(geoms)), n_pts)
offs = np.concatenate([(np.arange(k) + 0.5) / k for k in n_pts])
pts = shapely.line_interpolate_point(geoms[idx], offs, normalized=True)
x, y = shapely.get_x(pts), shapely.get_y(pts)
print(f"{len(x)} puntos de muestreo", flush=True)

for esc in escenarios:
    t0 = time.time()
    z = gpd.read_file(f"{INUND}/inundable_{esc}.gpkg", columns=[]).explode(index_parts=False)
    polis = z[z.geom_type == "Polygon"].geometry.values
    dentro = np.zeros(len(x), dtype=bool)
    for p in polis:
        shapely.prepare(p)
        minx, miny, maxx, maxy = p.bounds
        sel = np.where((x >= minx) & (x <= maxx) & (y >= miny) & (y <= maxy) & ~dentro)[0]
        if len(sel):
            dentro[sel] = shapely.contains_xy(p, x[sel], y[sel])
    frac = np.bincount(idx, weights=dentro, minlength=len(geoms)) / n_pts
    out = pd.DataFrame({"id": meta.id, "puente": meta.puente, "tunel": meta.tunel, "frac": frac.round(3)})
    out = out[out.frac > 0]
    out.to_csv(f"{PROC}/aristas_fraccion_{esc}.csv", index=False)
    print(esc, f"{len(polis)} poligonos; aristas con agua: {len(out)}; frac>=0.5: {(out.frac >= .5).sum()}; "
          f"frac>=0.9: {(out.frac >= .9).sum()}; {time.time() - t0:.0f}s", flush=True)
