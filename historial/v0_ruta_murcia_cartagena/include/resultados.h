#ifndef RESULTADOS_H
#define RESULTADOS_H

#include "estructuras.h"

#include <cstdint>
#include <string>

void imprimirResultadoRuta(
    const std::string& nombre,
    const ResultadoRuta& resultado,
    double tiempoMs
);

std::size_t contarTramosAfectados(
    const ResultadoRuta& ruta,
    const ResultadoInundabilidad& inundabilidad
);

double calcularDistanciaAfectada(
    const Grafo& grafo,
    const ResultadoRuta& ruta,
    const ResultadoInundabilidad& inundabilidad
);

#endif
