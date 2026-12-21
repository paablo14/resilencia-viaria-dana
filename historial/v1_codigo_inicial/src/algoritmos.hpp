// algoritmos.hpp - Algoritmos de grafos vistos en la asignatura (Tema 4).
//
// Todos los recorridos son ITERATIVOS (pila/cola explicitas): la red tiene
// decenas de miles de nodos y una DFS recursiva podria desbordar la pila.
// Todos respetan un Escenario (aristas cortadas) sin modificar el grafo.
#pragma once

#include <algorithm>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include "grafo.hpp"

namespace aed {

// =====================================================================
// 1. Componentes conexas (BFS sobre la vista no dirigida)      O(|V|+|E|)
// =====================================================================
struct Componentes {
    std::vector<int> comp;  // comp[v] = indice de la componente de v
    std::vector<int> tam;   // tam[c]  = numero de nodos de la componente c
    int mayor = -1;         // indice de la componente mas grande
    int n_comp() const { return (int)tam.size(); }
};

inline Componentes componentes_conexas(const Grafo& g, const Escenario& e) {
    Componentes r;
    r.comp.assign(g.n, -1);
    std::vector<int> cola;
    cola.reserve(g.n);
    for (int s = 0; s < g.n; ++s) {
        if (r.comp[s] != -1) continue;
        int c = (int)r.tam.size();
        r.tam.push_back(0);
        cola.clear();
        cola.push_back(s);
        r.comp[s] = c;
        for (size_t h = 0; h < cola.size(); ++h) {  // cola FIFO con indice de cabeza
            int v = cola[h];
            ++r.tam[c];
            for (const Arco& a : g.nd[v])
                if (e.usable(a.id) && r.comp[a.dest] == -1) {
                    r.comp[a.dest] = c;
                    cola.push_back(a.dest);
                }
        }
    }
    for (int c = 0; c < r.n_comp(); ++c)
        if (r.mayor == -1 || r.tam[c] > r.tam[r.mayor]) r.mayor = c;
    return r;
}

// =====================================================================
// 2. Puntos de articulacion y puentes (Tarjan con ndfs[] y bajo[])  O(|V|+|E|)
//    - nodo v (no raiz) es de articulacion si algun hijo w cumple bajo[w] >= ndfs[v]
//    - la raiz lo es si tiene dos o mas hijos en el arbol DFS
//    - la arista (v,w) del arbol es un puente si bajo[w] > ndfs[v]
//    Las aristas paralelas se tratan bien porque al subir se ignora solo la
//    arista (por id) por la que se bajo, no todas las que van al padre.
//    IMPACTO (ampliacion): con el tamano de cada subarbol DFS se sabe cuantos
//    nodos quedan aislados al cortar un puente o quitar un punto de articulacion.
//    Asi se distinguen los tramos realmente criticos de una simple calle sin salida.
// =====================================================================
struct Criticos {
    std::vector<char> articulacion;  // por nodo
    std::vector<int> impacto_art;    // por nodo: nodos que quedan separados de la parte principal
    std::vector<int> puentes;        // ids de arista
    std::vector<int> impacto_puente; // paralelo a puentes: nodos del lado menor
    int n_articulacion = 0;
};

inline Criticos puntos_criticos(const Grafo& g, const Escenario& e) {
    Criticos r;
    r.articulacion.assign(g.n, 0);
    r.impacto_art.assign(g.n, 0);
    std::vector<int> ndfs(g.n, -1), bajo(g.n, 0), arista_padre(g.n, -1), sig(g.n, 0), pila;
    std::vector<int> sub(g.n, 1), suma(g.n, 0), maxp(g.n, 0), arbol;  // tamano de subarbol y piezas cortadas
    int contador = 0;
    for (int raiz = 0; raiz < g.n; ++raiz) {
        if (ndfs[raiz] != -1) continue;
        int hijos_raiz = 0;
        size_t primer_puente = r.puentes.size();
        arbol.clear();
        ndfs[raiz] = bajo[raiz] = contador++;
        pila.push_back(raiz);
        arbol.push_back(raiz);
        while (!pila.empty()) {
            int v = pila.back();
            if (sig[v] < (int)g.nd[v].size()) {
                const Arco& a = g.nd[v][sig[v]++];
                if (!e.usable(a.id) || a.id == arista_padre[v]) continue;
                int w = a.dest;
                if (ndfs[w] == -1) {  // arco del arbol
                    arista_padre[w] = a.id;
                    ndfs[w] = bajo[w] = contador++;
                    pila.push_back(w);
                    arbol.push_back(w);
                    if (v == raiz) ++hijos_raiz;
                } else {  // arco de retroceso
                    bajo[v] = std::min(bajo[v], ndfs[w]);
                }
            } else {  // termina la "llamada recursiva" de v
                pila.pop_back();
                if (pila.empty()) continue;
                int p = pila.back();
                bajo[p] = std::min(bajo[p], bajo[v]);
                sub[p] += sub[v];
                if (bajo[v] >= ndfs[p]) {  // el subarbol de v solo se conecta al resto a traves de p
                    suma[p] += sub[v];
                    maxp[p] = std::max(maxp[p], sub[v]);
                    if (p != raiz) r.articulacion[p] = 1;
                }
                if (bajo[v] > ndfs[p]) { r.puentes.push_back(arista_padre[v]); r.impacto_puente.push_back(sub[v]); }
            }
        }
        if (hijos_raiz >= 2) r.articulacion[raiz] = 1;
        const int tam = (int)arbol.size();  // tamano de la componente
        for (size_t i = primer_puente; i < r.puentes.size(); ++i)
            r.impacto_puente[i] = std::min(r.impacto_puente[i], tam - r.impacto_puente[i]);
        for (int u : arbol)
            if (r.articulacion[u]) {
                int resto = tam - 1 - suma[u];  // parte que queda unida "por arriba"
                r.impacto_art[u] = tam - 1 - std::max(resto, maxp[u]);
            }
    }
    for (char c : r.articulacion) r.n_articulacion += c;
    return r;
}

// =====================================================================
// 3. Componentes fuertemente conexas (dos DFS, como en las diapositivas)
//    1) DFS en el grafo original numerando los nodos al terminar (postorden)
//    2) DFS en el grafo traspuesto, empezando por el postorden mayor; cada
//       arbol del segundo recorrido es una componente fuertemente conexa.
//    (En la literatura este esquema se conoce como algoritmo de Kosaraju.)
// =====================================================================
inline Componentes componentes_fuertemente_conexas(const Grafo& g, const Escenario& e) {
    std::vector<int> orden;  // nodos por orden de finalizacion
    orden.reserve(g.n);
    std::vector<char> visto(g.n, 0);
    std::vector<int> sig(g.n, 0), pila;
    for (int s = 0; s < g.n; ++s) {
        if (visto[s]) continue;
        visto[s] = 1;
        pila.push_back(s);
        while (!pila.empty()) {
            int v = pila.back();
            if (sig[v] < (int)g.sal[v].size()) {
                const Arco& a = g.sal[v][sig[v]++];
                if (e.usable(a.id) && !visto[a.dest]) { visto[a.dest] = 1; pila.push_back(a.dest); }
            } else { orden.push_back(v); pila.pop_back(); }
        }
    }
    Componentes r;
    r.comp.assign(g.n, -1);
    for (int i = g.n - 1; i >= 0; --i) {
        int s = orden[i];
        if (r.comp[s] != -1) continue;
        int c = (int)r.tam.size();
        r.tam.push_back(0);
        pila.push_back(s);
        r.comp[s] = c;
        while (!pila.empty()) {
            int v = pila.back();
            pila.pop_back();
            ++r.tam[c];
            for (const Arco& a : g.ent[v])  // grafo traspuesto
                if (e.usable(a.id) && r.comp[a.dest] == -1) { r.comp[a.dest] = c; pila.push_back(a.dest); }
        }
    }
    for (int c = 0; c < r.n_comp(); ++c)
        if (r.mayor == -1 || r.tam[c] > r.tam[r.mayor]) r.mayor = c;
    return r;
}

// =====================================================================
// 4. Dijkstra (SSSP, pesos positivos)
//    invertido = true recorre los arcos entrantes: calcula la distancia DESDE
//    cada nodo HASTA el origen (util para "tiempo hasta el hospital").
// =====================================================================
enum class Peso { Tiempo, Distancia };

struct Camino {
    std::vector<double> dist;  // D[]
    std::vector<int> padre;    // P[]  (-1 = sin camino; P[s] = s)
    std::vector<int> fuente;   // en la version multifuente: origen mas cercano
};

inline double coste_arco(const Arco& a, Peso p, const Escenario& e) {
    return (p == Peso::Tiempo ? a.tiempo : a.longitud) * e.mult(a.id);
}

// Version de clase: seleccion lineal del minimo, O(|V|^2 + |E|).
inline Camino dijkstra_clase(const Grafo& g, int s, const Escenario& e, Peso p, bool invertido = false) {
    Camino r;
    r.dist.assign(g.n, INF);
    r.padre.assign(g.n, -1);
    std::vector<char> T(g.n, 0);  // T[v] = ya visitado
    r.dist[s] = 0;
    r.padre[s] = s;
    for (int i = 0; i < g.n; ++i) {
        int v = -1;
        for (int u = 0; u < g.n; ++u)
            if (!T[u] && (v == -1 || r.dist[u] < r.dist[v])) v = u;
        if (v == -1 || r.dist[v] == INF) break;
        T[v] = 1;
        for (const Arco& a : (invertido ? g.ent[v] : g.sal[v])) {
            if (!e.usable(a.id) || T[a.dest]) continue;
            double nd = r.dist[v] + coste_arco(a, p, e);
            if (nd < r.dist[a.dest]) { r.dist[a.dest] = nd; r.padre[a.dest] = v; }
        }
    }
    return r;
}

// Version optimizada con cola de prioridad: O((|V|+|E|) log |V|).
// Admite varios origenes a la vez (todos a distancia 0); fuente[v] indica
// de cual de ellos es el camino mas corto.
inline Camino dijkstra_heap(const Grafo& g, const std::vector<int>& origenes, const Escenario& e, Peso p,
                            bool invertido = false) {
    Camino r;
    r.dist.assign(g.n, INF);
    r.padre.assign(g.n, -1);
    r.fuente.assign(g.n, -1);
    using Par = std::pair<double, int>;
    std::priority_queue<Par, std::vector<Par>, std::greater<Par>> pq;
    for (size_t i = 0; i < origenes.size(); ++i) {
        int s = origenes[i];
        r.dist[s] = 0; r.padre[s] = s; r.fuente[s] = (int)i;
        pq.push({0.0, s});
    }
    while (!pq.empty()) {
        auto [d, v] = pq.top();
        pq.pop();
        if (d > r.dist[v]) continue;  // entrada obsoleta
        for (const Arco& a : (invertido ? g.ent[v] : g.sal[v])) {
            if (!e.usable(a.id)) continue;
            double nd = d + coste_arco(a, p, e);
            if (nd < r.dist[a.dest]) {
                r.dist[a.dest] = nd; r.padre[a.dest] = v; r.fuente[a.dest] = r.fuente[v];
                pq.push({nd, a.dest});
            }
        }
    }
    return r;
}

inline Camino dijkstra_heap(const Grafo& g, int s, const Escenario& e, Peso p, bool invertido = false) {
    return dijkstra_heap(g, std::vector<int>{s}, e, p, invertido);
}

// Recupera el camino s -> t a partir del array de padres.
inline std::vector<int> recuperar_camino(const std::vector<int>& padre, int t) {
    std::vector<int> c;
    if (padre[t] == -1) return c;
    for (int v = t; ; v = padre[v]) { c.push_back(v); if (padre[v] == v) break; }
    std::reverse(c.begin(), c.end());
    return c;
}

// =====================================================================
// 5. Floyd (APSP, O(|V|^3)) y Warshall (cierre transitivo)
//    Solo son viables sobre subgrafos pequenos; en el proyecto se usan para
//    contrastar con "Dijkstra desde cada nodo" (comparacion del OE4).
// =====================================================================
using Matriz = std::vector<std::vector<double>>;

// Matriz de costes D0 (caso base de Floyd) a partir de un grafo.
inline Matriz matriz_costes(const Grafo& g, Peso p) {
    Matriz D(g.n, std::vector<double>(g.n, INF));
    for (int i = 0; i < g.n; ++i) {
        D[i][i] = 0;
        for (const Arco& a : g.sal[i])
            D[i][a.dest] = std::min(D[i][a.dest], p == Peso::Tiempo ? a.tiempo : a.longitud);
    }
    return D;
}

// Floyd con reconstruccion de caminos: P[i][j] = k si el camino optimo pasa por k.
inline void floyd(Matriz& D, std::vector<std::vector<int>>& P) {
    int n = (int)D.size();
    P.assign(n, std::vector<int>(n, -1));
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i) {
            if (D[i][k] == INF) continue;
            for (int j = 0; j < n; ++j)
                if (D[i][k] + D[k][j] < D[i][j]) { D[i][j] = D[i][k] + D[k][j]; P[i][j] = k; }
        }
}

