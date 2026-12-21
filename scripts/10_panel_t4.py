import base64, re, pandas as pd
img = lambda n: "data:image/png;base64," + base64.b64encode(open(f"figuras/{n}.png", "rb").read()).decode()
css = re.search(r"<style>(.*?)</style>", open("scripts/panel_plantilla.html", encoding="utf-8").read(), re.S).group(1)
css += """
.fig{background:#f4f7f8;border-radius:8px;overflow:hidden}.fig img{display:block;width:100%;height:auto}
.dos{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:14px;align-items:start}
.kpi{display:grid;grid-template-columns:repeat(auto-fit,minmax(200px,1fr));gap:12px;margin-top:18px}
.kpi div{background:var(--card);border:1px solid var(--line);border-radius:10px;padding:12px 14px}.kpi b{display:block;font-size:1.7rem;line-height:1.1;font-weight:600}.kpi span{color:var(--mut);font-size:.86rem}
table{border-collapse:collapse;width:100%;font-size:.9rem}th,td{padding:8px 10px;border-bottom:1px solid var(--line);text-align:right}th:first-child,td:first-child{text-align:left}th{color:var(--mut);font-weight:500}
.alto{color:var(--green);font-weight:600}.bajo{color:var(--red);font-weight:600}.tabla{overflow-x:auto}p.n{color:var(--mut);font-size:.88rem;margin:10px 0 0}
"""
S = pd.read_csv("resultados/sensibilidad.csv"); V = pd.read_csv("resultados/validacion_eventos.csv")
base_med = pd.read_csv("resultados/base/resumen.csv").set_index("metrica").valor.coste_mediana / 60
p4 = S[(S.modo == "pen") & (S.factor == 4) & (S.umbral == .5) & (S.puentes_transitables == 0)].set_index("escenario").mediana_min
ss = pd.read_csv("resultados/rendimiento_sssp.csv").iloc[-1]; ex = pd.read_csv("resultados/rendimiento_pendientes.csv", index_col=0).pendiente_loglog
pu = pd.read_csv("resultados/base/puentes.csv"); n50 = int((pu.impacto >= 50).sum()); imax = int(pu.impacto.max())
fm = lambda x: f"{x:,.0f}".replace(",", ".")
nombres = {"N-332": "Franja Los Urrutias – Los Alcázares (2-oct-2026)", "RM-F54": "RM-F54 Los Belones – Los Nietos (oct-2025)", "A-30": "A-30 hacia Cartagena (2-oct-2026)"}
filas = ""
for clave, nom in nombres.items():
    v = V[V.evento.str.startswith(clave) & (V.criterio == "fraccion >= 50 %")].set_index("escenario")
    celdas = ""
    for e in ["T10", "T50", "T100", "T500"]:
        r = v.loc[e]; k = r.pct_tramos_cortados / r.pct_toda_la_red
        celdas += f'<td class="{"alto" if k >= 1.5 else "bajo" if k < .9 else ""}">{k:.1f}×</td>'
    filas += f"<tr><td>{nom}</td><td>{int(v.tramos.iloc[0])}</td>{celdas}</tr>"
