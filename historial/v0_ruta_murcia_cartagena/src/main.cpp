
#include <iostream>
#include <string>
#include <cstdint>
#include <limits>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <utility>
#include <exception>

#include <osmium/io/any_input.hpp>
#include <osmium/io/reader.hpp>
#include <osmium/visitor.hpp>

#include <gdal/gdal.h>

#include "estructuras.h"
#include "localidades.h"
#include "carreteras.h"
#include "algoritmos.h"
#include "inundabilidad.h"
#include "resultados.h"

using namespace std;

int main(int argc, char* argv[])
{
    (void)argc;
    (void)argv;

    try
    {
        GDALAllRegister();

        cout << "============================================\n";
        cout << " ANALISIS Y OPTIMIZACION DE RUTAS - MURCIA\n";
        cout << "============================================\n\n";

        // ----------------------------------------------------
        // 1. Seleccionar escenario
        // ----------------------------------------------------

        cout << "Selecciona el escenario de inundabilidad:\n";
        cout << "1. Q10  - 10 anos\n";
        cout << "2. Q50  - 50 anos\n";
        cout << "3. Q100 - 100 anos\n";
        cout << "4. Q500 - 500 anos\n";
        cout << "\nOpcion: ";

        int opcion;

        if (!(cin >> opcion) || opcion < 1 || opcion > 4)
        {
            cerr << "Opcion no valida.\n";
            return 1;
        }

        string nombreEscenario;
        string rutaInundabilidad;

        switch (opcion)
        {
            case 1:
                nombreEscenario = "Q10";
                rutaInundabilidad =
                    "datasets/inundabilidad/laminasPB-q10/"
                    "Q10_3Ciclo_PB_20260727.shp";
                break;

            case 2:
                nombreEscenario = "Q50";
                rutaInundabilidad =
                    "datasets/inundabilidad/laminas-q50/"
                    "LAMINAS_Q50_ALTA_20260727.shp";
                break;

            case 3:
                nombreEscenario = "Q100";
                rutaInundabilidad =
                    "datasets/inundabilidad/laminasPB-q100/"
                    "Q100_3Ciclo_PB_20260727.shp";
                break;

            case 4:
                nombreEscenario = "Q500";
                rutaInundabilidad =
                    "datasets/inundabilidad/laminasPB-q500/"
                    "Q500_3Ciclo_PB_20260727.shp";
                break;
        }

        const string rutaOSM =
            "datasets/murcia-261217.osm.pbf";

        cout << "\nEscenario seleccionado: "
             << nombreEscenario << '\n';

        // ----------------------------------------------------
        // 2. Primera pasada OSM: contar elementos
        // ----------------------------------------------------

        cout << "\n[1/4] Analizando archivo OSM...\n";

        ContadorOSM contadorOSM;

        {
            osmium::io::File archivo(rutaOSM);

            osmium::io::Reader reader(
                archivo,
                osmium::osm_entity_bits::all
            );

            osmium::apply(reader, contadorOSM);
            reader.close();
        }

        cout << "Nodos OSM: "
             << contadorOSM.nodos << '\n';

        cout << "Vias OSM: "
             << contadorOSM.vias << '\n';

        cout << "Relaciones OSM: "
             << contadorOSM.relaciones << '\n';

        cout << "Carreteras seleccionadas: "
             << contadorOSM.carreteras << '\n';

        // ----------------------------------------------------
        // 3. Segunda pasada: contar usos de nodos
        // ----------------------------------------------------

        cout << "\n[2/4] Identificando nodos de carretera...\n";

        ContadorNodosCarretera contadorNodos;

        {
            osmium::io::File archivo(rutaOSM);

            osmium::io::Reader reader(
                archivo,
                osmium::osm_entity_bits::way
            );

            osmium::apply(reader, contadorNodos);
            reader.close();
        }

        cout << "Nodos de carretera identificados: "
             << contadorNodos.usos.size() << '\n';

        // ----------------------------------------------------
        // 4. Tercera pasada: cargar coordenadas
        // ----------------------------------------------------

        cout << "\n[3/4] Cargando coordenadas de nodos...\n";

        Grafo grafo;

        {
            osmium::io::File archivo(rutaOSM);

            osmium::io::Reader reader(
                archivo,
                osmium::osm_entity_bits::node
            );

            LectorNodosCarretera lector(
                contadorNodos.usos
            );

            osmium::apply(reader, lector);
            reader.close();

            grafo.nodos = std::move(lector.nodos);
        }

        cout << "Nodos almacenados: "
             << grafo.nodos.size() << '\n';

        // ----------------------------------------------------
        // 5. Cuarta pasada: construir aristas
        // ----------------------------------------------------

        cout << "\n[4/4] Construyendo la red de carreteras...\n";

        LectorAristasCarretera lectorAristas(
            grafo.nodos,
            grafo
        );

        {
            osmium::io::File archivo(rutaOSM);

            osmium::io::Reader reader(
                archivo,
                osmium::osm_entity_bits::way
            );

            osmium::apply(reader, lectorAristas);
            reader.close();
        }

        cout << "Nodos con conexiones: "
             << grafo.adyacencias.size() << '\n';

        cout << "Segmentos creados: "
             << lectorAristas.segmentos << '\n';

        cout << "Segmentos omitidos: "
             << lectorAristas.omitidos << '\n';

        if (grafo.nodos.empty() ||
            grafo.adyacencias.empty())
        {
            cerr << "Error: el grafo esta vacio.\n";
            return 1;
        }

        // ----------------------------------------------------
        // 6. Cargar capa de inundabilidad
        // ----------------------------------------------------

        cout << "\nCargando capa "
             << nombreEscenario << "...\n";

        CapaInundabilidad capa;
        capa.nombre = nombreEscenario;

        if (!cargarCapaInundabilidad(
                rutaInundabilidad,
                grafo,
                capa))
        {
            cerr << "Error cargando la capa de inundabilidad.\n";
            return 1;
        }

        // ----------------------------------------------------
        // 7. Analizar intersecciones
        // ----------------------------------------------------

        cout << "\nAnalizando tramos afectados...\n";

        auto inicioAnalisis =
            chrono::high_resolution_clock::now();

        ResultadoInundabilidad resultadoInundabilidad;

        analizarInundabilidad(
            grafo,
            capa,
            resultadoInundabilidad
        );

        auto finAnalisis =
            chrono::high_resolution_clock::now();

        double tiempoAnalisis =
            chrono::duration<double, milli>(
                finAnalisis - inicioAnalisis
            ).count();

        cout << "\nTiempo de analisis espacial: "
             << tiempoAnalisis << " ms\n";

        // Liberar los polígonos una vez terminado el análisis.
        capa.poligonos.clear();
        capa.poligonos.shrink_to_fit();

        // ----------------------------------------------------
        // 8. Seleccionar localidades de origen y destino
        // ----------------------------------------------------

        string nombreOrigen;
        string nombreDestino;

        Coordenada origen;
        Coordenada destino;

        cin.ignore(
            numeric_limits<streamsize>::max(),
            '\n'
        );

        cout << "\nIntroduzca la localidad de origen: ";
        getline(cin, nombreOrigen);

        cout << "Introduzca la localidad de destino: ";
        getline(cin, nombreDestino);

        if (!obtenerCoordenadasLocalidad(
                nombreOrigen,
                origen))
        {
            cerr << "Error: localidad de origen no reconocida.\n";
            return 1;
        }

        if (!obtenerCoordenadasLocalidad(
                nombreDestino,
                destino))
        {
            cerr << "Error: localidad de destino no reconocida.\n";
            return 1;
        }

        // Transformar coordenadas a EPSG:25830.

        double xOrigen, yOrigen;
        double xDestino, yDestino;

        if (!transformarCoordenadas(
                origen.x,
                origen.y,
                xOrigen,
                yOrigen))
        {
            cerr << "Error transformando coordenadas de origen.\n";
            return 1;
        }

        if (!transformarCoordenadas(
                destino.x,
                destino.y,
                xDestino,
                yDestino))
        {
            cerr << "Error transformando coordenadas de destino.\n";
            return 1;
        }

        origen = {xOrigen, yOrigen};
        destino = {xDestino, yDestino};

        cout << "\nOrigen: " << nombreOrigen << '\n';
        cout << "Destino: " << nombreDestino << '\n';

        // Buscar los nodos más cercanos.

        int64_t nodoOrigen = buscarNodoMasCercano(
            grafo,
            origen.x,
            origen.y
        );

        int64_t nodoDestino = buscarNodoMasCercano(
            grafo,
            destino.x,
            destino.y
        );

        if (nodoOrigen == -1 || nodoDestino == -1)
        {
            cerr << "No se encontraron nodos para la ruta.\n";
            return 1;
        }

        // ----------------------------------------------------
        // 9. Dijkstra normal
        // ----------------------------------------------------

        auto t1 = chrono::high_resolution_clock::now();

        ResultadoRuta dijkstraNormal =
            calcularRuta(
                grafo,
                nodoOrigen,
                nodoDestino,
                false
            );

        auto t2 = chrono::high_resolution_clock::now();

        double tiempoDijkstraNormal =
            chrono::duration<double, milli>(
                t2 - t1
            ).count();

        // ----------------------------------------------------
        // 10. A* normal
        // ----------------------------------------------------

        auto t3 = chrono::high_resolution_clock::now();

        ResultadoRuta aStarNormal =
            calcularRuta(
                grafo,
                nodoOrigen,
                nodoDestino,
                true
            );

        auto t4 = chrono::high_resolution_clock::now();

        double tiempoAStarNormal =
            chrono::duration<double, milli>(
                t4 - t3
            ).count();

        // ----------------------------------------------------
        // 11. Dijkstra optimizado
        // ----------------------------------------------------

        auto t5 = chrono::high_resolution_clock::now();

        ResultadoRuta dijkstraOptimizada =
            calcularRuta(
                grafo,
                nodoOrigen,
                nodoDestino,
                false,
                &resultadoInundabilidad
            );

        auto t6 = chrono::high_resolution_clock::now();

        double tiempoDijkstraOptimizada =
            chrono::duration<double, milli>(
                t6 - t5
            ).count();

        // ----------------------------------------------------
        // 12. A* optimizado
        // ----------------------------------------------------

        auto t7 = chrono::high_resolution_clock::now();

        ResultadoRuta aStarOptimizada =
            calcularRuta(
                grafo,
                nodoOrigen,
                nodoDestino,
                true,
                &resultadoInundabilidad
            );

        auto t8 = chrono::high_resolution_clock::now();

        double tiempoAStarOptimizada =
            chrono::duration<double, milli>(
                t8 - t7
            ).count();

        // ----------------------------------------------------
        // 13. Mostrar resultados normales
        // ----------------------------------------------------

        cout << "\n============================================\n";
        cout << " RUTAS SIN RESTRICCIONES DE INUNDABILIDAD\n";
        cout << "============================================\n";

        imprimirResultadoRuta(
            "Dijkstra normal",
            dijkstraNormal,
            tiempoDijkstraNormal
        );

        imprimirResultadoRuta(
            "A* normal",
            aStarNormal,
            tiempoAStarNormal
        );

        // ----------------------------------------------------
        // 14. Mostrar resultados optimizados
        // ----------------------------------------------------

        cout << "\n============================================\n";
        cout << " RUTAS CON PRIORIDAD DE MINIMIZAR "
             << "LA LONGITUD AFECTADA\n";
        cout << "============================================\n";

        imprimirResultadoRuta(
            "Dijkstra optimizado",
            dijkstraOptimizada,
            tiempoDijkstraOptimizada
        );

        imprimirResultadoRuta(
            "A* optimizado",
            aStarOptimizada,
            tiempoAStarOptimizada
        );

        // ----------------------------------------------------
        // 15. Información sobre inundabilidad de las rutas
        // ----------------------------------------------------

        if (dijkstraOptimizada.encontrada)
        {
            size_t afectados = contarTramosAfectados(
                dijkstraOptimizada,
                resultadoInundabilidad
            );

            cout << "\nDijkstra - Analisis de inundabilidad:\n";

            if (afectados == 0)
            {
                cout << "La ruta no contiene tramos afectados "
                     << "por inundabilidad.\n";
            }
            else
            {
                cout << "La ruta contiene tramos afectados "
                     << "por inundabilidad.\n";

                cout << "Se ha priorizado minimizar la longitud "
                     << "de los tramos afectados.\n";
            }

            cout << "Tramos afectados: "
                 << afectados << '\n';

            double kmAfectados = calcularDistanciaAfectada(
                grafo,
                dijkstraOptimizada,
                resultadoInundabilidad
            );

            cout << "Longitud total de tramos afectados: "
                 << kmAfectados / 1000.0
                 << " km\n";
        }

        if (aStarOptimizada.encontrada)
        {
            size_t afectados = contarTramosAfectados(
                aStarOptimizada,
                resultadoInundabilidad
            );

            cout << "\nA* - Analisis de inundabilidad:\n";

            if (afectados == 0)
            {
                cout << "La ruta no contiene tramos afectados "
                     << "por inundabilidad.\n";
            }
            else
            {
                cout << "La ruta contiene tramos afectados "
                     << "por inundabilidad.\n";

                cout << "Se ha priorizado minimizar la longitud "
                     << "de los tramos afectados.\n";
            }

            cout << "Tramos afectados: "
                 << afectados << '\n';

            double kmAfectados = calcularDistanciaAfectada(
                grafo,
                aStarOptimizada,
                resultadoInundabilidad
            );

            cout << "Longitud total de tramos afectados: "
                 << kmAfectados / 1000.0
                 << " km\n";
        }

        // ----------------------------------------------------
        // 16. Comparación de distancias
        // ----------------------------------------------------

        cout << "\n============================================\n";
        cout << " COMPARACION DE RESULTADOS\n";
        cout << "============================================\n";

        cout << "Escenario: "
             << nombreEscenario << '\n';

        cout << "Segmentos afectados en la red: "
             << resultadoInundabilidad.aristasAfectadas.size()
             << '\n';

        if (dijkstraNormal.encontrada &&
            dijkstraOptimizada.encontrada)
        {
            double diferencia =
                dijkstraOptimizada.distancia -
                dijkstraNormal.distancia;

            double porcentaje = 0.0;

            if (dijkstraNormal.distancia > 0.0)
            {
                porcentaje =
                    diferencia /
                    dijkstraNormal.distancia * 100.0;
            }

            cout << fixed << setprecision(3);

            cout << "\nDistancia de la ruta normal: "
                 << dijkstraNormal.distancia / 1000.0
                 << " km\n";

            cout << "Distancia de la ruta optimizada: "
                 << dijkstraOptimizada.distancia / 1000.0
                 << " km\n";

            cout << "Diferencia: "
                 << diferencia / 1000.0
                 << " km\n";

            cout << "Aumento porcentual: "
                 << porcentaje << " %\n";
        }
        else
        {
            cout << "\nNo se puede realizar la comparacion "
                 << "de distancias porque falta alguna ruta.\n";
        }

        // ----------------------------------------------------
        // 17. Comparación de nodos explorados
        // ----------------------------------------------------

        if (dijkstraNormal.encontrada &&
            dijkstraOptimizada.encontrada &&
            dijkstraNormal.nodosExplorados > 0)
        {
            double variacion =
                (
                    static_cast<double>(
                        dijkstraOptimizada.nodosExplorados
                    ) -
                    static_cast<double>(
                        dijkstraNormal.nodosExplorados
                    )
                ) /
                static_cast<double>(
                    dijkstraNormal.nodosExplorados
                ) * 100.0;

            cout << "\nNodos explorados por Dijkstra normal: "
                 << dijkstraNormal.nodosExplorados << '\n';

            cout << "Nodos explorados por Dijkstra optimizado: "
                 << dijkstraOptimizada.nodosExplorados << '\n';

            cout << "Variacion de nodos explorados: "
                 << variacion << " %\n";
        }

        // ----------------------------------------------------
        // 18. Tiempos de ejecución
        // ----------------------------------------------------

        cout << "\nTiempos de ejecucion:\n";

        cout << "Dijkstra normal: "
             << tiempoDijkstraNormal << " ms\n";

        cout << "A* normal: "
             << tiempoAStarNormal << " ms\n";

        cout << "Dijkstra optimizado: "
             << tiempoDijkstraOptimizada << " ms\n";

        cout << "A* optimizado: "
             << tiempoAStarOptimizada << " ms\n";

        cout << "Analisis espacial: "
             << tiempoAnalisis << " ms\n";

        cout << "\n============================================\n";
        cout << " PROCESO FINALIZADO\n";
        cout << "============================================\n";

        return 0;
    }
    catch (const std::exception& e)
    {
        cerr << "\nError: " << e.what() << '\n';
        return 1;
    }
    catch (...)
    {
        cerr << "\nError desconocido durante la ejecucion.\n";
        return 1;
    }
}
