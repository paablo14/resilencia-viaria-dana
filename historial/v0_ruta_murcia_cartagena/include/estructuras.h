#ifndef ESTRUCTURAS_H
#define ESTRUCTURAS_H

#include <cstdint>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <limits>
#include <string>
#include <memory>
#include <algorithm>
#include <functional>

#include <gdal/ogr_geometry.h>

// Coordenadas proyectadas
struct Coordenada {
    double x = 0.0;
    double y = 0.0;
};

// Segmento de carretera
struct Arista {
    int64_t destino;
    double distancia;
};

// Grafo de carreteras
struct Grafo {
    std::unordered_map<int64_t, Coordenada> nodos;
    std::unordered_map<int64_t, std::vector<Arista>> adyacencias;
};

// Resultado de una ruta
struct ResultadoRuta {
    double distancia =
        std::numeric_limits<double>::infinity();

    std::vector<int64_t> recorrido;
    bool encontrada = false;
    uint64_t nodosExplorados = 0;
};

// Identificación de segmentos físicos
struct ParAristas {
    int64_t origen;
    int64_t destino;

    bool operator==(const ParAristas& otro) const {
        return origen == otro.origen &&
               destino == otro.destino;
    }
};

// Función hash para los segmentos
struct HashParAristas {
    size_t operator()(const ParAristas& par) const {
        size_t h1 = std::hash<int64_t>{}(par.origen);
        size_t h2 = std::hash<int64_t>{}(par.destino);

        return h1 ^ (h2 << 1);
    }
};

// Capa de inundabilidad
struct CapaInundabilidad {
    std::string nombre;
    std::vector<std::unique_ptr<OGRGeometry>> poligonos;
};

// Resultado del análisis de inundabilidad
struct ResultadoInundabilidad {
    std::string nombre;

    std::unordered_set<
        ParAristas,
        HashParAristas
    > aristasAfectadas;
};

#endif
