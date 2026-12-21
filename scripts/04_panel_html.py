import base64, json, pandas as pd
R = lambda t: pd.read_csv(f"resultados/{t}/resumen.csv").set_index("metrica").valor
esc = ["base", "T10", "T50", "T100", "T500"]
d = {}
for e in esc:
    r = R(e)
    d[e] = dict(
        cort=round(100 * r.aristas_cortadas / r.aristas, 1), fuera=round(100 * r.conexas_nodos_fuera_mayor / r.nodos, 1),
        sin=int(r.nucleos_inaccesibles), med=None if "coste_mediana" not in r else round(r.coste_mediana / 60, 1),
        img="data:image/png;base64," + base64.b64encode(open(f"figuras/mapa_{e}.png", "rb").read()).decode())
pen = {e: dict(med=round(R(f"{e}_pen4").coste_mediana / 60, 1), mx=round(R(f"{e}_pen4").coste_max / 60, 1)) for e in ["T10", "T100", "T500"]}
pen["base"] = dict(med=round(R("base").coste_mediana / 60, 1), mx=round(R("base").coste_max / 60, 1))
html = open("scripts/panel_plantilla.html", encoding="utf-8").read()
html = html.replace("/*DATA*/", "const D=" + json.dumps(d) + ";const PEN=" + json.dumps(pen) + ";")
open("docs/panel_escenarios.html", "w", encoding="utf-8").write(html)
print(len(html) // 1024, "KB")