html = f"""<!DOCTYPE html><html lang="es"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<title>T4: análisis de la resiliencia viaria ante DANA</title>
<meta name="claude:search" content="Informe visual del análisis de un proyecto de grafos sobre la red de carreteras del Mar Menor y el Campo de Cartagena: tramos críticos, sensibilidad al criterio de corte por inundación, rendimiento de Dijkstra y Floyd, y validación con cortes reales. Parecido a un informe técnico con gráficas.">
<link rel="preconnect" href="https://fonts.googleapis.com"><link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=IBM+Plex+Sans:wght@400;500;600&display=swap" rel="stylesheet">
<style>{css}</style></head><body><main>
<h1>Análisis de la resiliencia de la red viaria</h1>
<p class="sub">Resultados del T4 sobre 38.595 cruces y 54.057 tramos del Mar Menor y el Campo de Cartagena, con cuatro escenarios de inundación (T=10, 50, 100 y 500 años).</p>
<div class="kpi">
 <div><b>{n50}</b><span>puentes que aíslan 50 nodos o más, de 5.488 puentes</span></div>
 <div><b>×{ss.ms_dijkstra_clase/ss.ms_dijkstra_heap:.0f}</b><span>más rápido el Dijkstra con cola de prioridad en la red completa</span></div>
 <div><b>+{100*(p4['T10']/base_med-1):.0f} % a +{100*(p4['T500']/base_med-1):.0f} %</b><span>tiempo mediano hasta el hospital con vías inundadas ×4 de lento</span></div>
 <div><b>84 → 40</b><span>núcleos sin acceso en T=500 al pasar de corte por contacto a ≥ 90 % con puentes transitables</span></div>
</div>

<h2>1. Tramos críticos de la red</h2>
<div class="dos">
 <div class="card"><h3>Dónde están</h3><p>En rojo, los {n50} puentes que dejan 50 o más nodos aislados. Los puntos oscuros son puntos de articulación con el mismo impacto.</p><div class="fig"><img src="{img('t4_criticidad_mapa')}" alt="Mapa de los puentes críticos de la red"></div></div>
 <div class="card"><h3>Cuánto aíslan</h3><p>Tarjan con el tamaño del subárbol DFS: nodos que quedan fuera al cortar cada puente.</p><div class="fig"><img src="{img('t4_criticidad_hist')}" alt="Distribución del impacto de los puentes"></div></div>
</div>
<p class="n">La red base es muy redundante. Tres de cada cuatro puentes son calles sin salida que aíslan un único nodo, y el más crítico aísla {imax} nodos, el 0,7 % de la red.</p>

<h2>2. Sensibilidad al criterio de corte</h2>
<div class="card"><div class="fig"><img src="{img('t4_sensibilidad')}" alt="Sensibilidad de los resultados al umbral de corte y a la penalización"></div>
<p class="n"><b>La tendencia no depende del criterio:</b> con los cuatro umbrales, los núcleos sin acceso crecen siempre de T=10 a T=500. Lo que sí cambia es el valor: en T=10 va de 35 núcleos (cualquier contacto) a 6 (≥ 90 % inundado). En T=500 con corte total quedan aislados hasta los hospitales; si los puentes siguen transitables, el resultado baja a entre 40 y 51 núcleos.</p></div>

<h2>3. Rendimiento de los algoritmos</h2>
<div class="card"><div class="fig"><img src="{img('t4_rendimiento')}" alt="Tiempos de Dijkstra, Floyd y Warshall según el tamaño del grafo"></div>
<p class="n">Con los 38.595 nodos, Dijkstra de clase tarda {ss.ms_dijkstra_clase:,.0f} ms y la versión con cola de prioridad {ss.ms_dijkstra_heap:.1f} ms, con resultados idénticos. Las pendientes en escala logarítmica confirman la teoría de clase: <b>{ex['clase']:.2f}</b> para el Dijkstra O(|V|²), <b>{ex['floyd']:.2f}</b> para Floyd O(|V|³) y <b>{ex['heap']:.2f}</b> para la cola de prioridad. Con 1.000 nodos, Dijkstra desde cada nodo es unas cuatro veces más rápido que Floyd.</p></div>

<h2>4. Validación con cortes reales</h2>
<div class="card tabla"><p>Cuántas veces más tramos cortados que la media de la red marca el modelo (umbral ≥ 50 %) allí donde la prensa documenta un corte.</p>
<table><thead><tr><th>Corte documentado</th><th>Tramos</th><th>T=10</th><th>T=50</th><th>T=100</th><th>T=500</th></tr></thead><tbody>{filas}</tbody></table>
<p class="n">Fuentes: Infobae (2-oct-2026) y Euronews (10-oct-2025). <b>Aciertos claros</b> en la franja Los Urrutias – Los Alcázares (hasta 3,2 veces la media) y en la RM-F54 para T=500. <b>La A-30 sale por debajo de la media:</b> el mapa oficial recoge desbordamiento de ríos y ramblas, no los encharcamientos por drenaje, que son los que suelen anegar una autovía en llano.</p></div>

<div class="aviso"><b>Limitaciones.</b> La cartografía oficial cubre entre el 22 % y el 36 % de los cauces principales según el escenario, así que el modelo puede infravalorar cortes. Los tiempos usan la velocidad máxima de cada vía, sin tráfico. La validación se apoya en tres cortes de prensa, suficientes para contrastar pero no para estimar tasas de acierto.</div>
</main></body></html>"""
open("docs/index.html", "w", encoding="utf-8").write(html)
print(len(html) // 1024, "KB")
