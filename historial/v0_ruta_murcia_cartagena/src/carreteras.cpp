
#include "carreteras.h"
#include "localidades.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <string>

// ============================================
// SELECCION DE CARRETERAS
// ============================================

bool esCarreteraSeleccionada(const osmium::Way& way) {

    const char* highway = way.tags()["highway"];

    if (highway == nullptr) {
        return false;
    }

    const std::string tipo = highway;

    return tipo == "motorway" ||
           tipo == "motorway_link" ||
           tipo == "trunk" ||
           tipo == "trunk_link" ||
           tipo == "primary" ||
           tipo == "primary_link" ||
           tipo == "secondary" ||
           tipo == "secondary_link" ||
           tipo == "tertiary" ||
           tipo == "tertiary_link" ||
           tipo == "unclassified" ||
           tipo == "residential" ||
           tipo == "living_street" ||
           tipo == "service";
}

// ============================================
// CONTADORES OSM
// ============================================

void ContadorOSM::node(const osmium::Node&) {
    nodos++;
}

void ContadorOSM::relation(const osmium::Relation&) {
    relaciones++;
}

void ContadorOSM::way(const osmium::Way& way) {

    vias++;

    if (esCarreteraSeleccionada(way)) {
        carreteras++;
    }
}

// ============================================
// CONTADOR DE NODOS DE CARRETERAS
// ============================================

void ContadorNodosCarretera::way(
    const osmium::Way& way)
{
    if (!esCarreteraSeleccionada(way)) {
        return;
    }

    for (const auto& nodo : way.nodes()) {
        usos[nodo.ref()]++;
    }
}

// ============================================
// LECTOR DE NODOS
// ============================================

LectorNodosCarretera::LectorNodosCarretera(
    const std::unordered_map<int64_t, unsigned int>& mapa)
    : necesarios(mapa)
{
}

void LectorNodosCarretera::node(
    const osmium::Node& nodo)
{
    if (necesarios.find(nodo.id()) == necesarios.end()) {
        return;
    }

    if (!nodo.location().valid()) {
        return;
    }

    double x = 0.0;
    double y = 0.0;

    if (transformarCoordenadas(
            nodo.location().lon(),
            nodo.location().lat(),
            x,
            y)) {

        nodos.emplace(
            nodo.id(),
            Coordenada{x, y}
        );
    }
}

// ============================================
// LECTOR DE ARISTAS
// ============================================

LectorAristasCarretera::LectorAristasCarretera(
    const std::unordered_map<int64_t, Coordenada>& coordenadas,
    Grafo& destino)
    : nodos(coordenadas), grafo(destino)
{
}

void LectorAristasCarretera::way(
    const osmium::Way& way)
{
    if (!esCarreteraSeleccionada(way)) {
        return;
    }

    const char* oneway = way.tags()["oneway"];
    const char* junction = way.tags()["junction"];

    bool sentidoUnico = false;
    bool sentidoInverso = false;

    if (oneway != nullptr) {

        std::string valor = oneway;

        sentidoUnico =
            valor == "yes" ||
            valor == "1" ||
            valor == "true";

        sentidoInverso = valor == "-1";

    } else if (junction != nullptr &&
               std::string(junction) == "roundabout") {

        sentidoUnico = true;
    }

    const auto& referencias = way.nodes();

    if (referencias.size() < 2) {
        return;
    }

    for (size_t i = 0; i + 1 < referencias.size(); i++) {

        int64_t origen = referencias[i].ref();
        int64_t destino = referencias[i + 1].ref();

        auto itOrigen = nodos.find(origen);
        auto itDestino = nodos.find(destino);

        if (itOrigen == nodos.end() ||
            itDestino == nodos.end()) {

            omitidos++;
            continue;
        }

        double dx =
            itDestino->second.x - itOrigen->second.x;

        double dy =
            itDestino->second.y - itOrigen->second.y;

        double distancia = std::hypot(dx, dy);

        if (distancia <= 0.0) {
            omitidos++;
            continue;
        }

        if (sentidoInverso) {

            grafo.adyacencias[destino].push_back(
                {origen, distancia}
            );

        } else {

            grafo.adyacencias[origen].push_back(
                {destino, distancia}
            );
        }

        if (!sentidoUnico && !sentidoInverso) {

            grafo.adyacencias[destino].push_back(
                {origen, distancia}
            );
        }

        segmentos++;
    }
}

// ============================================
// LIMITES DEL GRAFO
// ============================================

bool calcularLimitesGrafo(
    const Grafo& grafo,
    double& minX,
    double& minY,
    double& maxX,
    double& maxY)
{
    if (grafo.nodos.empty()) {
        return false;
    }

    minX = std::numeric_limits<double>::infinity();
    minY = std::numeric_limits<double>::infinity();

    maxX = -std::numeric_limits<double>::infinity();
    maxY = -std::numeric_limits<double>::infinity();

    for (const auto& par : grafo.nodos) {

        minX = std::min(minX, par.second.x);
        minY = std::min(minY, par.second.y);

        maxX = std::max(maxX, par.second.x);
        maxY = std::max(maxY, par.second.y);
    }

    return true;
}

// ============================================
// BUSQUEDA DE NODOS CERCANOS
// ============================================

int64_t buscarNodoMasCercano(
    const Grafo& grafo,
    double x,
    double y)
{
    int64_t cercano = -1;

    double menor =
        std::numeric_limits<double>::infinity();

    for (const auto& par : grafo.nodos) {

        double distancia = std::hypot(
            par.second.x - x,
            par.second.y - y
        );

        if (distancia < menor) {
            menor = distancia;
            cercano = par.first;
        }
    }

    return cercano;
}
