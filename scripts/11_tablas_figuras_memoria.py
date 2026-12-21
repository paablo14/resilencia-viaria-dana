#!/usr/bin/env python3
"""Genera las tablas (LaTeX) y figuras extra de la memoria a partir de los resultados reales."""
import json, numpy as np, pandas as pd, matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch
R, RH, P, T, F = "resultados", "resultados_hosp", "datasets/procesado", "memoria/tablas", "memoria/figuras"
ESC = ["T10", "T50", "T100", "T500"]; ET = {"base": "Base", "T10": "T=10", "T50": "T=50", "T100": "T=100", "T500": "T=500"}
BG, INK, ROJO, AZUL, VERDE, AMBAR = "#f4f7f8", "#14232b", "#c8342b", "#3b8ea5", "#2e8b57", "#d98a1a"
plt.rcParams.update({"font.size": 9.5, "axes.spines.top": False, "axes.spines.right": False, "axes.grid": True, "grid.color": "#dfe6ea", "axes.edgecolor": "#8a959b"})
def num(x, d=1):
    if x is None or (isinstance(x, float) and np.isnan(x)): return "--"
    s = f"{x:,.{d}f}"; return s.replace(",", "X").replace(".", ",").replace("X", ".")
def esc_tex(s): return str(s).replace("&", r"\&").replace("%", r"\%").replace("_", r"\_").replace("#", r"\#")
def tab(nombre, cabecera, filas, alin):
    with open(f"{T}/{nombre}.tex", "w", encoding="utf-8") as f:
        f.write(f"\\begin{{tabular}}{{{alin}}}\n\\toprule\n" + " & ".join(cabecera) + " \\\\\n\\midrule\n")
        for fi in filas: f.write(" & ".join(fi) + " \\\\\n")
        f.write("\\bottomrule\n\\end{tabular}\n")
rs = lambda tag, base=R: pd.read_csv(f"{base}/{tag}/resumen.csv").set_index("metrica").valor
def fila_esc(tag, nom):
    r = rs(tag); g = lambda k: float(r.get(k, np.nan))
    return [nom, num(100 * g("aristas_cortadas") / g("aristas")), num(g("conexas_n"), 0), num(100 * g("conexas_nodos_fuera_mayor") / g("nodos")),
            num(100 * g("scc_nodos_fuera_mayor") / g("nodos")), num(g("nucleos_inaccesibles"), 0), num(g("poblacion_declarada_sin_acceso"), 0),
            num(g("coste_mediana") / 60), num(g("coste_max") / 60)]
cab = ["Escenario", "Red cortada (\\%)", "Comp. conexas", "Fuera red princ. (\\%)", "Fuera SCC mayor (\\%)", "Núcleos sin acceso", "Pobl. sin acceso", "Mediana (min)", "Máx. (min)"]
al = "lrrrrrrrr"
tab("t_esc_contacto", cab, [fila_esc("base", "Base")] + [fila_esc(e, ET[e]) for e in ESC], al)
tab("t_esc_u50p", cab, [fila_esc("base", "Base")] + [fila_esc(f"{e}_u50_puentes", ET[e]) for e in ESC], al)
tab("t_esc_pen4", cab, [fila_esc("base", "Base")] + [fila_esc(f"{e}_u50_pen4", ET[e]) for e in ESC], al)

# incremento por penalizacion
bm = rs("base").coste_mediana / 60; bx = rs("base").coste_max / 60
filas = []
for e in ESC:
    r = rs(f"{e}_u50_pen4"); med, mx = r.coste_mediana / 60, r.coste_max / 60; medio = r.coste_medio / 60
    filas.append([ET[e], num(med), f"+{num(100 * (med / bm - 1), 0)}\\%", num(medio), num(mx), f"+{num(100 * (mx / bx - 1), 0)}\\%"])
tab("t_penalizacion", ["Escenario", "Mediana (min)", "Incremento", "Media (min)", "Máx. (min)", "Incremento"], filas, "lrrrrr")

