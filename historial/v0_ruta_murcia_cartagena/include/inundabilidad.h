
#ifndef INUNDABILIDAD_H
#define INUNDABILIDAD_H

#include "estructuras.h"

#include <string>

// Identificación física de una arista
ParAristas claveFisica(int64_t a, int64_t b);

// Comprobar si una arista está afectada
bool aristaInundada(
    const ResultadoInundabilidad& resultado,
    int64_t origen,
    int64_t destino
);

// Cargar la capa de inundabilidad
bool cargarCapaInundabilidad(
    const std::string& rutaArchivo,
    const Grafo& grafo,
    CapaInundabilidad& capa
);

// Analizar las intersecciones entre carreteras y polígonos
void analizarInundabilidad(
    const Grafo& grafo,
    const CapaInundabilidad& capa,
    ResultadoInundabilidad& resultado
);

#endif
