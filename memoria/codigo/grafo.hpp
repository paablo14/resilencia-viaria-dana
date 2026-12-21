#pragma once

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

namespace aed {

constexpr double INF = numeric_limits<double>::infinity();

struct Arco {
    int dest;         // nodo destino
    int id;           // id de la arista física (los dos sentidos comparten id)
    double tiempo;    // segundos
    double longitud;  // metros
};

// Escenario de inundación: indica qué aristas están cortadas y qué hacemos con ellas.
//   factor == INF  -> la arista cortada no se puede usar (corte total)
//   factor  < INF  -> se puede usar, pero con el coste multiplicado por factor
struct Escenario {
    const vector<char>* cortada = nullptr;
    double factor = INF;
    bool cortado(int id) const { return cortada && (*cortada)[id]; }
    bool usable(int id) const { return !cortado(id) || factor < INF; }
    double mult(int id) const { return cortado(id) ? factor : 1.0; }
};

class Grafo {
public:
    int n = 0;  // número de nodos
    int m = 0;  // número de aristas físicas
    vector<vector<Arco>> sal, ent, nd;  // salientes, entrantes y vista no dirigida

    explicit Grafo(int n_ = 0) : n(n_), sal(n_), ent(n_), nd(n_) {}

    int agregar_arista(int u, int v, double tiempo, double longitud, bool sentido_unico) {
        int id = m++;  // cada arista física recibe el siguiente id
        sal[u].push_back({v, id, tiempo, longitud});
        ent[v].push_back({u, id, tiempo, longitud});
        nd[u].push_back({v, id, tiempo, longitud});
        nd[v].push_back({u, id, tiempo, longitud});
        if (!sentido_unico) {  // si es de doble sentido añadimos también el arco contrario
            sal[v].push_back({u, id, tiempo, longitud});
            ent[u].push_back({v, id, tiempo, longitud});
        }
        return id;
    }
};

// Separa una línea del CSV sin romper los campos que van entre comillas.
inline vector<string> campos_csv(const string& l) {
    vector<string> r;
    string cur;
    bool comillas = false;
    for (size_t i = 0; i < l.size(); ++i) {
        char c = l[i];
        if (c == '\r') continue;  // ignoramos el salto de línea de Windows
        if (comillas) {
            if (c == '"') {
                if (i + 1 < l.size() && l[i + 1] == '"') { cur += '"'; ++i; }
                else comillas = false;
            } else cur += c;
        } else if (c == '"') comillas = true;
        else if (c == ',') { r.push_back(cur); cur.clear(); }
        else cur += c;
    }
    r.push_back(cur);
    return r;
}

inline vector<vector<string>> leer_csv(const string& ruta) {
    ifstream f(ruta);
    if (!f) throw runtime_error("No se puede abrir " + ruta);
    vector<vector<string>> filas;
    string linea;
    getline(f, linea);  // descartamos la cabecera
    while (getline(f, linea))
        if (!linea.empty() && linea != "\r") filas.push_back(campos_csv(linea));
    return filas;
}

struct Nucleo   { string nombre, tipo; double poblacion; int nodo; };
struct Hospital { string nombre, categoria; int nodo; };

struct Datos {
    Grafo g;
    vector<char> puente_o_tunel;  // 1 si la arista es un puente o un túnel (se indexa por id)
    vector<Nucleo> nucleos;
    vector<Hospital> hospitales;
};

inline Datos cargar_datos(const string& dir) {
    Datos d;
    auto nodos = leer_csv(dir + "/nodos.csv");
    d.g = Grafo((int)nodos.size());
    for (auto& f : leer_csv(dir + "/aristas.csv")) {
        // columnas: id,u,v,longitud_m,vel_kmh,tiempo_s,sentido_unico,puente,tunel,...
        int id = stoi(f[0]);
        int nuevo = d.g.agregar_arista(stoi(f[1]), stoi(f[2]), stod(f[5]),
                                       stod(f[3]), f[6] == "1");
        if (nuevo != id) throw runtime_error("Los ids de aristas.csv deben ser 0..M-1 en orden");
        d.puente_o_tunel.push_back(f[7] == "1" || f[8] == "1");
    }
    for (auto& f : leer_csv(dir + "/nucleos.csv")) {
        // columnas: nombre,tipo,poblacion,nodo,...  (sin población guardamos -1)
        d.nucleos.push_back({f[0], f[1], f[2].empty() ? -1.0 : stod(f[2]), stoi(f[3])});
    }
    for (auto& f : leer_csv(dir + "/hospitales.csv")) {
        // columnas: osm_id,nombre,categoria,nodo,...
        d.hospitales.push_back({f[1], f[2], stoi(f[3])});
    }
    return d;
}

// Máscara de aristas cortadas para un escenario ("T10", "T50", ...).
//  - puentes_transitables: si es true, los puentes y túneles no se cortan.
//  - umbral > 0: cortamos solo si al menos esa fracción de la arista está inundada
//    (fichero aristas_fraccion_*.csv). Con umbral = 0 cortamos con cualquier contacto.
inline vector<char> cargar_cortadas(const string& dir, const string& esc, const Datos& d,
                                         bool puentes_transitables, double umbral = 0) {
    vector<char> mascara(d.g.m, 0);
    const bool por_fraccion = umbral > 0;  // qué fichero leemos depende del criterio
    const string fichero = por_fraccion ? "/aristas_fraccion_" : "/aristas_cortadas_";
    for (auto& f : leer_csv(dir + fichero + esc + ".csv")) {
        int id = stoi(f[0]);
        if (puentes_transitables && d.puente_o_tunel[id]) continue;
        if (por_fraccion && stod(f[3]) < umbral) continue;  // poca parte inundada: no la cortamos
        mascara[id] = 1;
    }
    return mascara;
}

}  // namespace aed

/* Hemos optado por listas de adyacencia (diapositivas 10-15 del tema 4) por estas razones:
   - Red dispersa: con 38.595 nodos y 54.057 aristas, una matriz de adyacencia ocuparía
     más de 1.400 millones de casillas casi vacías, mientras que las listas guardan solo los arcos que existen.
   - Recorrer los vecinos de un nodo cuesta lo que valga su grado, que en carreteras es muy pequeño,
     y eso es lo que necesitan BFS, DFS, Tarjan y Dijkstra.
   - Guardamos tres listas por nodo (sal, ent y nd) para no construir grafos distintos:
     sal para Dijkstra, ent para el grafo invertido (Dijkstra inverso y componentes fuertes)
     y nd para las componentes conexas y los puntos de articulación.
   - Los escenarios de inundación no modifican el grafo, sino que se aplican como una máscara
     de aristas cortadas (Escenario). Así cargamos la red una sola vez y la reutilizamos en todos los escenarios.
   Correspondencia con las diapositivas: crear un grafo de n vértices -> Grafo(n); insertar una arista ->
   agregar_arista(u, v, ...); aristas salientes o entrantes de un nodo -> G.sal[v] o G.ent[v]; etiqueta
   de la arista -> Arco.tiempo y Arco.longitud. */
