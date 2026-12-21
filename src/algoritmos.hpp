#pragma once

#include <algorithm>
#include <functional>
#include <queue>
#include <utility>
#include <vector>

#include "grafo.hpp"

using namespace std;

namespace aed {

// Componentes conexas con BFS (diapositivas 22-25 y 30-32): cada BFS desde un nodo sin visitar descubre una componente.
struct Componentes {
    vector<int> comp;  // comp[v] = índice de la componente de v
    vector<int> tam;   // tam[c] = número de nodos de la componente c
    int mayor = -1;    // índice de la componente más grande
    int n_comp() const { return (int)tam.size(); }
};

// BFS_comp_aux de la diapositiva 31: recorre la componente del nodo s.
inline void BFS_comp_aux(const Grafo& G, int s, vector<char>& visitado,
                         vector<int>& componente, const Escenario& e) {
    queue<int> cola;  // cola FIFO (en las diapositivas es un deque)
    cola.push(s);
    visitado[s] = 1;
    while (!cola.empty()) {       // mientras la cola no esté vacía
        int v = cola.front();     // sacamos el primero
        cola.pop();               // y lo quitamos
        componente.push_back(v);  // lo metemos en la componente
        for (const Arco& a : G.nd[v]) {  // para cada nodo adyacente a v
            int u = a.dest;
            if (e.usable(a.id) && !visitado[u]) {
                visitado[u] = 1;
                cola.push(u);  // lo añadimos a la cola
            }
        }
    }
}

// BFS_comp de la diapositiva 31: lanza un BFS desde cada nodo sin visitar.
inline Componentes BFS_comp(const Grafo& G, const Escenario& e) {
    vector<char> visitado(G.n, 0);
    vector<vector<int>> componentes;  // lista de componentes, cada una con sus nodos
    for (int i = 0; i < G.n; ++i) {
        if (!visitado[i]) {
            vector<int> componente;
            BFS_comp_aux(G, i, visitado, componente, e);
            componentes.push_back(componente);
        }
    }
    // pasamos el resultado al formato que usa el resto del programa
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

// Tarjan: puntos de articulación y puentes (diapositivas 77-81). Seguimos los pasos de la diapositiva 80:
//  1. DFS numerando los nodos en el orden del recorrido (ndfs).
//  2. Al terminar de procesar v calculamos bajo[v], el menor ndfs al que se llega desde su subárbol.
//  3. La raíz es punto de articulación si tiene 2 o más hijos.
//  4. Un nodo v es punto de articulación si tiene un hijo w con bajo[w] >= ndfs[v].
// Además de las diapositivas, la arista (v,w) es un puente si bajo[w] > ndfs[v], y calculamos el
// impacto (nodos que quedan aislados) con el tamaño de cada subárbol del DFS.
struct Articulacion {
    vector<char> articulacion;   // 1 si el nodo es punto de articulación
    vector<int> impacto_art;     // por nodo: nodos que quedan separados de la parte principal
    vector<int> puentes;         // ids de las aristas que son puente
    vector<int> impacto_puente;  // paralelo a puentes: nodos del lado menor
    int n_articulacion = 0;
};

inline Articulacion puntos_articulacion(const Grafo& G, const Escenario& e) {
    Articulacion r;
    r.articulacion.assign(G.n, 0);
    r.impacto_art.assign(G.n, 0);
    vector<int> ndfs(G.n, -1), bajo(G.n, 0), arista_padre(G.n, -1), sig(G.n, 0), pila;
    vector<int> sub(G.n, 1), suma(G.n, 0), maxp(G.n, 0), arbol;  // tamaño del subárbol y de las piezas que se cortan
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
                const Arco& a = G.nd[v][sig[v]++];  // siguiente arco de v
                if (!e.usable(a.id) || a.id == arista_padre[v]) continue;
                int w = a.dest;
                if (ndfs[w] == -1) {  // arco del árbol: numeramos w (paso 1)
                    arista_padre[w] = a.id;
                    ndfs[w] = bajo[w] = contador++;
                    pila.push_back(w);
                    arbol.push_back(w);
                    if (v == raiz) ++hijos_raiz;
                } else {  // arco de retroceso (v,w): cuenta para bajo[v] (paso 2)
                    bajo[v] = min(bajo[v], ndfs[w]);
                }
            } else {  // v ya no tiene más vecinos: es como terminar su llamada recursiva
                pila.pop_back();
                if (pila.empty()) continue;
                int p = pila.back();              // p es el padre de v en el árbol
                bajo[p] = min(bajo[p], bajo[v]);  // paso 2: bajo[p] recoge el de su hijo v
                sub[p] += sub[v];
                if (bajo[v] >= ndfs[p]) {  // paso 4: el subárbol de v solo se conecta con el resto a través de p
                    suma[p] += sub[v];
                    maxp[p] = max(maxp[p], sub[v]);
                    if (p != raiz) r.articulacion[p] = 1;
                }
                if (bajo[v] > ndfs[p]) { r.puentes.push_back(arista_padre[v]); r.impacto_puente.push_back(sub[v]); }
            }
        }
        if (hijos_raiz >= 2) r.articulacion[raiz] = 1;  // paso 3: la raíz con 2 o más hijos
        const int tam = (int)arbol.size();  // tamaño de la componente
        for (size_t i = primer_puente; i < r.puentes.size(); ++i)
            r.impacto_puente[i] = min(r.impacto_puente[i], tam - r.impacto_puente[i]);
        for (int u : arbol)
            if (r.articulacion[u]) {
                int resto = tam - 1 - suma[u];  // parte que queda unida por arriba
                r.impacto_art[u] = tam - 1 - max(resto, maxp[u]);
            }
    }
    for (char c : r.articulacion) r.n_articulacion += c;
    return r;
}

