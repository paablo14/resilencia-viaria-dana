#ifndef LOCALIDADES_H
#define LOCALIDADES_H

#include <string>
#include "estructuras.h"

bool obtenerCoordenadasLocalidad(
    const std::string& localidad,
    Coordenada& coordenada
);

bool transformarCoordenadas(
    double longitud,
    double latitud,
    double& x,
    double& y
);

#endif
