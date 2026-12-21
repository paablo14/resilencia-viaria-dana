#!/usr/bin/env python3
"""Mapas de control por escenario (corte total): red, tramos cortados, zonas inundables, nucleos y hospitales."""
import sys, os
import geopandas as gpd, pandas as pd, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

PROC, RES, INUND, OUT = "datasets/procesado", "resultados", sys.argv[1], "figuras"
os.makedirs(OUT, exist_ok=True)
aristas = gpd.read_file(f"{PROC}/aristas_geom.gpkg")
nodos = pd.read_csv(f"{PROC}/nodos.csv").set_index("id")
hosp = pd.read_csv(f"{PROC}/hospitales.csv"); hosp = hosp[hosp.categoria == "referencia"]
xmin, ymin, xmax, ymax = aristas.total_bounds
for esc in (sys.argv[2:] or ["base", "T10", "T50", "T100", "T500"]):
    fig, ax = plt.subplots(figsize=(7.4, 6.2), dpi=100)
    if esc != "base":
        z = gpd.read_file(f"{INUND}/inundable_{esc}.gpkg", columns=["RIO"]).explode(index_parts=False)
        z = z[z.geom_type == "Polygon"].simplify(25, preserve_topology=False)  # solo para dibujar
        z.plot(ax=ax, color="#7fb7cf", alpha=.55, linewidth=0)
        cort = set(pd.read_csv(f"{PROC}/aristas_cortadas_{esc}.csv").id)
    else:
        cort = set()
    m = aristas.id.isin(cort)
    aristas[~m].plot(ax=ax, color="#8a959b", linewidth=.22)
    if m.any(): aristas[m].plot(ax=ax, color="#c8342b", linewidth=.45)
    acc = pd.read_csv(f"{RES}/{esc}/acceso_nucleos.csv")
    xy = nodos.loc[acc.nodo, ["x", "y"]].values
    ok = acc.accesible.values == 1
    ax.scatter(xy[ok, 0], xy[ok, 1], s=16, c="#2e8b57", edgecolors="white", linewidths=.5, zorder=5)
    ax.scatter(xy[~ok, 0], xy[~ok, 1], s=22, c="#14232b", marker="X", edgecolors="white", linewidths=.5, zorder=6)
    hx = nodos.loc[hosp.nodo, ["x", "y"]].values
    ax.scatter(hx[:, 0], hx[:, 1], s=170, c="#ffd23f", marker="*", edgecolors="#14232b", linewidths=1, zorder=7)
    ax.set_xlim(xmin, xmax); ax.set_ylim(ymin, ymax); ax.set_aspect("equal"); ax.axis("off")
    fig.savefig(f"{OUT}/mapa_{esc}.png", bbox_inches="tight", pad_inches=.02, facecolor="#f4f7f8")
    plt.close(fig); print("ok", esc, flush=True)