// Componentes fuertemente conexas con dos DFS (diapositivas 66-70). Los tres pasos de la diapositiva 68:
//  1. DFS sobre G numerando los nodos por orden de finalización.
//  2. Construimos G' invertiendo las aristas (ya lo tenemos guardado en G.ent).
//  3. DFS sobre G' empezando por el nodo de mayor número: cada árbol es una componente.

// DFS y DFS_graph de las diapositivas 17-18, pero en versión iterativa para no desbordar la pila.
// Devuelve los nodos por orden de finalización (paso 1).
inline vector<int> DFS_orden(const Grafo& G, const Escenario& e) {
    vector<int> orden;
    orden.reserve(G.n);
    vector<char> visitado(G.n, 0);
    vector<int> sig(G.n, 0), pila;
    for (int i = 0; i < G.n; ++i) {
        if (visitado[i]) continue;
        visitado[i] = 1;
        pila.push_back(i);
        while (!pila.empty()) {
            int v = pila.back();
            if (sig[v] < (int)G.sal[v].size()) {
                const Arco& a = G.sal[v][sig[v]++];  // para cada vecino de v
                if (e.usable(a.id) && !visitado[a.dest]) { visitado[a.dest] = 1; pila.push_back(a.dest); }
            } else { orden.push_back(v); pila.pop_back(); }  // v termina: lo apuntamos en el orden
        }
    }
    return orden;
}

