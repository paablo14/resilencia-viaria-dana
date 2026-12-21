// Programa principal: resiliencia de la red viaria ante inundaciones (AED I, Tema 4).
//
// Uso:
//   ./aed_grafos --escenario base|T10|T50|T100|T500 [opciones]
// Opciones:
//   --datos DIR            carpeta con los CSV del preprocesado (datasets/procesado)
//   --salida DIR           carpeta de resultados (resultados)
//   --peso tiempo|distancia  coste de las aristas (tiempo)
//   --puentes              los puentes y túneles no se cortan (variante)
//   --factor X             las aristas cortadas siguen usables con coste x X
//   --umbral U             corta solo si la fracción inundada de la arista es >= U (0..1)
//   --rendimiento          mide Dijkstra (clase/heap) y Floyd/Warshall según el tamaño
//   --dijkstra heap|clase  versión de Dijkstra que usamos para los tiempos (heap)
//   --hospitales referencia|todos   hospitales de destino (referencia)
//   --comparar             ejecuta las dos versiones de Dijkstra y las compara
//   --apsp N               contrasta Floyd/Warshall con Dijkstra en un subgrafo de N nodos
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <map>

#include "algoritmos.hpp"

using namespace std;
using namespace aed;
namespace fs = filesystem;
using Reloj = chrono::steady_clock;

static double ms_desde(Reloj::time_point t0) {
    return chrono::duration<double, milli>(Reloj::now() - t0).count();
}

struct Opciones {
    string datos = "datasets/procesado", salida = "resultados", escenario = "base";
    string dijkstra = "heap", hospitales = "referencia";
    Peso peso = Peso::Tiempo;
    bool puentes = false, comparar = false;
    double factor = INF, umbral = 0;
    bool rendimiento = false;
    int apsp = 0;
};

static Opciones leer_args(int argc, char** argv) {
    Opciones o;
    for (int i = 1; i < argc; ++i) {
        string a = argv[i];
        auto sig = [&]() -> string {
            if (i + 1 >= argc) throw runtime_error("Falta valor para " + a);
            return argv[++i];
        };
        if (a == "--datos") o.datos = sig();
        else if (a == "--salida") o.salida = sig();
        else if (a == "--escenario") o.escenario = sig();
        else if (a == "--peso") o.peso = sig() == "distancia" ? Peso::Distancia : Peso::Tiempo;
        else if (a == "--puentes") o.puentes = true;
        else if (a == "--factor") o.factor = stod(sig());
        else if (a == "--dijkstra") o.dijkstra = sig();
        else if (a == "--hospitales") o.hospitales = sig();
        else if (a == "--comparar") o.comparar = true;
        else if (a == "--umbral") o.umbral = stod(sig());
        else if (a == "--rendimiento") o.rendimiento = true;
        else if (a == "--apsp") o.apsp = stoi(sig());
        else throw runtime_error("Opcion desconocida: " + a);
    }
    return o;
}

// Distancia de cada nodo al hospital más cercano. Recorremos el grafo inverso desde los hospitales,
// así hacemos una sola ejecución de Dijkstra en vez de una por núcleo.
static Camino acceso_hospitales(const Grafo& g, const vector<int>& hosp, const Escenario& e,
                                Peso p, const string& version) {
    if (version == "heap") return dijkstra_heap(g, hosp, e, p, true);
    Camino mejor;
    mejor.D.assign(g.n, INF);
    mejor.fuente.assign(g.n, -1);
    for (size_t i = 0; i < hosp.size(); ++i) {
        Camino c = dijkstra(g, hosp[i], e, p, true);
        for (int v = 0; v < g.n; ++v)
            if (c.D[v] < mejor.D[v]) { mejor.D[v] = c.D[v]; mejor.fuente[v] = (int)i; }
    }
    return mejor;
}

