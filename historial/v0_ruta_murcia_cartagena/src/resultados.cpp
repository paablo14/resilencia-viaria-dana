#include "resultados.h"
#include "inundabilidad.h"

#include <iostream>
#include <iomanip>
#include <cstdint>

// ============================================================
// IMPRIMIR RESULTADO DE UNA RUTA
// ============================================================

void imprimirResultadoRuta(
    const std::string& nombre,
    const ResultadoRuta& resultado,
    double tiempoMs)
{
    std::cout << "\n" << nombre << '\n';
    std::cout << "----------------------------------------\n";

    if (!resultado.encontrada)
    {
        std::cout << "No se ha encontrado ninguna ruta.\n";
        std::cout << "Tiempo: " << tiempoMs << " ms\n";
        return;
    }

    std::cout << std::fixed << std::setprecision(3);

    std::cout << "Distancia: "
              << resultado.distancia / 1000.0
              << " km\n";

    std::cout << "Nodos del recorrido: "
              << resultado.recorrido.size() << '\n';

    std::cout << "Nodos explorados: "
              << resultado.nodosExplorados << '\n';

    std::cout << "Tiempo: "
              << tiempoMs << " ms\n";
}


// ============================================================
// CONTAR TRAMOS INUNDADOS DE UNA RUTA
// ============================================================

std::size_t contarTramosAfectados(
    const ResultadoRuta& ruta,
    const ResultadoInundabilidad& inundabilidad)
{
    std::size_t afectados = 0;

    if (!ruta.encontrada || ruta.recorrido.size() < 2) {
        return 0;
    }

    for (
        std::size_t i = 0;
        i + 1 < ruta.recorrido.size();
        ++i
    ) {

        if (aristaInundada(
                inundabilidad,
                ruta.recorrido[i],
                ruta.recorrido[i + 1])) {

            ++afectados;
        }
    }

    return afectados;
}


// ============================================================
// CALCULAR LONGITUD DE LOS TRAMOS AFECTADOS
// ============================================================

double calcularDistanciaAfectada(
    const Grafo& grafo,
    const ResultadoRuta& ruta,
    const ResultadoInundabilidad& inundabilidad)
{
    double distancia = 0.0;

    if (!ruta.encontrada || ruta.recorrido.size() < 2) {
        return 0.0;
    }

    for (
        std::size_t i = 0;
        i + 1 < ruta.recorrido.size();
        ++i
    ) {

        std::int64_t origen = ruta.recorrido[i];
        std::int64_t destino = ruta.recorrido[i + 1];

        if (!aristaInundada(inundabilidad, origen, destino)) {
            continue;
        }

        auto it = grafo.adyacencias.find(origen);

        if (it == grafo.adyacencias.end()) {
            continue;
        }

        for (const Arista& arista : it->second) {

            if (arista.destino == destino) {
                distancia += arista.distancia;
                break;
            }
        }
    }

    return distancia;
}
