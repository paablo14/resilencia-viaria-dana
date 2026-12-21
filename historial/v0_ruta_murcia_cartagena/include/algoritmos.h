
#ifndef ALGORITMOS_H
#define ALGORITMOS_H

#include "estructuras.h"

// Heurística utilizada por A*
double heuristica(
    const Grafo& grafo,
    int64_t actual,
    int64_t destino
);

// Cálculo de rutas mediante Dijkstra o A*
ResultadoRuta calcularRuta(
    const Grafo& grafo,
    int64_t origen,
    int64_t destino,
    bool usarAStar,
    const ResultadoInundabilidad* inundabilidad = nullptr
);

#endif
