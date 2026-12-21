#!/usr/bin/env python3
"""Fase E6 - Figuras del analisis (criticidad, sensibilidad, rendimiento)."""
import numpy as np, pandas as pd, geopandas as gpd, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
plt.rcParams.update({"font.size": 9.5, "axes.spines.top": False, "axes.spines.right": False, "axes.grid": True,
                     "grid.color": "#dfe6ea", "grid.linewidth": .7, "axes.edgecolor": "#8a959b"})
BG, INK, ROJO, AZUL, VERDE, AMBAR = "#f4f7f8", "#14232b", "#c8342b", "#3b8ea5", "#2e8b57", "#d98a1a"
P, R, F = "datasets/procesado", "resultados", "figuras"

# ---- F1 mapa de criticidad (red base)
ar = gpd.read_file(f"{P}/aristas_geom.gpkg"); nod = pd.read_csv(f"{P}/nodos.csv").set_index("id")
pu = pd.read_csv(f"{R}/base/puentes.csv"); art = pd.read_csv(f"{R}/base/puntos_articulacion.csv")
hosp = pd.read_csv(f"{P}/hospitales.csv"); hosp = hosp[hosp.categoria == "referencia"]
fig, ax = plt.subplots(figsize=(7.2, 6.0), dpi=100); ax.grid(False)
ar.plot(ax=ax, color="#b3bcc1", linewidth=.25)
crit = ar[ar.id.isin(pu[pu.impacto >= 50].id_arista)]
crit.plot(ax=ax, color=ROJO, linewidth=2.2)
a50 = art[art.impacto >= 50]
ax.scatter(nod.x[a50.nodo], nod.y[a50.nodo], s=14, c=INK, zorder=5)
h = nod.loc[hosp.nodo]; ax.scatter(h.x, h.y, s=190, c="#ffd23f", marker="*", edgecolors=INK, linewidths=1, zorder=7)
ax.set_aspect("equal"); ax.axis("off")
fig.savefig(f"{F}/t4_criticidad_mapa.png", bbox_inches="tight", pad_inches=.02, facecolor=BG); plt.close(fig)

# ---- F2 impacto de los puentes
cats = [("1 nodo\n(calle sin salida)", (pu.impacto == 1).sum()), ("2-9", ((pu.impacto >= 2) & (pu.impacto < 10)).sum()),
        ("10-49", ((pu.impacto >= 10) & (pu.impacto < 50)).sum()), ("50-199", ((pu.impacto >= 50) & (pu.impacto < 200)).sum()), ("200+", (pu.impacto >= 200).sum())]
fig, ax = plt.subplots(figsize=(6.2, 3.4), dpi=100)
b = ax.bar([c[0] for c in cats], [c[1] for c in cats], color=[ "#b3bcc1"] * 3 + [ROJO] * 2)
for r_, c in zip(b, cats): ax.text(r_.get_x() + r_.get_width() / 2, c[1] + 60, f"{c[1]:,}".replace(",", "."), ha="center", fontsize=9)
ax.set_ylabel("Puentes de la red"); ax.set_xlabel("Nodos que quedan aislados al cortar el puente"); ax.set_ylim(0, max(c[1] for c in cats) * 1.12)
fig.savefig(f"{F}/t4_criticidad_hist.png", bbox_inches="tight", facecolor=BG); plt.close(fig)

# ---- F3 sensibilidad
s = pd.read_csv(f"{R}/sensibilidad.csv"); esc = ["T10", "T50", "T100", "T500"]; et = ["T=10", "T=50", "T=100", "T=500"]
fig, (a1, a2) = plt.subplots(1, 2, figsize=(9.6, 3.7), dpi=100)
c = s[(s.modo == "corte") & (s.puentes_transitables == 0)]
for u, col, lab in [(0, ROJO, "cualquier contacto"), (.25, AMBAR, "≥ 25 % inundado"), (.5, AZUL, "≥ 50 % inundado"), (.9, VERDE, "≥ 90 % inundado")]:
    y = [c[(c.escenario == e) & (c.umbral == u)].nucleos_sin_acceso.iloc[0] for e in esc]
    a1.plot(et, y, "o-", color=col, label=lab, lw=2)
