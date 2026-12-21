#!/usr/bin/env python3
"""Fase E3 - Malla de sensibilidad: escenario x umbral x tratamiento de tramos inundados x puentes."""
import itertools, subprocess
import pandas as pd

ESC = ["T10", "T50", "T100", "T500"]
UMBRALES = [0, 0.25, 0.5, 0.9]          # 0 = cualquier contacto
MODOS = [("corte", None), ("pen", 2), ("pen", 4), ("pen", 8)]
PUENTES = [False, True]
filas = []
for esc, u, (modo, fac), pu in itertools.product(ESC, UMBRALES, MODOS, PUENTES):
    cmd = ["./aed_grafos", "--escenario", esc, "--salida", "resultados"]
    etq = esc
    if u > 0: cmd += ["--umbral", str(u)]; etq += f"_u{round(u * 100)}"
    if pu: cmd.append("--puentes"); etq += "_puentes"
    if fac: cmd += ["--factor", str(fac)]; etq += f"_pen{fac}"
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)
    r = pd.read_csv(f"resultados/{etq}/resumen.csv").set_index("metrica").valor
    g = lambda k: float(r.get(k, float("nan")))
    filas.append(dict(escenario=esc, umbral=u, modo=modo, factor=fac or 0, puentes_transitables=int(pu),
        aristas_cortadas_pct=round(100 * g("aristas_cortadas") / g("aristas"), 2),
        nodos_fuera_red_principal_pct=round(100 * g("conexas_nodos_fuera_mayor") / g("nodos"), 2),
        nucleos_sin_acceso=int(g("nucleos_inaccesibles")), poblacion_sin_acceso=int(g("poblacion_declarada_sin_acceso")),
        mediana_min=round(g("coste_mediana") / 60, 2), max_min=round(g("coste_max") / 60, 2),
        media_min=round(g("coste_medio") / 60, 2)))
pd.DataFrame(filas).to_csv("resultados/sensibilidad.csv", index=False)
print(len(filas), "simulaciones guardadas en resultados/sensibilidad.csv")
