
#include "algoritmos.h"
#include "inundabilidad.h"

#include <queue>
#include <vector>
#include <unordered_map>
#include <limits>
#include <cmath>
#include <algorithm>
#include <cstdint>

// ============================================
// HEURISTICA A*
// ============================================

double heuristica(
    const Grafo& grafo,
    int64_t actual,
    int64_t destino)
{
    const Coordenada& a = grafo.nodos.at(actual);
    const Coordenada& b = grafo.nodos.at(destino);

    return std::hypot(
        b.x - a.x,
        b.y - a.y
    );
}

// ============================================
// DIJKSTRA Y A*
// ============================================

ResultadoRuta calcularRuta(
    const Grafo& grafo,
    int64_t origen,
    int64_t destino,
    bool usarAStar,
    const ResultadoInundabilidad* inundabilidad)
{
    ResultadoRuta resultado;

    if (grafo.nodos.find(origen) == grafo.nodos.end() ||
        grafo.nodos.find(destino) == grafo.nodos.end()) {
        return resultado;
    }

    struct Coste {
        double distanciaAfectada;
        double distanciaTotal;
    };

    struct Estado {
        double prioridadAfectada;
        double prioridadDistancia;

        double distanciaAfectada;
        double distanciaTotal;

        int64_t nodo;
    };

    struct CompararEstado {
        bool operator()(
            const Estado& a,
            const Estado& b) const {

            if (a.prioridadAfectada != b.prioridadAfectada) {
                return a.prioridadAfectada >
                       b.prioridadAfectada;
            }

            return a.prioridadDistancia >
                   b.prioridadDistancia;
        }
    };

    std::priority_queue<
        Estado,
        std::vector<Estado>,
        CompararEstado
    > cola;

    std::unordered_map<int64_t, Coste> mejoresCostes;
    std::unordered_map<int64_t, int64_t> anteriores;

    mejoresCostes[origen] = {0.0, 0.0};

    double hInicial = usarAStar
        ? heuristica(grafo, origen, destino)
        : 0.0;

    cola.push({
        0.0,
        hInicial,
        0.0,
        0.0,
        origen
    });

    while (!cola.empty()) {

        Estado actual = cola.top();
        cola.pop();

        auto itCoste = mejoresCostes.find(actual.nodo);

        if (itCoste == mejoresCostes.end()) {
            continue;
        }

        const Coste& mejor = itCoste->second;

        // Descartar estados obsoletos.

        if (actual.distanciaAfectada != mejor.distanciaAfectada ||
            actual.distanciaTotal != mejor.distanciaTotal) {
            continue;
        }

        resultado.nodosExplorados++;

        if (actual.nodo == destino) {
            break;
        }

        auto it = grafo.adyacencias.find(actual.nodo);

        if (it == grafo.adyacencias.end()) {
            continue;
        }

        for (const Arista& arista : it->second) {

            bool afectada = false;

            if (inundabilidad != nullptr) {
                afectada = aristaInundada(
                    *inundabilidad,
                    actual.nodo,
                    arista.destino
                );
            }

            double nuevaDistanciaAfectada =
                actual.distanciaAfectada;

            if (afectada) {
                nuevaDistanciaAfectada += arista.distancia;
            }

            double nuevaDistanciaTotal =
                actual.distanciaTotal + arista.distancia;

            auto encontrado =
                mejoresCostes.find(arista.destino);

            bool mejora = false;

            if (encontrado == mejoresCostes.end()) {

                mejora = true;

            } else if (
                nuevaDistanciaAfectada <
                encontrado->second.distanciaAfectada) {

                mejora = true;

            } else if (
                nuevaDistanciaAfectada ==
                    encontrado->second.distanciaAfectada &&
                nuevaDistanciaTotal <
                    encontrado->second.distanciaTotal) {

                mejora = true;
            }

            if (mejora) {

                mejoresCostes[arista.destino] = {
                    nuevaDistanciaAfectada,
                    nuevaDistanciaTotal
                };

                anteriores[arista.destino] = actual.nodo;

                double h = usarAStar
                    ? heuristica(
                        grafo,
                        arista.destino,
                        destino
                    )
                    : 0.0;

                cola.push({
                    nuevaDistanciaAfectada,
                    nuevaDistanciaTotal + h,
                    nuevaDistanciaAfectada,
                    nuevaDistanciaTotal,
                    arista.destino
                });
            }
        }
    }

    auto itDestino = mejoresCostes.find(destino);

    if (itDestino == mejoresCostes.end()) {
        return resultado;
    }

    resultado.distancia =
        itDestino->second.distanciaTotal;

    resultado.encontrada = true;

    int64_t actual = destino;

    while (actual != origen) {

        resultado.recorrido.push_back(actual);

        auto it = anteriores.find(actual);

        if (it == anteriores.end()) {
            resultado.recorrido.clear();
            resultado.encontrada = false;
            return resultado;
        }

        actual = it->second;
    }

    resultado.recorrido.push_back(origen);

    std::reverse(
        resultado.recorrido.begin(),
        resultado.recorrido.end()
    );

    return resultado;
}
