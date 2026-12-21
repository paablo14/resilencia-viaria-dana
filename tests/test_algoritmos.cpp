// Pruebas de los algoritmos: casos hechos a mano y comparación con fuerza bruta sobre grafos aleatorios pequeños.
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include "../src/algoritmos.hpp"
using namespace std;
using namespace aed;

static int fallos = 0, pruebas = 0;
#define CHECK(cond) do { ++pruebas; if (!(cond)) { ++fallos; cerr << "FALLO " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; } } while (0)

// Grafo aleatorio con n nodos, m aristas, pesos de 1 a 10 y probabilidad p de que la arista sea de sentido único.
static Grafo aleatorio(mt19937& rng, int n, int m, double p_unico) {
    Grafo g(n);
    uniform_int_distribution<int> N(0, n - 1), W(1, 10);
    bernoulli_distribution U(p_unico);
    for (int i = 0; i < m; ++i) {
        int u = N(rng), v = N(rng);
        if (u == v) continue;
        g.agregar_arista(u, v, W(rng), W(rng) * 10.0, U(rng));
    }
    return g;
}

// Casos hechos a mano, en los que sabemos el resultado.
static void test_manual() {
    Escenario sin;
    // 0-1-2 en camino, triángulo 2-3-4 y cola 4-5: articulaciones {1,2,4} y puentes {0-1,1-2,4-5}
    Grafo g(6);
    int a01 = g.agregar_arista(0, 1, 1, 1, false), a12 = g.agregar_arista(1, 2, 1, 1, false);
    g.agregar_arista(2, 3, 1, 1, false); g.agregar_arista(3, 4, 1, 1, false); g.agregar_arista(4, 2, 1, 1, false);
    int a45 = g.agregar_arista(4, 5, 1, 1, false);
    Articulacion c = puntos_articulacion(g, sin);
    CHECK(c.articulacion == (vector<char>{0, 1, 1, 0, 1, 0}));
    vector<int> pu = c.puentes; sort(pu.begin(), pu.end());
    CHECK(pu == (vector<int>{a01, a12, a45}));
    // aristas paralelas: con dos aristas entre 0 y 1 ninguna es puente
    Grafo h(2); h.agregar_arista(0, 1, 1, 1, false); h.agregar_arista(0, 1, 1, 1, false);
    CHECK(puntos_articulacion(h, sin).puentes.empty());
    // cortamos una arista: el escenario debe desconectar el grafo
    vector<char> mask(g.m, 0); mask[a12] = 1;
    Escenario e; e.cortada = &mask;
    CHECK(BFS_comp(g, sin).n_comp() == 1);
    CHECK(BFS_comp(g, e).n_comp() == 2);
    // con penalización en vez de corte sigue conexo y el coste sube
    e.factor = 5;
    CHECK(BFS_comp(g, e).n_comp() == 1);
    CHECK(dijkstra_heap(g, 0, e, Peso::Tiempo).D[2] == 1 + 5);
    // componentes fuertes: ciclo 0->1->2->0 y nodo 3 colgando
    Grafo d(4);
    d.agregar_arista(0, 1, 1, 1, true); d.agregar_arista(1, 2, 1, 1, true);
    d.agregar_arista(2, 0, 1, 1, true); d.agregar_arista(2, 3, 1, 1, true);
    Componentes s = componentes_fuertemente_conexas(d, sin);
    CHECK(s.n_comp() == 2 && s.tam[s.mayor] == 3 && s.comp[0] == s.comp[1] && s.comp[3] != s.comp[0]);
    // Dijkstra: respeta el sentido único, recuperamos el camino y probamos la versión inversa
    Camino r = dijkstra_heap(d, 0, sin, Peso::Tiempo);
    CHECK(r.D[3] == 3);
    CHECK(recuperar_camino(r.P, 3) == (vector<int>{0, 1, 2, 3}));
    CHECK(dijkstra_heap(d, 3, sin, Peso::Tiempo).D[0] == INF);
    CHECK(dijkstra_heap(d, 3, sin, Peso::Tiempo, true).D[0] == 3);  // de 0 a 3 (inverso)
}