# sensibilidad: nucleos sin acceso
S = pd.read_csv(f"{R}/sensibilidad.csv"); filas = []
for pu, nom in [(0, "No transitables"), (1, "Transitables")]:
    for u in [0, .25, .5, .9]:
        d = S[(S.modo == "corte") & (S.puentes_transitables == pu) & (S.umbral == u)].set_index("escenario")
        filas.append([nom if u == 0 else "", "cualquier contacto" if u == 0 else f"$\\geq$ {int(u * 100)}\\%"] + [num(d.nucleos_sin_acceso[e], 0) for e in ESC])
tab("t_sens_nucleos", ["Puentes", "Tramo cortado si inundado", "T=10", "T=50", "T=100", "T=500"], filas, "llrrrr")
filas = []
for fac in [2, 4, 8]:
    d = S[(S.modo == "pen") & (S.factor == fac) & (S.umbral == .5) & (S.puentes_transitables == 0)].set_index("escenario")
    filas.append([f"$\\times${fac}"] + [num(d.mediana_min[e]) for e in ESC] + [num(d.max_min[e]) for e in ESC])
tab("t_sens_pen", ["Factor", "Med. T=10", "T=50", "T=100", "T=500", "Máx. T=10", "T=50", "T=100", "T=500"], filas, "lrrrrrrrr")

# variantes: peso y hospitales
def nm(h): return h.replace("Hospital General Universitario ", "").replace("Santa Lucia", "Santa Lucía").replace("Santa Maria", "Santa María")
filas = []
for tag, nom in [("base", "Base"), ("T100_u50_pen4", "T=100, $\\geq$50\\%, $\\times$4")]:
    t = rs(tag); d = rs(tag + "_dist") if tag == "base" else rs("T100_u50_pen4_dist")
    filas.append([nom, num(t.coste_mediana / 60), num(t.coste_max / 60), num(d.coste_mediana / 1000), num(d.coste_max / 1000)])
tab("t_peso", ["Caso", "Mediana (min)", "Máx. (min)", "Mediana (km)", "Máx. (km)"], filas, "lrrrr")
filas = []
for tag, nom in [("base", "Base"), ("T100_u50", "T=100, $\\geq$50\\%, corte"), ("T100_u50_pen4", "T=100, $\\geq$50\\%, $\\times$4")]:
    a, b = rs(tag), rs(tag, RH)
    filas.append([nom, num(a.nucleos_inaccesibles, 0), num(a.get("coste_mediana", np.nan) / 60), num(a.get("coste_max", np.nan) / 60),
                  num(b.nucleos_inaccesibles, 0), num(b.get("coste_mediana", np.nan) / 60), num(b.get("coste_max", np.nan) / 60)])
tab("t_hospitales_var", ["Caso", "Sin acc.", "Med.", "Máx.", "Sin acc.", "Med.", "Máx."], filas, "lrrrrrr")

# rendimiento
ss = pd.read_csv(f"{R}/rendimiento_sssp.csv"); ap = pd.read_csv(f"{R}/rendimiento_apsp.csv")
tab("t_rend_sssp", ["Nodos", "Arcos", "Clase (ms)", "Cola prior. (ms)", "Cociente"],
    [[num(r.nodos, 0), num(r.arcos, 0), num(r.ms_dijkstra_clase, 2), num(r.ms_dijkstra_heap, 2), f"$\\times${num(r.ms_dijkstra_clase / r.ms_dijkstra_heap, 0)}"] for r in ss.itertuples()], "rrrrr")
tab("t_rend_apsp", ["Nodos", "Floyd (ms)", "Dijkstra todos (ms)", "Warshall (ms)", "Floyd / Dijkstra"],
    [[num(r.nodos, 0), num(r.ms_floyd, 1), num(r.ms_dijkstra_todos_pares, 1), num(r.ms_warshall, 1), f"{num(r.ms_floyd / r.ms_dijkstra_todos_pares, 1)}"] for r in ap.itertuples()], "rrrrr")
