#!/usr/bin/env python3
"""
Recorta los shapefiles de zonas inundables del SNCZI (MITECO) a la comarca
del Mar Menor y el Campo de Cartagena, para obtener ficheros pequenos.

Uso:
    pip install geopandas pyogrio pyproj shapely
    python recortar_snczi.py --entrada datasets/snczi_zips --salida datasets/procesado

La carpeta de entrada debe contener los cuatro .zip descargados de MITECO:
    laminasPB-q10.zip, laminas-q50.zip, laminasPB-q100.zip, laminasPB-q500.zip

Genera un GeoPackage por escenario (inundable_T10.gpkg, ...) en CRS EPSG:25830.
"""
import argparse
import glob
import os
import sys
import tempfile
import zipfile

import geopandas as gpd
import pandas as pd
import pyogrio
from shapely.geometry import box
from shapely.validation import make_valid

# Caja de la comarca en WGS84: lon_min, lat_min, lon_max, lat_max.
# Cubre Mar Menor, San Javier, San Pedro, Los Alcazares, Torre-Pacheco,
# Cartagena y alrededores. Ajustar si se quiere ampliar o reducir.
BBOX_WGS84 = (-1.40, 37.50, -0.65, 37.95)
CRS_SALIDA = "EPSG:25830"  # ETRS89 / UTM 30N

ESCENARIOS = {
    "T10": "laminasPB-q10.zip",
    "T50": "laminas-q50.zip",
    "T100": "laminasPB-q100.zip",
    "T500": "laminasPB-q500.zip",
}


def recortar_shapefile(ruta_shp):
    """Lee solo la parte del shapefile que cae dentro de la caja."""
    info = pyogrio.read_info(ruta_shp)
    crs = info.get("crs")
    if crs is None:
        print(f"  AVISO: {ruta_shp} sin CRS en el .prj; se asume {CRS_SALIDA}")
        crs = CRS_SALIDA
    caja = gpd.GeoSeries([box(*BBOX_WGS84)], crs="EPSG:4326").to_crs(crs)
    gdf = gpd.read_file(ruta_shp, bbox=tuple(caja.total_bounds))
    if gdf.empty:
        return None
    if gdf.crs is None:
        gdf = gdf.set_crs(crs)
    gdf = gdf.to_crs(CRS_SALIDA)
    gdf["geometry"] = gdf.geometry.apply(make_valid)
    caja_salida = gpd.GeoSeries([box(*BBOX_WGS84)], crs="EPSG:4326").to_crs(CRS_SALIDA).iloc[0]
    gdf = gpd.clip(gdf, caja_salida)
    gdf = gdf[~gdf.geometry.is_empty]
    gdf["origen"] = os.path.basename(ruta_shp)
    return gdf


def procesar_zip(ruta_zip, escenario, carpeta_salida):
    print(f"[{escenario}] Descomprimiendo {ruta_zip} ...")
    with tempfile.TemporaryDirectory() as tmp:
        with zipfile.ZipFile(ruta_zip) as z:
            z.extractall(tmp)
        shps = sorted(glob.glob(os.path.join(tmp, "**", "*.shp"), recursive=True))
        print(f"[{escenario}] {len(shps)} shapefile(s) encontrados:")
        for s in shps:
            print("   -", os.path.relpath(s, tmp))
        partes = []
        for s in shps:
            try:
                g = recortar_shapefile(s)
            except Exception as e:  # un fichero raro no debe parar el resto
                print(f"  ERROR en {os.path.basename(s)}: {e}")
                continue
            if g is not None:
                print(f"  {os.path.basename(s)}: {len(g)} poligonos en la comarca")
                partes.append(g)
        if not partes:
            print(f"[{escenario}] AVISO: no se encontro nada dentro de la caja.")
            return
        total = gpd.GeoDataFrame(pd.concat(partes, ignore_index=True), crs=CRS_SALIDA)
        salida = os.path.join(carpeta_salida, f"inundable_{escenario}.gpkg")
        total.to_file(salida, driver="GPKG")
        mb = os.path.getsize(salida) / 1e6
        print(f"[{escenario}] Guardado {salida} ({len(total)} poligonos, {mb:.1f} MB)\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--entrada", required=True, help="carpeta con los .zip de MITECO")
    ap.add_argument("--salida", required=True, help="carpeta de salida")
    args = ap.parse_args()

    os.makedirs(args.salida, exist_ok=True)
    for esc, nombre in ESCENARIOS.items():
        ruta = os.path.join(args.entrada, nombre)
        if not os.path.exists(ruta):
            print(f"[{esc}] No existe {ruta}; se omite.", file=sys.stderr)
            continue
        procesar_zip(ruta, esc, args.salida)


if __name__ == "__main__":
    main()