int main(int argc, char** argv) try {
    Opciones o = leer_args(argc, argv);
    Datos d = cargar_datos(o.datos);
    const Grafo& g = d.g;

    // rendimiento: no depende del escenario, así que salimos al terminar
    if (o.rendimiento) {
        fs::create_directories(o.salida);
        auto mejor = [](int reps, auto&& fn) { double b = INF; for (int i = 0; i < reps; ++i) { auto t = Reloj::now(); fn(); b = min(b, ms_desde(t)); } return b; };
        Escenario sin;
        ofstream f1(o.salida + "/rendimiento_sssp.csv");
        f1 << "nodos,arcos,ms_dijkstra_clase,ms_dijkstra_heap\n";
        for (int N : {500, 1000, 2000, 4000, 8000, 16000, g.n}) {
            if (N > g.n) continue;
            vector<int> orig; Grafo sub = subgrafo_bfs(g, 0, N, orig);
            long arcos = 0; for (auto& l : sub.sal) arcos += (long)l.size();
            double c = mejor(N <= 4000 ? 3 : 1, [&] { dijkstra(sub, 0, sin, Peso::Tiempo); });
            double h = mejor(10, [&] { dijkstra_heap(sub, 0, sin, Peso::Tiempo); });
            f1 << sub.n << ',' << arcos << ',' << c << ',' << h << "\n";
            cout << "SSSP n=" << sub.n << "  clase=" << c << " ms  heap=" << h << " ms\n";
        }
        ofstream f2(o.salida + "/rendimiento_apsp.csv");
        f2 << "nodos,ms_floyd,ms_dijkstra_todos_pares,ms_warshall\n";
        for (int N : {100, 200, 400, 600, 800, 1000}) {
            vector<int> orig; Grafo sub = subgrafo_bfs(g, 0, N, orig);
            double fl = mejor(1, [&] { Matriz D = matriz_costes(sub, Peso::Tiempo); vector<vector<int>> P; floyd(D, P); });
            double dj = mejor(1, [&] { for (int s0 = 0; s0 < sub.n; ++s0) dijkstra_heap(sub, s0, sin, Peso::Tiempo); });
            double wa = mejor(1, [&] {
                vector<vector<char>> A(sub.n, vector<char>(sub.n, 0));
                for (int i = 0; i < sub.n; ++i) { A[i][i] = 1; for (const Arco& a : sub.sal[i]) A[i][a.dest] = 1; }
                warshall(A); });
            f2 << sub.n << ',' << fl << ',' << dj << ',' << wa << "\n";
            cout << "APSP n=" << sub.n << "  floyd=" << fl << " ms  dijkstra_todos=" << dj << " ms  warshall=" << wa << " ms\n";
        }
        return 0;
    }

    // escenario: construimos la máscara de aristas cortadas (en "base" no cortamos ninguna)
    vector<char> mascara;
    Escenario esc;
    if (o.escenario != "base") {
        mascara = cargar_cortadas(o.datos, o.escenario, d, o.puentes, o.umbral);
        esc.cortada = &mascara;
        esc.factor = o.factor;
    }
    long cortadas = count(mascara.begin(), mascara.end(), 1);
    string etiqueta = o.escenario + (o.umbral > 0 ? "_u" + to_string((int)lround(o.umbral * 100)) : "") +
                           (o.puentes ? "_puentes" : "") +
                           (o.factor < INF ? "_pen" + to_string((int)o.factor) : "") +
                           (o.peso == Peso::Distancia ? "_dist" : "");
    fs::create_directories(o.salida + "/" + etiqueta);
    map<string, double> R;  // resumen: métrica -> valor
    auto t0 = Reloj::now();

    R["nodos"] = g.n;
    R["aristas"] = g.m;
    R["aristas_cortadas"] = (double)cortadas;

    // componentes conexas (BFS)
    t0 = Reloj::now();
    Componentes cc = BFS_comp(g, esc);
    R["ms_bfs_componentes"] = ms_desde(t0);
    R["conexas_n"] = cc.n_comp();
    R["conexas_mayor"] = cc.tam[cc.mayor];
    R["conexas_nodos_fuera_mayor"] = g.n - cc.tam[cc.mayor];
    R["conexas_aislados_tam1"] = (double)count(cc.tam.begin(), cc.tam.end(), 1);

    // puntos de articulación y puentes (Tarjan)
    t0 = Reloj::now();
    Articulacion cr = puntos_articulacion(g, esc);
    R["ms_tarjan_articulacion"] = ms_desde(t0);
    R["puntos_articulacion"] = cr.n_articulacion;
    R["puentes"] = (double)cr.puentes.size();
    {
        ofstream f(o.salida + "/" + etiqueta + "/puntos_articulacion.csv");
        f << "nodo,impacto\n";
        for (int v = 0; v < g.n; ++v) if (cr.articulacion[v]) f << v << ',' << cr.impacto_art[v] << "\n";
        ofstream h(o.salida + "/" + etiqueta + "/puentes.csv");
        h << "id_arista,impacto\n";
        for (size_t i = 0; i < cr.puentes.size(); ++i) h << cr.puentes[i] << ',' << cr.impacto_puente[i] << "\n";
        constexpr int UMBRAL_IMPACTO = 50;  // llamamos crítico a lo que aísla al menos 50 nodos
        double imax_p = 0, imax_a = 0; int crit_p = 0, crit_a = 0;
        for (int x : cr.impacto_puente) { imax_p = max<double>(imax_p, x); crit_p += x >= UMBRAL_IMPACTO; }
        for (int v = 0; v < g.n; ++v) if (cr.articulacion[v]) { imax_a = max<double>(imax_a, cr.impacto_art[v]); crit_a += cr.impacto_art[v] >= UMBRAL_IMPACTO; }
        R["puentes_criticos_ge50"] = crit_p; R["articulaciones_criticas_ge50"] = crit_a;
        R["impacto_max_puente"] = imax_p; R["impacto_max_articulacion"] = imax_a;
    }

    // componentes fuertemente conexas
    t0 = Reloj::now();
    Componentes scc = componentes_fuertemente_conexas(g, esc);
    R["ms_scc"] = ms_desde(t0);
    R["scc_n"] = scc.n_comp();
    R["scc_mayor"] = scc.tam[scc.mayor];
    R["scc_nodos_fuera_mayor"] = g.n - scc.tam[scc.mayor];

    // acceso a hospitales (Dijkstra inverso con todos los hospitales como origen)
    vector<int> hosp_nodos;
    vector<string> hosp_nombres;
    for (const Hospital& h : d.hospitales)
        if (o.hospitales == "todos" || h.categoria == "referencia") {
            hosp_nodos.push_back(h.nodo);
            hosp_nombres.push_back(h.nombre);
        }
    t0 = Reloj::now();
    Camino acc = acceso_hospitales(g, hosp_nodos, esc, o.peso, o.dijkstra);
    R["ms_dijkstra_" + o.dijkstra] = ms_desde(t0);

    if (o.comparar) {  // comprobamos que las dos versiones de Dijkstra dan lo mismo
        string otra = o.dijkstra == "heap" ? "clase" : "heap";
        t0 = Reloj::now();
        Camino acc2 = acceso_hospitales(g, hosp_nodos, esc, o.peso, otra);
        R["ms_dijkstra_" + otra] = ms_desde(t0);
        double dif = 0;
        for (int v = 0; v < g.n; ++v) {
            if (acc.D[v] == INF && acc2.D[v] == INF) continue;
            dif = max(dif, abs(acc.D[v] - acc2.D[v]));
        }
        R["dijkstra_dif_max"] = dif;
    }

    vector<double> tiempos;
    double pob_sin = 0;
    int accesibles = 0;
    {
        ofstream f(o.salida + "/" + etiqueta + "/acceso_nucleos.csv");
        f << fixed << setprecision(1);
        f << "nucleo,tipo,poblacion,nodo,hospital_mas_cercano,coste,accesible\n";
        for (const Nucleo& n : d.nucleos) {
            double c = acc.D[n.nodo];
            bool ok = c < INF;
            accesibles += ok;
            if (ok) tiempos.push_back(c); else if (n.poblacion > 0) pob_sin += n.poblacion;
            f << '"' << n.nombre << "\"," << n.tipo << ',' << n.poblacion << ',' << n.nodo << ','
              << (ok ? hosp_nombres[acc.fuente[n.nodo]] : "") << ',' << (ok ? c : -1) << ',' << ok << "\n";
        }
    }
    R["nucleos"] = (double)d.nucleos.size();
    R["nucleos_accesibles"] = accesibles;
    R["nucleos_inaccesibles"] = (double)d.nucleos.size() - accesibles;
    R["poblacion_declarada_sin_acceso"] = pob_sin;
    if (!tiempos.empty()) {
        sort(tiempos.begin(), tiempos.end());
        double s = 0; for (double t : tiempos) s += t;
        R["coste_medio"] = s / tiempos.size();
        R["coste_mediana"] = tiempos[tiempos.size() / 2];
        R["coste_max"] = tiempos.back();
    }
    long inaccesibles_nodos = count_if(acc.D.begin(), acc.D.end(), [](double x) { return x == INF; });
    R["nodos_sin_acceso_hospital"] = (double)inaccesibles_nodos;

    // Floyd y Warshall frente a Dijkstra en un subgrafo pequeño (OE4)
    if (o.apsp > 0 && !hosp_nodos.empty()) {
        vector<int> orig;
        Grafo sub = subgrafo_bfs(g, hosp_nodos[0], o.apsp, orig);
        t0 = Reloj::now();
        Matriz D = matriz_costes(sub, o.peso);
        vector<vector<int>> P;
        floyd(D, P);
        R["apsp_n"] = sub.n;
        R["ms_floyd"] = ms_desde(t0);
        t0 = Reloj::now();
        Matriz E(sub.n);
        Escenario sin;
        for (int s = 0; s < sub.n; ++s) E[s] = dijkstra_heap(sub, s, sin, o.peso).D;
        R["ms_dijkstra_todos_pares"] = ms_desde(t0);
        double dif = 0;
        for (int i = 0; i < sub.n; ++i)
            for (int j = 0; j < sub.n; ++j) {
                if (D[i][j] == INF && E[i][j] == INF) continue;
                dif = max(dif, abs(D[i][j] - E[i][j]));
            }
        R["apsp_dif_max_floyd_dijkstra"] = dif;
        t0 = Reloj::now();
        vector<vector<char>> A(sub.n, vector<char>(sub.n, 0));
        for (int i = 0; i < sub.n; ++i) { A[i][i] = 1; for (const Arco& a : sub.sal[i]) A[i][a.dest] = 1; }
        auto W = warshall(A);
        R["ms_warshall"] = ms_desde(t0);
        long discrepancias = 0;
        for (int i = 0; i < sub.n; ++i)
            for (int j = 0; j < sub.n; ++j) discrepancias += (W[i][j] != (E[i][j] < INF));
        R["warshall_discrepancias"] = (double)discrepancias;
    }

    // guardamos el resumen del escenario
    ofstream f(o.salida + "/" + etiqueta + "/resumen.csv");
    f << "metrica,valor\n" << fixed << setprecision(3);
    for (auto& [k, v] : R) f << k << ',' << v << "\n";
    cout << "== " << etiqueta << " ==\n";
    for (auto& [k, v] : R) cout << setw(32) << left << k << v << "\n";
    return 0;
} catch (const exception& ex) {
    cerr << "Error: " << ex.what() << "\n";
    return 1;
}