ar = pd.read_csv(f"{P}/aristas.csv"); nodos = 38595; m = len(ar); arcos_sal = 2 * m - int(ar.sentido_unico.sum())
arc_bytes = 24 * (arcos_sal * 2 + 2 * m)
tab("t_memoria", ["Representación", "Memoria aprox."],
    [["Matriz de adyacencia de booleanos ($|V|^2$ bytes)", f"{num(nodos**2 / 1e9, 1)} GB"], ["Matriz de costes de reales (8 bytes)", f"{num(nodos**2 * 8 / 1e9, 1)} GB"],
     ["Listas de adyacencia (salientes, entrantes y no dirigida)", f"{num(arc_bytes / 1e6, 1)} MB"]], "lr")

# validacion
V = pd.read_csv(f"{R}/validacion_eventos.csv"); V = V[V.criterio == "fraccion >= 50 %"]; filas = []
nom_ev = {"N-332": "Franja Los Urrutias--Los Alcázares (2-oct-2026)", "RM-F54": "RM-F54 Los Belones--Los Nietos (oct-2025)", "A-30": "A-30 hacia Cartagena (2-oct-2026)"}
for k, n_ in nom_ev.items():
    v = V[V.evento.str.startswith(k)].set_index("escenario")
    filas.append([n_, num(v.tramos.iloc[0], 0)] + [f"{num(v.pct_tramos_cortados[e])} / {num(v.pct_toda_la_red[e])} ({num(v.pct_tramos_cortados[e] / v.pct_toda_la_red[e])}$\\times$)" for e in ESC])
tab("t_validacion", ["Corte documentado", "Tramos"] + [ET[e] for e in ESC], filas, "lrllll")

# verificacion
Vn = pd.read_csv("verificacion/verificacion_networkx.csv")
nombres = {"conexas": "Componentes conexas (BFS)", "articulacion": "Puntos de articulación (Tarjan)", "puentes": "Puentes (Tarjan)", "scc": "Componentes fuertemente conexas",
           "acceso": "Acceso núcleo--hospital (Dijkstra)", "coste": "Coste máximo núcleo--hospital (Dijkstra)"}
filas = []
for k, n_ in nombres.items():
    d = Vn[Vn.comprobacion.str.startswith(k)]; filas.append([n_, num(len(d), 0), num(int(d.coincide.sum()), 0)])
filas.append(["\\textbf{Total}", f"\\textbf{{{len(Vn)}}}", f"\\textbf{{{int(Vn.coincide.sum())}}}"])
tab("t_verificacion", ["Comprobación", "Realizadas", "Coinciden"], filas, "lrr")

# criticidad
pu = pd.read_csv(f"{R}/base/puentes.csv"); ap_ = pd.read_csv(f"{R}/base/puntos_articulacion.csv")
cats = [("1 nodo (calle sin salida)", 1, 1), ("2 a 9", 2, 9), ("10 a 49", 10, 49), ("50 a 199", 50, 199), ("200 o más", 200, 10**9)]
tab("t_criticidad", ["Nodos aislados", "Puentes", "Puntos de articulación"],
    [[n_, num(((pu.impacto >= a) & (pu.impacto <= b)).sum(), 0), num(((ap_.impacto >= a) & (ap_.impacto <= b)).sum(), 0)] for n_, a, b in cats]
    + [["\\textbf{Total}", f"\\textbf{{{num(len(pu), 0)}}}", f"\\textbf{{{num(len(ap_), 0)}}}"]], "lrr")

# hospitales
H = pd.read_csv(f"{P}/hospitales.csv")
tab("t_hospitales", ["Hospital", "Categoría", "Distancia de ajuste al grafo (m)"], [[esc_tex(nm(r.nombre)), r.categoria, num(r.dist_snap_m)] for r in H.itertuples()], "llr")

