// Pruebas de los algoritmos: casos a mano y contraste con fuerza bruta sobre
// grafos aleatorios pequenos.
#include <cassert>
#include <cmath>
#include <iostream>
#include <random>
#include "../src/algoritmos.hpp"
using namespace aed;

static int fallos = 0, pruebas = 0;
#define CHECK(cond) do { ++pruebas; if (!(cond)) { ++fallos; std::cerr << "FALLO " << __FILE__ << ":" << __LINE__ << "  " #cond "\n"; } } while (0)

// grafo aleatorio: n nodos, m aristas, pesos 1..10, probabilidad p de sentido unico
static Grafo aleatorio(std::mt19937& rng, int n, int m, double p_unico) {
    Grafo g(n);
    std::uniform_int_distribution<int> N(0, n - 1), W(1, 10);
    std::bernoulli_distribution U(p_unico);
    for (int i = 0; i < m; ++i) {
        int u = N(rng), v = N(rng);
        if (u == v) continue;
        g.agregar_arista(u, v, W(rng), W(rng) * 10.0, U(rng));
    }
    return g;
}

// ---- casos a mano
static void test_manual() {
    Escenario sin;
    // 0-1-2 en camino, triangulo 2-3-4, cola 4-5: articulaciones {1,2,4}; puentes {0-1,1-2,4-5}
    Grafo g(6);
    int a01 = g.agregar_arista(0, 1, 1, 1, false), a12 = g.agregar_arista(1, 2, 1, 1, false);
    g.agregar_arista(2, 3, 1, 1, false); g.agregar_arista(3, 4, 1, 1, false); g.agregar_arista(4, 2, 1, 1, false);
    int a45 = g.agregar_arista(4, 5, 1, 1, false);
    Criticos c = puntos_criticos(g, sin);
    CHECK(c.articulacion == (std::vector<char>{0, 1, 1, 0, 1, 0}));
    std::vector<int> pu = c.puentes; std::sort(pu.begin(), pu.end());
    CHECK(pu == (std::vector<int>{a01, a12, a45}));
    // aristas paralelas: dos aristas entre 0 y 1 => ninguna es puente
    Grafo h(2); h.agregar_arista(0, 1, 1, 1, false); h.agregar_arista(0, 1, 1, 1, false);
    CHECK(puntos_criticos(h, sin).puentes.empty());
    // cortar una arista: el escenario debe desconectar
    std::vector<char> mask(g.m, 0); mask[a12] = 1;
    Escenario e; e.cortada = &mask;
    CHECK(componentes_conexas(g, sin).n_comp() == 1);
    CHECK(componentes_conexas(g, e).n_comp() == 2);
    // con penalizacion en vez de corte, sigue conexo y el coste sube
    e.factor = 5;
    CHECK(componentes_conexas(g, e).n_comp() == 1);
    CHECK(dijkstra_heap(g, 0, e, Peso::Tiempo).dist[2] == 1 + 5);
    // SCC: ciclo 0->1->2->0 y nodo 3 colgando
    Grafo d(4);
    d.agregar_arista(0, 1, 1, 1, true); d.agregar_arista(1, 2, 1, 1, true);
    d.agregar_arista(2, 0, 1, 1, true); d.agregar_arista(2, 3, 1, 1, true);
    Componentes s = componentes_fuertemente_conexas(d, sin);
    CHECK(s.n_comp() == 2 && s.tam[s.mayor] == 3 && s.comp[0] == s.comp[1] && s.comp[3] != s.comp[0]);
    // Dijkstra: sentido unico respetado y camino recuperable; version inversa
    Camino r = dijkstra_heap(d, 0, sin, Peso::Tiempo);
    CHECK(r.dist[3] == 3);
    CHECK(recuperar_camino(r.padre, 3) == (std::vector<int>{0, 1, 2, 3}));
    CHECK(dijkstra_heap(d, 3, sin, Peso::Tiempo).dist[0] == INF);
    CHECK(dijkstra_heap(d, 3, sin, Peso::Tiempo, true).dist[0] == 3);  // de 0 a 3 (inverso)
}

