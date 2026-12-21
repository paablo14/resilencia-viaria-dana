// algoritmos.hpp - Algoritmos de grafos del Tema 4 (AED I), con la estructura y
// los nombres de las diapositivas "Grafos" (J. A. Hernandez Lopez, 3-nov-2026).
//
//   Algoritmo                              Funcion aqui                        Diapositivas
//   Recorrido en profundidad (DFS)         DFS_orden                           17-19, 68
//   Recorrido en anchura (BFS)             BFS_comp_aux                        22-25
//   Componentes conexas                    BFS_comp                            30-32
//   Dijkstra (SSSP)                        dijkstra, dijkstra_heap             45-53
//   Floyd (APSP) y camino(i, j)            floyd, camino_floyd                 54-62
//   Warshall (cierre transitivo)           warshall                            63-65
//   Componentes fuertemente conexas        componentes_fuertemente_conexas     66-70
//   Puntos de articulacion (ndfs, bajo)    puntos_articulacion                 77-81
//
// Notas de diseno (no cambian lo que calcula cada algoritmo):
//  * Los recorridos DFS son ITERATIVOS (pila explicita) en lugar de recursivos: la
//    red tiene 38.595 nodos y una recursion tan profunda puede desbordar la pila.
//  * Los grafos se representan con listas de adyacencia (diap. 14-15): G.sal[v] son
//    los arcos salientes de v, G.ent[v] los entrantes y G.nd[v] la vista no dirigida.
//  * Todos respetan un Escenario (aristas cortadas) sin modificar el grafo.
#pragma once

#include <algorithm>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include "grafo.hpp"

