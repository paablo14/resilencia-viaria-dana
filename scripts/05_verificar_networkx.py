#!/usr/bin/env python3
"""
Fase D - Verificacion del nucleo C++ con una implementacion independiente (NetworkX).

Para cada configuracion (escenario, puentes, penalizacion) ejecuta el programa C++,
reconstruye el mismo grafo con NetworkX y compara:
  * componentes conexas (numero, mayor, nodos fuera de la mayor)
  * puntos de articulacion y puentes (conjuntos exactos)
  * componentes fuertemente conexas (numero, mayor, nodos fuera de la mayor)
  * coste hasta el hospital mas cercano de cada nucleo (Dijkstra)
Salida: verificacion/verificacion_networkx.csv
"""
import subprocess, sys
import networkx as nx, pandas as pd

PROC, RES = "datasets/procesado", "resultados"
nod = pd.read_csv(f"{PROC}/nodos.csv"); N = len(nod)
ar = pd.read_csv(f"{PROC}/aristas.csv")
hosp = pd.read_csv(f"{PROC}/hospitales.csv"); hosp = hosp[hosp.categoria == "referencia"]
CONFIGS = [("base", False, None), ("T10", False, None), ("T50", False, None), ("T100", False, None),
           ("T500", False, None), ("T10", True, None), ("T100", True, None), ("T500", True, None),
           ("T100", False, 4), ("T500", False, 4)]
filas = []

def registrar(cfg, comp, cpp, nx_val, tol=0):
    filas.append(dict(config=cfg, comprobacion=comp, cpp=cpp, networkx=nx_val, coincide=abs(cpp - nx_val) <= tol))

for esc, puentes, factor in CONFIGS:
    etiqueta = esc + ("_puentes" if puentes else "") + (f"_pen{factor}" if factor else "")
    cmd = ["./aed_grafos", "--escenario", esc, "--salida", RES]
    if puentes: cmd.append("--puentes")
    if factor: cmd += ["--factor", str(factor)]
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    r = pd.read_csv(f"{RES}/{etiqueta}/resumen.csv").set_index("metrica").valor

    cortadas = set()
    if esc != "base":
        c = pd.read_csv(f"{PROC}/aristas_cortadas_{esc}.csv")
        if puentes: c = c[(c.puente == 0) & (c.tunel == 0)]
        cortadas = set(c.id)
    usable = ar[~ar.id.isin(cortadas)] if factor is None else ar
    peso = lambda row: row.tiempo_s * (factor if (factor and row.id in cortadas) else 1)

    # --- vista no dirigida (simple, con multiplicidad)
    U = nx.Graph(); U.add_nodes_from(range(N))
    mult = {}
    for row in usable.itertuples():
        k = frozenset((row.u, row.v)); mult[k] = mult.get(k, 0) + 1
        U.add_edge(row.u, row.v)
    comps = sorted((len(c) for c in nx.connected_components(U)), reverse=True)
    registrar(etiqueta, "conexas_n", int(r.conexas_n), len(comps))
    registrar(etiqueta, "conexas_mayor", int(r.conexas_mayor), comps[0])
    registrar(etiqueta, "conexas_fuera_mayor", int(r.conexas_nodos_fuera_mayor), N - comps[0])

    art_nx = set(nx.articulation_points(U))
    art_cpp = set(pd.read_csv(f"{RES}/{etiqueta}/puntos_articulacion.csv").nodo)
    registrar(etiqueta, "articulacion_n", len(art_cpp), len(art_nx))
    registrar(etiqueta, "articulacion_conjunto_distinto", len(art_cpp ^ art_nx), 0)
    puentes_nx = {frozenset(e) for e in nx.bridges(U) if mult[frozenset(e)] == 1}
    ids = pd.read_csv(f"{RES}/{etiqueta}/puentes.csv").id_arista
    uv = ar.set_index("id")
    puentes_cpp = {frozenset((uv.u[i], uv.v[i])) for i in ids}
    registrar(etiqueta, "puentes_n", len(puentes_cpp), len(puentes_nx))
    registrar(etiqueta, "puentes_conjunto_distinto", len(puentes_cpp ^ puentes_nx), 0)

    # --- grafo dirigido con pesos (minimo entre arcos paralelos)
    D = nx.DiGraph(); D.add_nodes_from(range(N))
    def arco(a, b, w):
        if D.has_edge(a, b): D[a][b]["w"] = min(D[a][b]["w"], w)
        else: D.add_edge(a, b, w=w)
    for row in usable.itertuples():
        w = peso(row); arco(row.u, row.v, w)
        if not row.sentido_unico: arco(row.v, row.u, w)
    scc = sorted((len(c) for c in nx.strongly_connected_components(D)), reverse=True)
    registrar(etiqueta, "scc_n", int(r.scc_n), len(scc))
    registrar(etiqueta, "scc_mayor", int(r.scc_mayor), scc[0])
    registrar(etiqueta, "scc_fuera_mayor", int(r.scc_nodos_fuera_mayor), N - scc[0])

    # --- Dijkstra: coste de cada nucleo hasta el hospital mas cercano
    dist = nx.multi_source_dijkstra_path_length(D.reverse(copy=False), list(hosp.nodo), weight="w")
    acc = pd.read_csv(f"{RES}/{etiqueta}/acceso_nucleos.csv")
    dif = 0.0; discrepa_acceso = 0
    for row in acc.itertuples():
        esperado = dist.get(row.nodo)
        if (esperado is None) != (row.accesible == 0): discrepa_acceso += 1
        elif esperado is not None: dif = max(dif, abs(esperado - row.coste))
    registrar(etiqueta, "acceso_nucleos_discrepancias", discrepa_acceso, 0)
    registrar(etiqueta, "coste_max_dif_s (tol 0.06)", round(dif, 3), 0, tol=0.06)
    print(etiqueta, "ok" if all(f["coincide"] for f in filas if f["config"] == etiqueta) else "DISCREPANCIAS", flush=True)

pd.DataFrame(filas).to_csv("verificacion/verificacion_networkx.csv", index=False)
f = pd.DataFrame(filas)
print(f"\n{len(f)} comprobaciones; {int(f.coincide.sum())} coinciden; {int((~f.coincide).sum())} discrepancias")
print(f[~f.coincide].to_string(index=False) if (~f.coincide).any() else "Todas las comprobaciones coinciden.")