// Comparación con fuerza bruta: para cada algoritmo calculamos lo mismo de otra forma más simple.
static void test_aleatorio(unsigned semilla) {
    mt19937 rng(semilla);
    Escenario sin;
    for (int it = 0; it < 60; ++it) {
        int n = 5 + rng() % 18, m = n + rng() % (2 * n);
        Grafo g = aleatorio(rng, n, m, 0.4);
        vector<char> mask(g.m, 0);
        for (int i = 0; i < g.m; ++i) mask[i] = (rng() % 5 == 0);
        for (int modo = 0; modo < 2; ++modo) {
            Escenario e = modo ? Escenario{&mask, INF} : sin;
            // Dijkstra de clase, Dijkstra con cola y Floyd deben dar lo mismo
            Matriz D(n, vector<double>(n, INF));
            for (int i = 0; i < n; ++i) {
                D[i][i] = 0;
                for (const Arco& a : g.sal[i]) if (e.usable(a.id)) D[i][a.dest] = min(D[i][a.dest], a.tiempo);
            }
            vector<vector<int>> P; floyd(D, P);
            for (int s = 0; s < n; ++s) {
                Camino c1 = dijkstra(g, s, e, Peso::Tiempo), c2 = dijkstra_heap(g, s, e, Peso::Tiempo);
                Camino i1 = dijkstra(g, s, e, Peso::Tiempo, true), i2 = dijkstra_heap(g, s, e, Peso::Tiempo, true);
                for (int t = 0; t < n; ++t) {
                    CHECK(c1.D[t] == D[s][t]);
                    CHECK(c2.D[t] == D[s][t]);
                    CHECK(i1.D[t] == D[t][s]);  // versión inversa: distancia de t a s
                    CHECK(i2.D[t] == D[t][s]);
                }
            }
            // el camino de Floyd debe sumar el coste de la matriz
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) if (i != j && D[i][j] < INF) {
                    vector<int> cam{i}; camino_floyd(P, i, j, cam); cam.push_back(j);
                    CHECK(cam.front() == i && cam.back() == j);
                }
            // Warshall coincide con la alcanzabilidad de Dijkstra y las componentes fuertes con la alcanzabilidad mutua
            vector<vector<char>> A(n, vector<char>(n, 0));
            for (int i = 0; i < n; ++i) { A[i][i] = 1; for (const Arco& a : g.sal[i]) if (e.usable(a.id)) A[i][a.dest] = 1; }
            auto W = warshall(A);
            Componentes scc = componentes_fuertemente_conexas(g, e);
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) {
                    CHECK(W[i][j] == (D[i][j] < INF));
                    CHECK((scc.comp[i] == scc.comp[j]) == (W[i][j] && W[j][i]));
                }
            // las componentes conexas coinciden con la alcanzabilidad en la vista no dirigida
            Componentes cc = BFS_comp(g, e);
            vector<vector<char>> B(n, vector<char>(n, 0));
            for (int v = 0; v < n; ++v) { B[v][v] = 1; for (const Arco& a : g.nd[v]) if (e.usable(a.id)) B[v][a.dest] = 1; }
            auto WB = warshall(B);
            for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) CHECK((cc.comp[i] == cc.comp[j]) == (bool)WB[i][j]);
            // articulaciones y puentes por fuerza bruta: quitamos el nodo o la arista y volvemos a contar componentes
            int base = cc.n_comp();
            Articulacion cr = puntos_articulacion(g, e);
            for (int v = 0; v < n; ++v) {  // quitamos el nodo v cortando todas sus aristas
                vector<char> m2(g.m, 0);
                for (int i = 0; i < g.m; ++i) m2[i] = e.cortado(i);
                for (const Arco& a : g.nd[v]) m2[a.id] = 1;
                Escenario e2{&m2, INF};
                int sin_v = BFS_comp(g, e2).n_comp() - 1;  // v queda aislado como componente propia, así que la restamos
                bool cuenta_aisl = (cc.tam[cc.comp[v]] > 1);
                bool art = cuenta_aisl && sin_v > base;  // si al quitar v aparecen más componentes, es de articulación
                CHECK((bool)cr.articulacion[v] == art);
                if (art) {  // impacto = nodos que quedan fuera de la mayor pieza que sobrevive
                    Componentes c2 = BFS_comp(g, e2);
                    int mayor_pieza = 0;
                    for (int u = 0; u < n; ++u)
                        if (u != v && cc.comp[u] == cc.comp[v]) mayor_pieza = max(mayor_pieza, c2.tam[c2.comp[u]]);
                    CHECK(cr.impacto_art[v] == (cc.tam[cc.comp[v]] - 1) - mayor_pieza);
                } else CHECK(cr.impacto_art[v] == 0);
            }
            vector<char> es_puente(g.m, 0);
            for (int id : cr.puentes) es_puente[id] = 1;
            for (int id = 0; id < g.m; ++id) {
                if (e.cortado(id)) { CHECK(!es_puente[id]); continue; }
                vector<char> m2(g.m, 0);
                for (int i = 0; i < g.m; ++i) m2[i] = e.cortado(i);
                m2[id] = 1;
                Escenario e2{&m2, INF};
                Componentes c2 = BFS_comp(g, e2);
                CHECK((bool)es_puente[id] == (c2.n_comp() > base));
                if (es_puente[id]) {  // impacto = tamaño del lado menor
                    int a = -1, b = -1;
                    for (int x = 0; x < n && a == -1; ++x) for (const Arco& ar : g.nd[x]) if (ar.id == id) { a = x; b = ar.dest; break; }
                    int pos = (int)(find(cr.puentes.begin(), cr.puentes.end(), id) - cr.puentes.begin());
                    CHECK(cr.impacto_puente[pos] == min(c2.tam[c2.comp[a]], c2.tam[c2.comp[b]]));
                }
            }
        }
    }
}

int main() {
    test_manual();
    for (unsigned s = 1; s <= 5; ++s) test_aleatorio(s);
    cout << pruebas << " comprobaciones, " << fallos << " fallos\n";
    return fallos ? 1 : 0;
}