// Camino i -> j (procedimiento recursivo de las diapositivas).
inline void camino_floyd(const std::vector<std::vector<int>>& P, int i, int j, std::vector<int>& out) {
    int k = P[i][j];
    if (k == -1) return;
    camino_floyd(P, i, k, out);
    out.push_back(k);
    camino_floyd(P, k, j, out);
}

// Warshall: A[i][j] = existe un camino de i a j.
inline std::vector<std::vector<char>> warshall(std::vector<std::vector<char>> A) {
    int n = (int)A.size();
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i)
            if (A[i][k])
                for (int j = 0; j < n; ++j) A[i][j] = A[i][j] || A[k][j];
    return A;
}

// Subgrafo inducido por los primeros `limite` nodos alcanzados desde `origen`
// con BFS no dirigida. Devuelve el subgrafo y la lista de nodos originales.
inline Grafo subgrafo_bfs(const Grafo& g, int origen, int limite, std::vector<int>& nodos) {
    std::vector<int> idx(g.n, -1);
    nodos.clear();
    nodos.push_back(origen);
    idx[origen] = 0;
    for (size_t h = 0; h < nodos.size() && (int)nodos.size() < limite; ++h)
        for (const Arco& a : g.nd[nodos[h]])
            if (idx[a.dest] == -1 && (int)nodos.size() < limite) {
                idx[a.dest] = (int)nodos.size();
                nodos.push_back(a.dest);
            }
    Grafo s((int)nodos.size());
    for (size_t i = 0; i < nodos.size(); ++i)
        for (const Arco& a : g.sal[nodos[i]])
            if (idx[a.dest] != -1) {
                s.sal[i].push_back({idx[a.dest], a.id, a.tiempo, a.longitud});
                s.ent[idx[a.dest]].push_back({(int)i, a.id, a.tiempo, a.longitud});
            }
    return s;
}

}  // namespace aed
