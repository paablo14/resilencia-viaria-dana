#include "localidades.h"

#include <unordered_map>
#include <algorithm>
#include <cctype>

#include <gdal/ogr_spatialref.h>

// ============================================
// COORDENADAS DE LOCALIDADES
// ============================================

bool obtenerCoordenadasLocalidad(
    const std::string& localidad,
    Coordenada& coordenada)
{
    static const std::unordered_map<
        std::string,
        Coordenada
    > localidades = {
        {"murcia", {-1.1307, 37.9922}},
        {"cartagena", {-0.9810, 37.6057}},
        {"lorca", {-1.7017, 37.6712}},
        {"aguilas", {-1.5820, 37.4063}},
        {"molina de segura", {-1.2100, 38.0540}},
        {"yecla", {-1.1167, 38.6133}},
        {"jumilla", {-1.3250, 38.4792}},
        {"caravaca de la cruz", {-1.8635, 38.1056}},
        {"totana", {-1.5020, 37.7688}},
        {"mazarron", {-1.3400, 37.5980}}
    };

    std::string nombre = localidad;

    std::transform(
        nombre.begin(),
        nombre.end(),
        nombre.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        }
    );

    auto it = localidades.find(nombre);

    if (it == localidades.end()) {
        return false;
    }

    coordenada = it->second;

    return true;
}

// ============================================
// TRANSFORMACION DE COORDENADAS
// ============================================

bool transformarCoordenadas(
    double longitud,
    double latitud,
    double& x,
    double& y)
{
    OGRSpatialReference origen;
    OGRSpatialReference destino;

    origen.SetAxisMappingStrategy(
        OAMS_TRADITIONAL_GIS_ORDER
    );

    destino.SetAxisMappingStrategy(
        OAMS_TRADITIONAL_GIS_ORDER
    );

    if (origen.importFromEPSG(4326) != OGRERR_NONE ||
        destino.importFromEPSG(25830) != OGRERR_NONE) {
        return false;
    }

    OGRCoordinateTransformation* transformacion =
        OGRCreateCoordinateTransformation(
            &origen,
            &destino
        );

    if (transformacion == nullptr) {
        return false;
    }

    x = longitud;
    y = latitud;

    bool correcto =
        transformacion->Transform(1, &x, &y) != 0;

    OCTDestroyCoordinateTransformation(transformacion);

    return correcto;
}
