#!/usr/bin/env python3
"""
Fase A (T3.1) - Interseccion de la red viaria con las zonas inundables SNCZI.

Entrada : datasets/procesado/aristas_geom.gpkg   (aristas, EPSG:25830)
          inundable_T10/T50/T100/T500.gpkg        (salida de recortar_snczi.py)
Salida  : datasets/procesado/aristas_cortadas_T{10,50,100,500}.csv
              id, puente, tunel, highway, rios
          resumen_inundacion.json

Una arista se considera "cortada" en un escenario si su geometria intersecta
algun poligono inundable de ese periodo de retorno. Las columnas puente y tunel
permiten la variante en la que los puentes y tuneles siguen siendo transitables.
"""
import argparse
import json
import os
import time

import geopandas as gpd

ESCENARIOS = ["T10", "T50", "T100", "T500"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--procesado", required=True, help="carpeta con aristas_geom.gpkg y salida")
    ap.add_argument("--inundable", required=True, help="carpeta con inundable_T*.gpkg")
    args = ap.parse_args()

    aristas = gpd.read_file(os.path.join(args.procesado, "aristas_geom.gpkg"))
    import pandas as pd
    meta = pd.read_csv(os.path.join(args.procesado, "aristas.csv"))
    aristas = aristas.merge(meta[["id", "tunel", "longitud_m"]], on="id")
    total = len(aristas)
    resumen = {"aristas_totales": total, "escenarios": {}}

    for esc in ESCENARIOS:
        t0 = time.time()
        zonas = gpd.read_file(os.path.join(args.inundable, f"inundable_{esc}.gpkg"),
                              columns=["RIO"])
        # el arbol espacial se construye sobre las aristas y las zonas (pocas, con
        # geometria preparada) consultan contra el
        cruces = gpd.sjoin(zonas, aristas[["id", "geometry"]], how="inner",
                           predicate="intersects")
        ids = sorted(cruces["id"].unique())
        rios = cruces.groupby("id")["RIO"].agg(lambda x: "; ".join(sorted(set(map(str, x)))))
        cortadas = aristas[aristas["id"].isin(ids)].copy()
        cortadas["rios"] = cortadas["id"].map(rios)
        salida = os.path.join(args.procesado, f"aristas_cortadas_{esc}.csv")
        cortadas[["id", "puente", "tunel", "highway", "longitud_m", "rios"]].to_csv(salida, index=False)
        resumen["escenarios"][esc] = dict(
            aristas_cortadas=len(ids),
            pct_aristas=round(100 * len(ids) / total, 2),
            km_cortados=round(cortadas["longitud_m"].sum() / 1000, 1),
            de_las_cuales_puente=int(cortadas["puente"].sum()),
            de_las_cuales_tunel=int(cortadas["tunel"].sum()),
            segundos=round(time.time() - t0, 1),
        )
        print(esc, resumen["escenarios"][esc], flush=True)

    with open(os.path.join(args.procesado, "resumen_inundacion.json"), "w") as f:
        json.dump(resumen, f, indent=2, ensure_ascii=False)


if __name__ == "__main__":
    main()
