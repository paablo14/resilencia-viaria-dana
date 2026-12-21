
#include "inundabilidad.h"
#include "carreteras.h"

#include <gdal/gdal.h>
#include <gdal/ogrsf_frmts.h>
#include <gdal/ogr_geometry.h>

#include <boost/geometry.hpp>
#include <boost/geometry/index/rtree.hpp>

#include <iostream>
#include <vector>
#include <unordered_set>
#include <iterator>
#include <algorithm>
#include <cstdint>
#include <utility>

namespace bg = boost::geometry;
namespace bgi = boost::geometry::index;


// ------------------------------------------------------------
// 1. Identificar un segmento físico independientemente
//    del sentido de recorrido.
// ------------------------------------------------------------

ParAristas claveFisica(int64_t a, int64_t b)
{
    if (a < b)
        return {a, b};

    return {b, a};
}


// ------------------------------------------------------------
// 2. Comprobar si una arista está afectada.
// ------------------------------------------------------------

bool aristaInundada(
    const ResultadoInundabilidad& resultado,
    int64_t origen,
    int64_t destino)
{
    return resultado.aristasAfectadas.count(
        claveFisica(origen, destino)
    ) > 0;
}


// ------------------------------------------------------------
// 3. Cargar polígonos de inundabilidad.
//    Se utiliza un filtro espacial para limitar la lectura
//    a la extensión geográfica del grafo.
// ------------------------------------------------------------

bool cargarCapaInundabilidad(
    const std::string& rutaArchivo,
    const Grafo& grafo,
    CapaInundabilidad& capa)
{
    GDALDataset* dataset =
        static_cast<GDALDataset*>(
            GDALOpenEx(
                rutaArchivo.c_str(),
                GDAL_OF_VECTOR | GDAL_OF_READONLY,
                nullptr,
                nullptr,
                nullptr
            )
        );

    if (!dataset)
    {
        std::cerr << "Error al abrir: "
                  << rutaArchivo << '\n';

        return false;
    }

    OGRLayer* capaOGR = dataset->GetLayer(0);

    if (!capaOGR)
    {
        std::cerr
            << "El archivo no contiene una capa valida.\n";

        GDALClose(dataset);
        return false;
    }

    double minX, minY, maxX, maxY;

    if (!calcularLimitesGrafo(
            grafo,
            minX,
            minY,
            maxX,
            maxY))
    {
        std::cerr
            << "No se pudieron calcular los limites del grafo.\n";

        GDALClose(dataset);
        return false;
    }

    // Limitar la lectura a la extensión del grafo.
    capaOGR->SetSpatialFilterRect(
        minX,
        minY,
        maxX,
        maxY
    );

    capaOGR->ResetReading();

    capa.poligonos.clear();

    OGRFeature* feature = nullptr;

    while ((feature = capaOGR->GetNextFeature()) != nullptr)
    {
        OGRGeometry* geometria =
            feature->GetGeometryRef();

        if (geometria && !geometria->IsEmpty())
        {
            OGRGeometry* copia = geometria->clone();

            if (copia)
            {
                capa.poligonos.emplace_back(copia);
            }
        }

        OGRFeature::DestroyFeature(feature);
    }

    // Eliminar el filtro espacial antes de cerrar.
    capaOGR->SetSpatialFilter(nullptr);

    GDALClose(dataset);

    std::cout << "Poligonos cargados: "
              << capa.poligonos.size() << '\n';

    return true;
}


// ------------------------------------------------------------
// 4. Analizar las intersecciones entre los segmentos de la
//    red de carreteras y los polígonos de inundabilidad.
//
//    Se construye un R-tree de segmentos físicos únicos.
//    Después se consultan los candidatos de cada polígono
//    y se comprueba la intersección geométrica exacta.
// ------------------------------------------------------------