// ---- contraste con fuerza bruta
static void test_aleatorio(unsigned semilla) {
    std::mt19937 rng(semilla);
    Escenario sin;
    for (int it = 0; it < 60; ++it) {
        int n = 5 + rng() % 18, m = n + rng() % (2 * n);
        Grafo g = aleatorio(rng, n, m, 0.4);
        std::vector<char> mask(g.m, 0);
        for (int i = 0; i < g.m; ++i) mask[i] = (rng() % 5 == 0);
        for (int modo = 0; modo < 2; ++modo) {
            Escenario e = modo ? Escenario{&mask, INF} : sin;
            // Dijkstra clase == Dijkstra heap == Floyd
            Matriz D(n, std::vector<double>(n, INF));
            for (int i = 0; i < n; ++i) {
                D[i][i] = 0;
                for (const Arco& a : g.sal[i]) if (e.usable(a.id)) D[i][a.dest] = std::min(D[i][a.dest], a.tiempo);
            }
            std::vector<std::vector<int>> P; floyd(D, P);
            for (int s = 0; s < n; ++s) {
                Camino c1 = dijkstra_clase(g, s, e, Peso::Tiempo), c2 = dijkstra_heap(g, s, e, Peso::Tiempo);
                Camino i1 = dijkstra_clase(g, s, e, Peso::Tiempo, true), i2 = dijkstra_heap(g, s, e, Peso::Tiempo, true);
                for (int t = 0; t < n; ++t) {
                    CHECK(c1.dist[t] == D[s][t]);
                    CHECK(c2.dist[t] == D[s][t]);
                    CHECK(i1.dist[t] == D[t][s]);  // inverso: distancia de t a s
                    CHECK(i2.dist[t] == D[t][s]);
                }
            }
            // camino de Floyd suma el coste de la matriz
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) if (i != j && D[i][j] < INF) {
                    std::vector<int> cam{i}; camino_floyd(P, i, j, cam); cam.push_back(j);
                    CHECK(cam.front() == i && cam.back() == j);
                }
            // Warshall == alcanzabilidad por Dijkstra; SCC == alcanzabilidad mutua
            std::vector<std::vector<char>> A(n, std::vector<char>(n, 0));
            for (int i = 0; i < n; ++i) { A[i][i] = 1; for (const Arco& a : g.sal[i]) if (e.usable(a.id)) A[i][a.dest] = 1; }
            auto W = warshall(A);
            Componentes scc = componentes_fuertemente_conexas(g, e);
            for (int i = 0; i < n; ++i)
                for (int j = 0; j < n; ++j) {
                    CHECK(W[i][j] == (D[i][j] < INF));
                    CHECK((scc.comp[i] == scc.comp[j]) == (W[i][j] && W[j][i]));
                }
            // Componentes conexas == alcanzabilidad en la vista no dirigida
            Componentes cc = componentes_conexas(g, e);
            std::vector<std::vector<char>> B(n, std::vector<char>(n, 0));
            for (int v = 0; v < n; ++v) { B[v][v] = 1; for (const Arco& a : g.nd[v]) if (e.usable(a.id)) B[v][a.dest] = 1; }
            auto WB = warshall(B);
            for (int i = 0; i < n; ++i) for (int j = 0; j < n; ++j) CHECK((cc.comp[i] == cc.comp[j]) == (bool)WB[i][j]);
            // Articulaciones y puentes por fuerza bruta (quitar y recontar componentes)
            int base = cc.n_comp();
            Criticos cr = puntos_criticos(g, e);
            for (int v = 0; v < n; ++v) {  // quitar nodo v: cortar todas sus aristas
                std::vector<char> m2(g.m, 0);
                for (int i = 0; i < g.m; ++i) m2[i] = e.cortado(i);
                for (const Arco& a : g.nd[v]) m2[a.id] = 1;
                Escenario e2{&m2, INF};
                int sin_v = componentes_conexas(g, e2).n_comp() - 1;  // v queda aislado como componente propia
                bool cuenta_aisl = (cc.tam[cc.comp[v]] > 1);
                bool art = cuenta_aisl && sin_v > base;  // al quitar v aparecen mas componentes
                CHECK((bool)cr.articulacion[v] == art);
                if (art) {  // impacto = nodos que quedan fuera de la mayor pieza restante
                    Componentes c2 = componentes_conexas(g, e2);
                    int mayor_pieza = 0;
                    for (int u = 0; u < n; ++u)
                        if (u != v && cc.comp[u] == cc.comp[v]) mayor_pieza = std::max(mayor_pieza, c2.tam[c2.comp[u]]);
                    CHECK(cr.impacto_art[v] == (cc.tam[cc.comp[v]] - 1) - mayor_pieza);
                } else CHECK(cr.impacto_art[v] == 0);
            }
            std::vector<char> es_puente(g.m, 0);
            for (int id : cr.puentes) es_puente[id] = 1;
            for (int id = 0; id < g.m; ++id) {
                if (e.cortado(id)) { CHECK(!es_puente[id]); continue; }
                std::vector<char> m2(g.m, 0);
                for (int i = 0; i < g.m; ++i) m2[i] = e.cortado(i);
                m2[id] = 1;
                Escenario e2{&m2, INF};
                Componentes c2 = componentes_conexas(g, e2);
                CHECK((bool)es_puente[id] == (c2.n_comp() > base));
                if (es_puente[id]) {  // impacto = tamano del lado menor
                    int a = -1, b = -1;
                    for (int x = 0; x < n && a == -1; ++x) for (const Arco& ar : g.nd[x]) if (ar.id == id) { a = x; b = ar.dest; break; }
                    int pos = (int)(std::find(cr.puentes.begin(), cr.puentes.end(), id) - cr.puentes.begin());
                    CHECK(cr.impacto_puente[pos] == std::min(c2.tam[c2.comp[a]], c2.tam[c2.comp[b]]));
                }
            }
        }
    }
}

int main() {
    test_manual();
    for (unsigned s = 1; s <= 5; ++s) test_aleatorio(s);
    std::cout << pruebas << " comprobaciones, " << fallos << " fallos\n";
    return fallos ? 1 : 0;
}