namespace aed {

// =====================================================================
// 1. Recorrido en anchura y componentes conexas             O(|V|+|E|)
//    (diap. 22-25 y 30-32). Cada recorrido BFS desde un nodo sin visitar
//    descubre exactamente una componente conexa.
// =====================================================================
struct Componentes {
    std::vector<int> comp;  // comp[v] = indice de la componente de v
    std::vector<int> tam;   // tam[c]  = numero de nodos de la componente c
    int mayor = -1;         // indice de la componente mas grande
    int n_comp() const { return (int)tam.size(); }
};

// BFS_comp_aux(G, s, visitado, componente)  -- diapositiva 31
inline void BFS_comp_aux(const Grafo& G, int s, std::vector<char>& visitado,
                         std::vector<int>& componente, const Escenario& e) {
    std::queue<int> cola;        // cola FIFO (en las diapositivas, un deque)
    cola.push(s);
    visitado[s] = 1;
    while (!cola.empty()) {      // mientras la cola no es vacia
        int v = cola.front();    // saco el primero
        cola.pop();              // y lo quito
        componente.push_back(v); // lo meto a la componente conexa
        for (const Arco& a : G.nd[v]) {  // para cada nodo adyacente a v
            int u = a.dest;
            if (e.usable(a.id) && !visitado[u]) {
                visitado[u] = 1;
                cola.push(u);    // lo anado a la cola
            }
        }
    }
}

// BFS_comp(G)  -- diapositiva 31
inline Componentes BFS_comp(const Grafo& G, const Escenario& e) {
    std::vector<char> visitado(G.n, 0);
    std::vector<std::vector<int>> componentes;  // lista de listas de nodos
    for (int i = 0; i < G.n; ++i) {
        if (!visitado[i]) {
            std::vector<int> componente;
            BFS_comp_aux(G, i, visitado, componente, e);
            componentes.push_back(componente);
        }
    }
    // Resumen en el formato que usa el resto del programa.
    Componentes r;
    r.comp.assign(G.n, -1);
    for (size_t c = 0; c < componentes.size(); ++c) {
        r.tam.push_back((int)componentes[c].size());
        for (int v : componentes[c]) r.comp[v] = (int)c;
    }
    for (int c = 0; c < r.n_comp(); ++c)
        if (r.mayor == -1 || r.tam[c] > r.tam[r.mayor]) r.mayor = c;
    return r;
}

// =====================================================================
// 2. Puntos de articulacion y puentes: algoritmo de Tarjan  O(|V|+|E|)
//    (diap. 77-81). Funcionamiento, como en la diapositiva 80:
//      1. DFS numerando los nodos en el orden del recorrido: ndfs[].
//      2. Al terminar la llamada recursiva de v se calcula bajo[v]:
//           bajo[v] = min{ ndfs[v], ndfs[z] (arcos de retroceso (v,z)), bajo[y] (hijos y) }
//      3. La raiz es punto de articulacion si y solo si tiene 2 o mas hijos.
//      4. Un nodo v es punto de articulacion si y solo si tiene un hijo w
//         con bajo[w] >= ndfs[v].
//    Ampliaciones (no estan en las diapositivas):
//      - la arista (v,w) del arbol es un PUENTE si bajo[w] > ndfs[v];
//      - IMPACTO: con el tamano de cada subarbol DFS se sabe cuantos nodos quedan
//        aislados al cortar un puente o quitar un punto de articulacion, y asi se
//        distinguen los tramos criticos de una simple calle sin salida.
//    Las aristas paralelas se tratan bien: al subir solo se ignora la arista
//    (por id) por la que se bajo, no todas las que van al padre.
// =====================================================================
struct Articulacion {
    std::vector<char> articulacion;  // por nodo
    std::vector<int> impacto_art;    // por nodo: nodos que quedan separados de la parte principal
    std::vector<int> puentes;        // ids de arista
    std::vector<int> impacto_puente; // paralelo a puentes: nodos del lado menor
    int n_articulacion = 0;
};

inline Articulacion puntos_articulacion(const Grafo& G, const Escenario& e) {
    Articulacion r;
    r.articulacion.assign(G.n, 0);
    r.impacto_art.assign(G.n, 0);
    std::vector<int> ndfs(G.n, -1), bajo(G.n, 0), arista_padre(G.n, -1), sig(G.n, 0), pila;
    std::vector<int> sub(G.n, 1), suma(G.n, 0), maxp(G.n, 0), arbol;  // tamano de subarbol y piezas cortadas
    int contador = 0;
    for (int raiz = 0; raiz < G.n; ++raiz) {
        if (ndfs[raiz] != -1) continue;
        int hijos_raiz = 0;
        size_t primer_puente = r.puentes.size();
        arbol.clear();
        ndfs[raiz] = bajo[raiz] = contador++;
        pila.push_back(raiz);
        arbol.push_back(raiz);
        while (!pila.empty()) {
            int v = pila.back();
            if (sig[v] < (int)G.nd[v].size()) {
                const Arco& a = G.nd[v][sig[v]++];
                if (!e.usable(a.id) || a.id == arista_padre[v]) continue;
                int w = a.dest;
                if (ndfs[w] == -1) {  // arco del arbol: se numera w (paso 1)
                    arista_padre[w] = a.id;
                    ndfs[w] = bajo[w] = contador++;
                    pila.push_back(w);
                    arbol.push_back(w);
                    if (v == raiz) ++hijos_raiz;
                } else {  // arco de retroceso (v,w): cuenta para bajo[v] (paso 2)
                    bajo[v] = std::min(bajo[v], ndfs[w]);
                }
            } else {  // termina la "llamada recursiva" de v
                pila.pop_back();
                if (pila.empty()) continue;
                int p = pila.back();                  // p es el padre de v en el arbol
                bajo[p] = std::min(bajo[p], bajo[v]); // paso 2: bajo[p] recoge el de su hijo v
                sub[p] += sub[v];
                if (bajo[v] >= ndfs[p]) {  // paso 4: el subarbol de v solo se conecta al resto a traves de p
                    suma[p] += sub[v];
                    maxp[p] = std::max(maxp[p], sub[v]);
                    if (p != raiz) r.articulacion[p] = 1;
                }
                if (bajo[v] > ndfs[p]) { r.puentes.push_back(arista_padre[v]); r.impacto_puente.push_back(sub[v]); }
            }
        }
        if (hijos_raiz >= 2) r.articulacion[raiz] = 1;  // paso 3: la raiz con 2 o mas hijos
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
// 3. Componentes fuertemente conexas (dos DFS)               O(|V|+|E|)
//    (diap. 66-70). Los tres pasos de la diapositiva 68:
//      1. DFS sobre el grafo original G numerando cada nodo por el orden en
//         que termina de procesarse.
//      2. Construir G' con las aristas invertidas (aqui ya esta guardado en G.ent).
//      3. Ordenar los nodos segun el paso 1 (de mayor a menor) y hacer una DFS
//         sobre G'. Cada arbol de expansion es una componente fuertemente conexa.
//    (En la literatura este esquema se conoce como algoritmo de Kosaraju.)
// =====================================================================

// DFS(G, v, visitado) y DFS_graph(G) de las diapositivas 17-18, en version iterativa.
// Devuelve los nodos por orden de finalizacion (paso 1).
inline std::vector<int> DFS_orden(const Grafo& G, const Escenario& e) {
    std::vector<int> orden;
    orden.reserve(G.n);
    std::vector<char> visitado(G.n, 0);
    std::vector<int> sig(G.n, 0), pila;
    for (int i = 0; i < G.n; ++i) {
        if (visitado[i]) continue;
        visitado[i] = 1;
        pila.push_back(i);
        while (!pila.empty()) {
            int v = pila.back();
            if (sig[v] < (int)G.sal[v].size()) {
                const Arco& a = G.sal[v][sig[v]++];  // para cada vecino de v
                if (e.usable(a.id) && !visitado[a.dest]) { visitado[a.dest] = 1; pila.push_back(a.dest); }
            } else { orden.push_back(v); pila.pop_back(); }  // v termina
        }
    }
    return orden;
}

inline Componentes componentes_fuertemente_conexas(const Grafo& G, const Escenario& e) {
    // Paso 1: DFS sobre G numerando por orden de finalizacion.
    std::vector<int> orden = DFS_orden(G, e);
    // Paso 2: G' = grafo con las aristas invertidas  ->  G.ent
    // Paso 3: DFS sobre G' empezando por el nodo de mayor numero.
    Componentes r;
    r.comp.assign(G.n, -1);
    std::vector<int> pila;
    for (int i = G.n - 1; i >= 0; --i) {
        int s = orden[i];
        if (r.comp[s] != -1) continue;
        int c = (int)r.tam.size();  // un nuevo arbol de expansion = una nueva componente
        r.tam.push_back(0);
        pila.push_back(s);
        r.comp[s] = c;
        while (!pila.empty()) {
            int v = pila.back();
            pila.pop_back();
            ++r.tam[c];
            for (const Arco& a : G.ent[v])  // vecinos en el grafo invertido
                if (e.usable(a.id) && r.comp[a.dest] == -1) { r.comp[a.dest] = c; pila.push_back(a.dest); }
        }
    }
    for (int c = 0; c < r.n_comp(); ++c)
        if (r.mayor == -1 || r.tam[c] > r.tam[r.mayor]) r.mayor = c;
    return r;
}

// =====================================================================
// 4. Algoritmo de Dijkstra (SSSP, pesos positivos)
//    (diap. 45-53). Variables de la diapositiva 49:
//      D[]  distancias provisionales      P[]  padres      T[]  nodos ya visitados
//    invertido = true recorre los arcos entrantes: calcula la distancia DESDE
//    cada nodo HASTA el origen (util para "tiempo hasta el hospital").
// =====================================================================
enum class Peso { Tiempo, Distancia };

struct Camino {
    std::vector<double> D;     // D[]  (INF = sin camino)
    std::vector<int> P;        // P[]  (-1 = sin camino; P[s] = s)
    std::vector<int> fuente;   // version multifuente: origen mas cercano de cada nodo
};

// C[v,w] de la diapositiva: coste de recorrer el arco, segun el peso elegido y el escenario.
inline double coste_arco(const Arco& a, Peso p, const Escenario& e) {
    return (p == Peso::Tiempo ? a.tiempo : a.longitud) * e.mult(a.id);
}

// Version de clase (diap. 49-50): seleccion lineal del minimo, O(|V|^2 + |E|).
inline Camino dijkstra(const Grafo& G, int s, const Escenario& e, Peso p, bool invertido = false) {
    Camino r;
    std::vector<double>& D = r.D;
    std::vector<int>& P = r.P;
    D.assign(G.n, INF);            // D todo a infinito menos D[s] que se pone a 0
    P.assign(G.n, -1);             // P todo a -1 menos P[s] que se pone a s
    std::vector<char> T(G.n, 0);   // T todo a falso
    D[s] = 0;
    P[s] = s;
    for (int i = 0; i < G.n; ++i) {                   // Para i = 1,...,n hacer:
        int v = -1;                                    //   v <- nodo con T[v] falso y minimo D[v]
        for (int u = 0; u < G.n; ++u)
            if (!T[u] && (v == -1 || D[u] < D[v])) v = u;
        if (v == -1 || D[v] == INF) break;
        T[v] = 1;                                      //   T[v] <- verdadero
        for (const Arco& a : (invertido ? G.ent[v] : G.sal[v])) {  // para cada nodo w adyacente a v
            int w = a.dest;
            if (!e.usable(a.id) || T[w]) continue;     //   si no T[w] ...
            double nueva = D[v] + coste_arco(a, p, e); //   ... y D[v] + C[v,w] < D[w] entonces
            if (nueva < D[w]) { D[w] = nueva; P[w] = v; }  //   D[w] <- D[v] + C[v,w];  P[w] <- v
        }
    }
    return r;
}

// Version optimizada con cola de prioridad (diap. 53): O((|V|+|E|) log |V|).
// Admite varios origenes a la vez (todos a distancia 0); fuente[v] indica
// de cual de ellos es el camino mas corto.
inline Camino dijkstra_heap(const Grafo& G, const std::vector<int>& origenes, const Escenario& e, Peso p,
                            bool invertido = false) {
    Camino r;
    std::vector<double>& D = r.D;
    std::vector<int>& P = r.P;
    D.assign(G.n, INF);
    P.assign(G.n, -1);
    r.fuente.assign(G.n, -1);
    using Par = std::pair<double, int>;
    std::priority_queue<Par, std::vector<Par>, std::greater<Par>> pq;
    for (size_t i = 0; i < origenes.size(); ++i) {
        int s = origenes[i];
        D[s] = 0; P[s] = s; r.fuente[s] = (int)i;
        pq.push({0.0, s});
    }
    while (!pq.empty()) {
        auto [d, v] = pq.top();
        pq.pop();
        if (d > D[v]) continue;  // entrada obsoleta
        for (const Arco& a : (invertido ? G.ent[v] : G.sal[v])) {
            if (!e.usable(a.id)) continue;
            int w = a.dest;
            double nueva = d + coste_arco(a, p, e);
            if (nueva < D[w]) {
                D[w] = nueva; P[w] = v; r.fuente[w] = r.fuente[v];
                pq.push({nueva, w});
            }
        }
    }
    return r;
}

inline Camino dijkstra_heap(const Grafo& G, int s, const Escenario& e, Peso p, bool invertido = false) {
    return dijkstra_heap(G, std::vector<int>{s}, e, p, invertido);
}

// Recuperar el camino de s a t (diapositiva 51).
inline std::vector<int> recuperar_camino(const std::vector<int>& P, int t) {
    std::vector<int> camino;
    if (P[t] == -1) return camino;  // no hay camino
    int v = t;                      // v <- t
    camino.push_back(t);            // camino <- [t]
    while (v != P[v]) {             // mientras v != P[v]
        v = P[v];                   //   v <- P[v]
        camino.push_back(v);        //   camino <- [v] ++ camino   (aqui se anade al final y se invierte despues)
    }
    std::reverse(camino.begin(), camino.end());
    return camino;
}

// =====================================================================
// 5. Floyd (APSP, O(|V|^3)) y Warshall (cierre transitivo)
//    (diap. 54-65). Solo son viables sobre subgrafos pequenos; en el proyecto se
//    usan para contrastar con "Dijkstra desde cada nodo" (comparacion del OE4).
// =====================================================================
using Matriz = std::vector<std::vector<double>>;

// Caso base D0 de Floyd (diapositiva 56): 0 si i = j, w(i,j) si hay arista, infinito si no.
inline Matriz matriz_costes(const Grafo& G, Peso p) {
    Matriz D(G.n, std::vector<double>(G.n, INF));
    for (int i = 0; i < G.n; ++i) {
        D[i][i] = 0;
        for (const Arco& a : G.sal[i])
            D[i][a.dest] = std::min(D[i][a.dest], p == Peso::Tiempo ? a.tiempo : a.longitud);
    }
    return D;
}

// Algorithm 2 de la diapositiva 59 (Floyd con reconstruccion de caminos):
// P[i][j] = k si el camino optimo de i a j pasa por k.
inline void floyd(Matriz& D, std::vector<std::vector<int>>& P) {
    int n = (int)D.size();
    P.assign(n, std::vector<int>(n, -1));
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i) {
            if (D[i][k] == INF) continue;  // atajo: sin camino de i a k no puede mejorar nada
            for (int j = 0; j < n; ++j)
                if (D[i][k] + D[k][j] < D[i][j]) { D[i][j] = D[i][k] + D[k][j]; P[i][j] = k; }
        }
}

// Procedimiento camino(i, j) de la diapositiva 61.
inline void camino_floyd(const std::vector<std::vector<int>>& P, int i, int j, std::vector<int>& out) {
    int k = P[i][j];
    if (k == -1) return;
    camino_floyd(P, i, k, out);   // camino(i, k)
    out.push_back(k);             // escribe k
    camino_floyd(P, k, j, out);   // camino(k, j)
}

// Algoritmo de Warshall (diapositiva 64): A[i][j] = existe un camino de i a j.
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
inline Grafo subgrafo_bfs(const Grafo& G, int origen, int limite, std::vector<int>& nodos) {
    std::vector<int> idx(G.n, -1);
    nodos.clear();
    nodos.push_back(origen);
    idx[origen] = 0;
    for (size_t h = 0; h < nodos.size() && (int)nodos.size() < limite; ++h)
        for (const Arco& a : G.nd[nodos[h]])
            if (idx[a.dest] == -1 && (int)nodos.size() < limite) {
                idx[a.dest] = (int)nodos.size();
                nodos.push_back(a.dest);
            }
    Grafo S((int)nodos.size());
    for (size_t i = 0; i < nodos.size(); ++i)
        for (const Arco& a : G.sal[nodos[i]])
            if (idx[a.dest] != -1) {
                S.sal[i].push_back({idx[a.dest], a.id, a.tiempo, a.longitud});
                S.ent[idx[a.dest]].push_back({(int)i, a.id, a.tiempo, a.longitud});
            }
    return S;
}

}  // namespace aed
