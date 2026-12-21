# Fuentes de datos y trazabilidad

## OpenStreetMap
- Fichero: murcia-261218_osm.pbf (extracto de la Region de Murcia)
- Marca de tiempo del extracto: 2026-12-18T21:21:19Z
- SHA-256: 5e8af4212674adacd83b4c35e3a8bcd358a14aa3f738f7271da7cb65ac50d4ff
- Generador: osmium/1.16.0
- Licencia: ODbL. (c) colaboradores de OpenStreetMap.

## Zonas inundables (SNCZI, MITECO), tercer ciclo, version 2026-07-27
- laminasPB-q10.zip   -> Q10_3Ciclo_PB_20260727.shp
- laminas-q50.zip     -> LAMINAS_Q50_ALTA_20260727.shp
- laminasPB-q100.zip  -> Q100_3Ciclo_PB_20260727.shp
- laminasPB-q500.zip  -> Q500_3Ciclo_PB_20260727.shp
- Recorte a la comarca con scripts/00_recortar_snczi.py (EPSG:25830)
- Fuente: (c) Ministerio para la Transicion Ecologica y el Reto Demografico.

## Orden de ejecucion (Fase A)
1. python scripts/00_recortar_snczi.py --entrada <carpeta con los zip> --salida <carpeta>
2. python scripts/01_construir_grafo.py --pbf <fichero.pbf> --salida datasets/procesado
3. python scripts/02_aristas_inundadas.py --procesado datasets/procesado --inundable <carpeta con inundable_T*.gpkg>