inline Componentes componentes_fuertemente_conexas(const Grafo& G, const Escenario& e) {
    // Paso 1: DFS sobre G numerando por orden de finalización.
    vector<int> orden = DFS_orden(G, e);
    // Paso 2: G' es el grafo con las aristas invertidas, que ya tenemos en G.ent.
    // Paso 3: DFS sobre G' empezando por el nodo de mayor número.
    Componentes r;
    r.comp.assign(G.n, -1);
    vector<int> pila;
    for (int i = G.n - 1; i >= 0; --i) {
        int s = orden[i];
        if (r.comp[s] != -1) continue;
        int c = (int)r.tam.size();  // un árbol nuevo = una componente nueva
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

// Dijkstra (diapositivas 45-53). Usamos las variables de la diapositiva 49: D (distancias), P (padres) y T (nodos ya tratados).
// Con invertido = true recorremos los arcos entrantes y así calculamos la distancia desde cada nodo
// hasta el origen, que es lo que necesitamos para el tiempo hasta el hospital.
enum class Peso { Tiempo, Distancia };

struct Camino {
    vector<double> D;    // distancias (INF = no hay camino)
    vector<int> P;       // padres (-1 = no hay camino; P[s] = s)
    vector<int> fuente;  // versión multifuente: origen más cercano de cada nodo
};

// C[v,w] de la diapositiva: coste de recorrer el arco según el peso elegido y el escenario.
inline double coste_arco(const Arco& a, Peso p, const Escenario& e) {
    return (p == Peso::Tiempo ? a.tiempo : a.longitud) * e.mult(a.id);
}

// Versión de clase (diapositivas 49-50): buscamos el mínimo recorriendo todos los nodos, O(|V|^2 + |E|).
inline Camino dijkstra(const Grafo& G, int s, const Escenario& e, Peso p, bool invertido = false) {
    Camino r;
    vector<double>& D = r.D;
    vector<int>& P = r.P;
    D.assign(G.n, INF);       // D todo a infinito menos D[s], que ponemos a 0
    P.assign(G.n, -1);        // P todo a -1 menos P[s], que ponemos a s
    vector<char> T(G.n, 0);   // T todo a falso
    D[s] = 0;
    P[s] = s;
    for (int i = 0; i < G.n; ++i) {                   // para i = 1,...,n
        int v = -1;                                    //   v <- nodo con T[v] falso y mínimo D[v]
        for (int u = 0; u < G.n; ++u)
            if (!T[u] && (v == -1 || D[u] < D[v])) v = u;
        if (v == -1 || D[v] == INF) break;  // los que quedan no son alcanzables
        T[v] = 1;                                      //   T[v] <- verdadero
        for (const Arco& a : (invertido ? G.ent[v] : G.sal[v])) {  // para cada nodo w adyacente a v
            int w = a.dest;
            if (!e.usable(a.id) || T[w]) continue;     //   saltamos las aristas cortadas y los nodos ya tratados
            double nueva = D[v] + coste_arco(a, p, e); //   D[v] + C[v,w]
            if (nueva < D[w]) { D[w] = nueva; P[w] = v; }  //   si mejora: D[w] <- D[v] + C[v,w]; P[w] <- v
        }
    }
    return r;
}

// Versión con cola de prioridad (diapositiva 53), O((|V|+|E|) log |V|).
// Admite varios orígenes a la vez (todos a distancia 0) y fuente[v] dice de cuál de ellos viene
// el camino más corto. Lo usamos con los hospitales como orígenes.
inline Camino dijkstra_heap(const Grafo& G, const vector<int>& origenes, const Escenario& e, Peso p,
                            bool invertido = false) {
    Camino r;
    vector<double>& D = r.D;
    vector<int>& P = r.P;
    D.assign(G.n, INF);
    P.assign(G.n, -1);
    r.fuente.assign(G.n, -1);
    using Par = pair<double, int>;
    priority_queue<Par, vector<Par>, greater<Par>> pq;
    for (size_t i = 0; i < origenes.size(); ++i) {
        int s = origenes[i];
        D[s] = 0; P[s] = s; r.fuente[s] = (int)i;
        pq.push({0.0, s});
    }
    while (!pq.empty()) {
        auto [d, v] = pq.top();
        pq.pop();
        if (d > D[v]) continue;  // entrada obsoleta: ya encontramos un camino mejor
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
    return dijkstra_heap(G, vector<int>{s}, e, p, invertido);
}

// Recupera el camino de s a t siguiendo los padres (diapositiva 51).
inline vector<int> recuperar_camino(const vector<int>& P, int t) {
    vector<int> camino;
    if (P[t] == -1) return camino;  // no hay camino y lo devolvemos vacío
    int v = t;                      // v <- t
    camino.push_back(t);            // camino <- [t]
    while (v != P[v]) {             // mientras v != P[v]
        v = P[v];                   //   v <- P[v]
        camino.push_back(v);        //   camino <- [v] ++ camino (lo añadimos al final y lo damos la vuelta después)
    }
    reverse(camino.begin(), camino.end());
    return camino;
}

// Floyd y Warshall (diapositivas 54-65). Cuestan O(|V|^3), así que solo los usamos en subgrafos pequeños,
// para compararlos con ejecutar Dijkstra desde cada nodo.
using Matriz = vector<vector<double>>;

// Caso base D0 de Floyd (diapositiva 56): 0 si i = j, el peso si hay arista e infinito si no.
inline Matriz matriz_costes(const Grafo& G, Peso p) {
    Matriz D(G.n, vector<double>(G.n, INF));
    for (int i = 0; i < G.n; ++i) {
        D[i][i] = 0;
        for (const Arco& a : G.sal[i])
            D[i][a.dest] = min(D[i][a.dest], p == Peso::Tiempo ? a.tiempo : a.longitud);
    }
    return D;
}

// Floyd con reconstrucción de caminos (diapositiva 59):
// P[i][j] = k si el camino óptimo de i a j pasa por k.
inline void floyd(Matriz& D, vector<vector<int>>& P) {
    int n = (int)D.size();
    P.assign(n, vector<int>(n, -1));
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i) {
            if (D[i][k] == INF) continue;  // si no hay camino de i a k no puede mejorar nada
            for (int j = 0; j < n; ++j)
                if (D[i][k] + D[k][j] < D[i][j]) { D[i][j] = D[i][k] + D[k][j]; P[i][j] = k; }
        }
}

// Procedimiento camino(i, j) de la diapositiva 61, escribe los nodos intermedios en orden.
inline void camino_floyd(const vector<vector<int>>& P, int i, int j, vector<int>& out) {
    int k = P[i][j];
    if (k == -1) return;
    camino_floyd(P, i, k, out);   // camino(i, k)
    out.push_back(k);             // escribimos k
    camino_floyd(P, k, j, out);   // camino(k, j)
}

// Warshall (diapositiva 64): A[i][j] vale 1 si existe un camino de i a j.
inline vector<vector<char>> warshall(vector<vector<char>> A) {
    int n = (int)A.size();
    for (int k = 0; k < n; ++k)
        for (int i = 0; i < n; ++i)
            if (A[i][k])
                for (int j = 0; j < n; ++j) A[i][j] = A[i][j] || A[k][j];
    return A;
}

// Subgrafo con los primeros `limite` nodos que alcanzamos desde `origen` con un BFS no dirigido.
// Devuelve el subgrafo y, en `nodos`, el número original de cada nodo. Es lo que usamos para probar Floyd y Warshall.
inline Grafo subgrafo_bfs(const Grafo& G, int origen, int limite, vector<int>& nodos) {
    vector<int> idx(G.n, -1);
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

/* Hemos implementado los algoritmos con los nombres y los pasos de las diapositivas del tema 4:
     DFS_orden (17-19, 68), BFS_comp_aux y BFS_comp (22-25, 30-32), dijkstra y dijkstra_heap (45-53),
     floyd y camino_floyd (54-62), warshall (63-65), componentes_fuertemente_conexas (66-70)
     y puntos_articulacion (77-81).
   Lo único que cambia respecto a las diapositivas es:
   - Los recorridos DFS son iterativos, con una pila explícita: la red tiene 38.595 nodos y una
     recursión tan profunda podría desbordar la pila. El orden de visita y el coste son los mismos.
   - Todos los algoritmos reciben un Escenario (las aristas cortadas) en lugar de modificar el grafo.
   - En Tarjan añadimos puentes e impacto, que no están en las diapositivas, para distinguir los tramos
     críticos de una simple calle sin salida. Las aristas paralelas se tratan bien porque al subir
     solo ignoramos la arista (por id) por la que hemos bajado, no todas las que van al padre.
   - Dijkstra con cola de prioridad admite varios orígenes, para calcular el hospital más cercano de golpe. */