a1.set_title("Corte total: núcleos sin acceso (de 84)", loc="left", fontsize=10.5, color=INK); a1.legend(frameon=False, fontsize=8.5); a1.set_ylim(0, 90)
p = s[(s.modo == "pen") & (s.umbral == .5) & (s.puentes_transitables == 0)]
base_med = pd.read_csv(f"{R}/base/resumen.csv").set_index("metrica").valor.coste_mediana / 60
a2.axhline(base_med, color="#8a959b", ls="--", lw=1.2); a2.text(3.02, base_med + .3, f"base {base_med:.1f}", ha="right", fontsize=8.5, color="#5a6a72")
for fac, col in [(2, VERDE), (4, AZUL), (8, ROJO)]:
    y = [p[(p.escenario == e) & (p.factor == fac)].mediana_min.iloc[0] for e in esc]
    a2.plot(et, y, "o-", color=col, label=f"vía inundada ×{fac}", lw=2)
a2.set_title("Penalización: mediana hasta el hospital (min)", loc="left", fontsize=10.5, color=INK); a2.legend(frameon=False, fontsize=8.5); a2.set_ylim(6, 23)
fig.tight_layout(); fig.savefig(f"{F}/t4_sensibilidad.png", bbox_inches="tight", facecolor=BG); plt.close(fig)

# ---- F4 rendimiento
ss = pd.read_csv(f"{R}/rendimiento_sssp.csv"); ap = pd.read_csv(f"{R}/rendimiento_apsp.csv")
pend = lambda x, y, m: np.polyfit(np.log(x[m]), np.log(y[m]), 1)[0]
m4 = ss.nodos >= 2000
ex = dict(clase=pend(ss.nodos.values, ss.ms_dijkstra_clase.values, m4.values), heap=pend(ss.nodos.values, ss.ms_dijkstra_heap.values, m4.values),
          floyd=pend(ap.nodos.values, ap.ms_floyd.values, (ap.nodos >= 200).values), dtod=pend(ap.nodos.values, ap.ms_dijkstra_todos_pares.values, (ap.nodos >= 200).values))
fig, (a1, a2) = plt.subplots(1, 2, figsize=(9.6, 3.8), dpi=100)
a1.loglog(ss.nodos, ss.ms_dijkstra_clase, "o-", color=ROJO, lw=2, label=f"Dijkstra de clase  (pendiente {ex['clase']:.2f})")
a1.loglog(ss.nodos, ss.ms_dijkstra_heap, "o-", color=AZUL, lw=2, label=f"Dijkstra con cola de prioridad  ({ex['heap']:.2f})")
a1.set_xlabel("Nodos del subgrafo"); a1.set_ylabel("ms (desde un origen)"); a1.legend(frameon=False, fontsize=8.5)
a1.set_title("Un origen a todos los nodos", loc="left", fontsize=10.5, color=INK)
a2.loglog(ap.nodos, ap.ms_floyd, "o-", color=AMBAR, lw=2, label=f"Floyd  ({ex['floyd']:.2f})")
a2.loglog(ap.nodos, ap.ms_dijkstra_todos_pares, "o-", color=AZUL, lw=2, label=f"Dijkstra desde cada nodo  ({ex['dtod']:.2f})")
a2.loglog(ap.nodos, ap.ms_warshall, "o--", color=VERDE, lw=1.6, label="Warshall (cierre transitivo)")
a2.set_xlabel("Nodos del subgrafo"); a2.set_ylabel("ms (todos los pares)"); a2.legend(frameon=False, fontsize=8.5)
a2.set_title("Todos los pares de nodos", loc="left", fontsize=10.5, color=INK)
fig.tight_layout(); fig.savefig(f"{F}/t4_rendimiento.png", bbox_inches="tight", facecolor=BG); plt.close(fig)
pd.Series(ex).round(3).to_csv(f"{R}/rendimiento_pendientes.csv", header=["pendiente_loglog"])
print({k: round(v, 2) for k, v in ex.items()}, "| speedup n max:", round(ss.ms_dijkstra_clase.iloc[-1] / ss.ms_dijkstra_heap.iloc[-1]))
