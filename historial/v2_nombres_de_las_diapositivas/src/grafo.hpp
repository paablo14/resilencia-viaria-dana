// grafo.hpp - TAD grafo con listas de adyacencia y carga de los CSV del proyecto.
//
// Modelo: cada arista fisica (tramo de carretera) tiene un id. Si es de sentido
// unico genera un solo arco u->v; si no, dos arcos (u->v y v->u) con el mismo id.
// Se guardan tres listas por nodo:
//   sal : arcos salientes            (Dijkstra, recorridos en grafo dirigido)
//   ent : arcos entrantes            (Dijkstra inverso, grafo traspuesto)
//   nd  : vista no dirigida          (componentes conexas, puntos de articulacion)
// Los escenarios de inundacion no modifican el grafo: se aplican como una
// mascara de aristas cortadas (ver Escenario).
// Correspondencia con las diapositivas (TAD grafo, diap. 10-15):
//   crear un grafo con n vertices   -> Grafo(n)
//   insertar una arista              -> agregar_arista(u, v, ...)
//   iterar aristas salientes/entrantes de un nodo -> G.sal[v] / G.ent[v]
//   etiqueta de la arista (peso)     -> Arco.tiempo y Arco.longitud
// Implementacion: listas de adyacencia, A[i] = lista de arcos (destino, etiqueta).
#pragma once

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace aed {

constexpr double INF = std::numeric_limits<double>::infinity();

struct Arco {
    int dest;         // nodo destino
    int id;           // id de la arista fisica
    double tiempo;    // segundos
    double longitud;  // metros
};

// Escenario de inundacion: aristas cortadas y que hacer con ellas.
//   factor == INF  -> la arista cortada no se puede usar (corte total)
//   factor  < INF  -> se puede usar con el coste multiplicado por factor
struct Escenario {
    const std::vector<char>* cortada = nullptr;
    double factor = INF;
    bool cortado(int id) const { return cortada && (*cortada)[id]; }
    bool usable(int id) const { return !cortado(id) || factor < INF; }
    double mult(int id) const { return cortado(id) ? factor : 1.0; }
};

class Grafo {
public:
    int n = 0;  // numero de nodos
    int m = 0;  // numero de aristas fisicas
    std::vector<std::vector<Arco>> sal, ent, nd;

    explicit Grafo(int n_ = 0) : n(n_), sal(n_), ent(n_), nd(n_) {}

    int agregar_arista(int u, int v, double tiempo, double longitud, bool sentido_unico) {
        int id = m++;
        sal[u].push_back({v, id, tiempo, longitud});
        ent[v].push_back({u, id, tiempo, longitud});
        nd[u].push_back({v, id, tiempo, longitud});
        nd[v].push_back({u, id, tiempo, longitud});
        if (!sentido_unico) {
            sal[v].push_back({u, id, tiempo, longitud});
            ent[u].push_back({v, id, tiempo, longitud});
        }
        return id;
    }
};

// ----------------------------------------------------------------- CSV
// Separa una linea CSV respetando campos entre comillas.
inline std::vector<std::string> campos_csv(const std::string& l) {
    std::vector<std::string> r;
    std::string cur;
    bool comillas = false;
    for (size_t i = 0; i < l.size(); ++i) {
        char c = l[i];
        if (c == '\r') continue;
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

inline std::vector<std::vector<std::string>> leer_csv(const std::string& ruta) {
    std::ifstream f(ruta);
    if (!f) throw std::runtime_error("No se puede abrir " + ruta);
    std::vector<std::vector<std::string>> filas;
    std::string linea;
    std::getline(f, linea);  // cabecera
    while (std::getline(f, linea))
        if (!linea.empty() && linea != "\r") filas.push_back(campos_csv(linea));
    return filas;
}

// ------------------------------------------------------------ Datos del proyecto
struct Nucleo   { std::string nombre, tipo; double poblacion; int nodo; };
struct Hospital { std::string nombre, categoria; int nodo; };

struct Datos {
    Grafo g;
    std::vector<char> puente_o_tunel;  // por id de arista
    std::vector<Nucleo> nucleos;
    std::vector<Hospital> hospitales;
};

inline Datos cargar_datos(const std::string& dir) {
    Datos d;
    auto nodos = leer_csv(dir + "/nodos.csv");
    d.g = Grafo((int)nodos.size());
    for (auto& f : leer_csv(dir + "/aristas.csv")) {
        // id,u,v,longitud_m,vel_kmh,tiempo_s,sentido_unico,puente,tunel,...
        int id = std::stoi(f[0]);
        int nuevo = d.g.agregar_arista(std::stoi(f[1]), std::stoi(f[2]), std::stod(f[5]),
                                       std::stod(f[3]), f[6] == "1");
        if (nuevo != id) throw std::runtime_error("Los ids de aristas.csv deben ser 0..M-1 en orden");
        d.puente_o_tunel.push_back(f[7] == "1" || f[8] == "1");
    }
    for (auto& f : leer_csv(dir + "/nucleos.csv")) {
        // nombre,tipo,poblacion,nodo,...
        d.nucleos.push_back({f[0], f[1], f[2].empty() ? -1.0 : std::stod(f[2]), std::stoi(f[3])});
    }
    for (auto& f : leer_csv(dir + "/hospitales.csv")) {
        // osm_id,nombre,categoria,nodo,...
        d.hospitales.push_back({f[1], f[2], std::stoi(f[3])});
    }
    return d;
}

// Mascara de aristas cortadas para un escenario ("T10", "T50", ...).
//  - puentes_transitables: los puentes y tuneles no se cortan.
//  - umbral > 0: se corta solo si al menos esa fraccion de la arista esta inundada
//    (fichero aristas_fraccion_*.csv). Con umbral = 0 se corta con cualquier contacto.
inline std::vector<char> cargar_cortadas(const std::string& dir, const std::string& esc, const Datos& d,
                                         bool puentes_transitables, double umbral = 0) {
    std::vector<char> mascara(d.g.m, 0);
    const bool por_fraccion = umbral > 0;
    const std::string fichero = por_fraccion ? "/aristas_fraccion_" : "/aristas_cortadas_";
    for (auto& f : leer_csv(dir + fichero + esc + ".csv")) {
        int id = std::stoi(f[0]);
        if (puentes_transitables && d.puente_o_tunel[id]) continue;
        if (por_fraccion && std::stod(f[3]) < umbral) continue;
        mascara[id] = 1;
    }
    return mascara;
}

}  // namespace aed