void analizarInundabilidad(
    const Grafo& grafo,
    const CapaInundabilidad& capa,
    ResultadoInundabilidad& resultado)
{
    using Punto =
        bg::model::point<double, 2, bg::cs::cartesian>;

    using Caja =
        bg::model::box<Punto>;

    using ValorRTree =
        std::pair<Caja, std::size_t>;

    resultado.nombre = capa.nombre;
    resultado.aristasAfectadas.clear();

    // --------------------------------------------------------
    // 4.1. Construir el conjunto de segmentos físicos únicos.
    // --------------------------------------------------------

    std::vector<ParAristas> segmentos;

    std::vector<ValorRTree> valores;

    std::unordered_set<
        ParAristas,
        HashParAristas
    > registrados;

    segmentos.reserve(700000);
    valores.reserve(700000);
    registrados.reserve(700000);

    for (const auto& entrada : grafo.adyacencias)
    {
        int64_t origen = entrada.first;

        for (const Arista& arista : entrada.second)
        {
            int64_t destino = arista.destino;

            if (origen == destino)
                continue;

            ParAristas clave =
                claveFisica(origen, destino);

            // Evitar duplicados por sentidos de circulación.
            if (!registrados.insert(clave).second)
                continue;

            auto itOrigen = grafo.nodos.find(origen);
            auto itDestino = grafo.nodos.find(destino);

            if (itOrigen == grafo.nodos.end() ||
                itDestino == grafo.nodos.end())
            {
                continue;
            }

            const Coordenada& a = itOrigen->second;
            const Coordenada& b = itDestino->second;

            double minX = std::min(a.x, b.x);
            double minY = std::min(a.y, b.y);

            double maxX = std::max(a.x, b.x);
            double maxY = std::max(a.y, b.y);

            Caja caja(
                Punto(minX, minY),
                Punto(maxX, maxY)
            );

            valores.emplace_back(
                caja,
                segmentos.size()
            );

            segmentos.push_back(clave);
        }
    }

    std::cout << "Segmentos fisicos unicos: "
              << segmentos.size() << '\n';

    // --------------------------------------------------------
    // 4.2. Construir el índice espacial R-tree.
    // --------------------------------------------------------

    bgi::rtree<
        ValorRTree,
        bgi::quadratic<16>
    > indice(valores);

    // --------------------------------------------------------
    // 4.3. Procesar cada polígono de inundabilidad.
    // --------------------------------------------------------

    for (std::size_t i = 0;
         i < capa.poligonos.size();
         ++i)
    {
        const OGRGeometry* geometria =
            capa.poligonos[i].get();

        if (!geometria || geometria->IsEmpty())
            continue;

        // Preparar la geometría para acelerar las
        // comprobaciones de intersección.
        OGRPreparedGeometryH preparada =
            OGRCreatePreparedGeometry(
                const_cast<OGRGeometry*>(geometria)
            );

        if (!preparada)
        {
            std::cerr
                << "No se pudo preparar el poligono "
                << i + 1 << ".\n";

            continue;
        }

        // Obtener la envolvente del polígono.
        OGREnvelope envelope;

        geometria->getEnvelope(&envelope);

        Caja cajaPoligono(
            Punto(envelope.MinX, envelope.MinY),
            Punto(envelope.MaxX, envelope.MaxY)
        );

        // Consultar únicamente los segmentos cuya caja
        // puede intersectar la caja del polígono.
        std::vector<ValorRTree> candidatos;

        indice.query(
            bgi::intersects(cajaPoligono),
            std::back_inserter(candidatos)
        );

        // ----------------------------------------------------
        // 4.4. Comprobar las intersecciones exactas.
        // ----------------------------------------------------

        for (const ValorRTree& candidato : candidatos)
        {
            const ParAristas& segmento =
                segmentos[candidato.second];

            auto itOrigen =
                grafo.nodos.find(segmento.origen);

            auto itDestino =
                grafo.nodos.find(segmento.destino);

            if (itOrigen == grafo.nodos.end() ||
                itDestino == grafo.nodos.end())
            {
                continue;
            }

            const Coordenada& a = itOrigen->second;
            const Coordenada& b = itDestino->second;

            OGRLineString linea;

            linea.addPoint(a.x, a.y);
            linea.addPoint(b.x, b.y);

            bool intersecta =
                OGRPreparedGeometryIntersects(
                    preparada,
                    reinterpret_cast<OGRGeometryH>(&linea)
                );

            if (intersecta)
            {
                resultado.aristasAfectadas.insert(
                    segmento
                );
            }
        }

        // Liberar la geometría preparada.
        OGRDestroyPreparedGeometry(preparada);

        // Mostrar progreso cada diez polígonos.
        if ((i + 1) % 10 == 0 ||
            i + 1 == capa.poligonos.size())
        {
            std::cout
                << "Poligonos analizados: "
                << i + 1 << " / "
                << capa.poligonos.size()
                << '\n';
        }
    }

    // --------------------------------------------------------
    // 4.5. Mostrar el resultado del análisis espacial.
    // --------------------------------------------------------

    std::cout
        << "\nSegmentos afectados por inundabilidad: "
        << resultado.aristasAfectadas.size()
        << '\n';
}
