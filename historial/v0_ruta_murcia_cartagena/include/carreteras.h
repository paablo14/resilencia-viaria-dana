#ifndef CARRETERAS_H
#define CARRETERAS_H

#include "estructuras.h"

#include <osmium/handler.hpp>
#include <osmium/osm/way.hpp>
#include <osmium/osm/node.hpp>
#include <osmium/osm/relation.hpp>

#include <unordered_map>

// Selección de carreteras
bool esCarreteraSeleccionada(const osmium::Way& way);

// Contador de elementos OSM
struct ContadorOSM : public osmium::handler::Handler {

    uint64_t nodos = 0;
    uint64_t vias = 0;
    uint64_t relaciones = 0;
    uint64_t carreteras = 0;

    void node(const osmium::Node& nodo);
    void relation(const osmium::Relation& relacion);
    void way(const osmium::Way& way);
};

// Contador de nodos utilizados por carreteras
struct ContadorNodosCarretera :
    public osmium::handler::Handler {

    std::unordered_map<int64_t, unsigned int> usos;

    void way(const osmium::Way& way);
};

// Lector de coordenadas de nodos
struct LectorNodosCarretera :
    public osmium::handler::Handler {

    const std::unordered_map<int64_t, unsigned int>& necesarios;

    std::unordered_map<int64_t, Coordenada> nodos;

    explicit LectorNodosCarretera(
        const std::unordered_map<int64_t, unsigned int>& mapa
    );

    void node(const osmium::Node& nodo);
};

// Lector y constructor de aristas
struct LectorAristasCarretera :
    public osmium::handler::Handler {

    const std::unordered_map<int64_t, Coordenada>& nodos;

    Grafo& grafo;

    uint64_t segmentos = 0;
    uint64_t omitidos = 0;

    LectorAristasCarretera(
        const std::unordered_map<int64_t, Coordenada>& coordenadas,
        Grafo& destino
    );

    void way(const osmium::Way& way);
};

// Límites geográficos del grafo
bool calcularLimitesGrafo(
    const Grafo& grafo,
    double& minX,
    double& minY,
    double& maxX,
    double& maxY
);

// Nodo más cercano a una coordenada
int64_t buscarNodoMasCercano(
    const Grafo& grafo,
    double x,
    double y
);

#endif