# grafo
J = json.load(open(f"{P}/resumen_grafo.json")); I = json.load(open(f"{P}/resumen_inundacion.json"))
tab("t_grafo", ["Magnitud", "Valor"], [["Nodos (intersecciones y extremos de vía)", num(J["nodos"], 0)], ["Aristas (tramos)", num(J["aristas"], 0)],
    ["Aristas de sentido único", num(J["aristas_sentido_unico"], 0)], ["Aristas con puente / con túnel", f"{num(J['aristas_puente'], 0)} / {num(J['aristas_tunel'], 0)}"],
    ["Longitud total de la red (km)", num(J["longitud_total_km"])], ["Componentes conexas antes de filtrar", num(J["componentes_en_bruto"], 0)],
    ["Componentes fuertemente conexas (red completa)", num(J["componentes_fuertes"], 0)], ["Nodos de la mayor componente fuerte", num(J["nodos_mayor_scc"], 0)],
    ["Núcleos de población considerados", num(J["nucleos"], 0)]], "lr")
tab("t_cruce", ["Escenario", "Tramos que tocan agua", "\\% de la red", "km", "Con puente", "Con túnel"],
    [[ET[e], num(I["escenarios"][e]["aristas_cortadas"], 0), num(I["escenarios"][e]["pct_aristas"]), num(I["escenarios"][e]["km_cortados"]), num(I["escenarios"][e]["de_las_cuales_puente"], 0), num(I["escenarios"][e]["de_las_cuales_tunel"], 0)] for e in ESC], "lrrrrr")

# vulnerables y reparto por hospital
def acc(tag): a = pd.read_csv(f"{R}/{tag}/acceso_nucleos.csv"); a["h"] = a.hospital_mas_cercano.fillna("").map(nm); return a
b = acc("base"); p4 = acc("T100_u50_pen4"); mm = b.merge(p4, on=["nucleo", "nodo"], suffixes=("_b", "_p"))
mm["dif"] = (mm.coste_p - mm.coste_b) / 60; mm["rel"] = 100 * (mm.coste_p / mm.coste_b - 1); mm["base_min"] = mm.coste_b / 60; mm["esc_min"] = mm.coste_p / 60
top = mm.sort_values("dif", ascending=False).head(10)
tab("t_vulnerables", ["Núcleo", "Base (min)", "T=100 $\\times$4 (min)", "Incremento (min)", "Incremento (\\%)"],
    [[esc_tex(r.nucleo), num(r.base_min), num(r.esc_min), f"+{num(r.dif)}", f"+{num(r.rel, 0)}\\%"] for r in top.itertuples()], "lrrrr")
fig, ax = plt.subplots(figsize=(6.6, 3.8), dpi=110); t10 = mm.sort_values("dif").tail(12)
ax.barh(t10.nucleo, t10.base_min, color="#b3bcc1", label="Base"); ax.barh(t10.nucleo, t10.dif, left=t10.base_min, color=ROJO, label="Incremento en T=100 ($\\times$4)")
ax.set_xlabel("Minutos hasta el hospital más cercano"); ax.legend(frameon=False, fontsize=8.5, loc="lower right"); ax.grid(axis="y", visible=False)
fig.savefig(f"{F}/fig_vulnerables.png", bbox_inches="tight", facecolor=BG); plt.close(fig)

# tiempos por nucleo (boxplot) y reparto hospitales
datos = [("Base", b.coste.values / 60)] + [(ET[e], acc(f"{e}_u50_pen4").coste.values / 60) for e in ESC]
fig, ax = plt.subplots(figsize=(6.6, 3.6), dpi=110)
bp = ax.boxplot([d[1] for d in datos], tick_labels=[d[0] for d in datos], patch_artist=True, widths=.55, medianprops=dict(color=INK, lw=1.6), flierprops=dict(marker="o", ms=3, mfc="#8a959b", mec="none"))
for patch, col in zip(bp["boxes"], ["#b3bcc1", VERDE, AZUL, AMBAR, ROJO]): patch.set_facecolor(col); patch.set_alpha(.85)
ax.set_ylabel("Minutos hasta el hospital más cercano")
fig.savefig(f"{F}/fig_tiempos.png", bbox_inches="tight", facecolor=BG); plt.close(fig)
hs = sorted(set(b.h) - {""}); filas = []; barras = {}
for tag, nom in [("base", "Base")] + [(f"{e}_u50_pen4", ET[e] + " $\\times$4") for e in ESC]:
    a = acc(tag); c = [int((a.h == h).sum()) for h in hs]; barras[nom.replace("$\\times$", "×")] = c
    filas.append([nom] + [num(x, 0) for x in c])
tab("t_reparto", ["Caso"] + hs, filas, "l" + "r" * len(hs))
fig, ax = plt.subplots(figsize=(6.6, 3.4), dpi=110); izq = np.zeros(len(barras)); cols = [AZUL, AMBAR, VERDE]
for i, h in enumerate(hs):
    v = np.array([barras[k][i] for k in barras]); ax.barh(list(barras), v, left=izq, color=cols[i % 3], label=h); izq += v
ax.invert_yaxis(); ax.set_xlabel("Núcleos asignados al hospital"); ax.legend(frameon=False, fontsize=8.5, ncol=2, loc="lower center", bbox_to_anchor=(.5, 1.0)); ax.grid(axis="y", visible=False)
fig.savefig(f"{F}/fig_hospitales.png", bbox_inches="tight", facecolor=BG); plt.close(fig)

# fragmentacion por criterio
fig, ax = plt.subplots(figsize=(6.8, 3.6), dpi=110); x = np.arange(4); w = .2
for i, (u, lab, col) in enumerate([(0, "cualquier contacto", ROJO), (.25, "$\\geq$ 25 %", AMBAR), (.5, "$\\geq$ 50 %", AZUL), (.9, "$\\geq$ 90 %", VERDE)]):
    d = S[(S.modo == "corte") & (S.puentes_transitables == 0) & (S.umbral == u)].set_index("escenario")
    ax.bar(x + (i - 1.5) * w, [d.nodos_fuera_red_principal_pct[e] for e in ESC], w, color=col, label=lab)
ax.set_xticks(x, [ET[e] for e in ESC]); ax.set_ylabel("% de nodos fuera de la red principal"); ax.legend(frameon=False, fontsize=8.5, title="Tramo cortado si está inundado", title_fontsize=8.5)
fig.savefig(f"{F}/fig_fragmentacion.png", bbox_inches="tight", facecolor=BG); plt.close(fig)

# diagrama de flujo
fig, ax = plt.subplots(figsize=(9.6, 2.5), dpi=110); ax.axis("off"); ax.set_xlim(0, 100); ax.set_ylim(0, 26)
cajas = [("OpenStreetMap\n(.osm.pbf)\n+ SNCZI (4 shp)", "#e3eef2"), ("Preprocesado\nPython\n(scripts 00--02, 06)", "#e3eef2"), ("CSV: nodos, aristas,\nnúcleos, hospitales,\naristas cortadas", "#f1ecd9"),
         ("Núcleo C++\nBFS, Tarjan, SCC,\nDijkstra, Floyd", "#f6e3e0"), ("Resultados CSV\n+ verificación\nNetworkX", "#f1ecd9"), ("Análisis y\nfiguras\nPython", "#e3eef2")]
for i, (t, c) in enumerate(cajas):
    x0 = 1 + i * 16.6
    ax.add_patch(FancyBboxPatch((x0, 4), 14, 18, boxstyle="round,pad=0.3,rounding_size=1.2", fc=c, ec="#8a959b")); ax.text(x0 + 7, 13, t, ha="center", va="center", fontsize=8.2, color=INK)
    if i < 5: ax.annotate("", xy=(x0 + 16.2, 13), xytext=(x0 + 14.6, 13), arrowprops=dict(arrowstyle="->", color=INK))
fig.savefig(f"{F}/fig_flujo.png", bbox_inches="tight", facecolor="white"); plt.close(fig)
print("ok:", len(list(__import__('os').scandir(T))), "tablas")
