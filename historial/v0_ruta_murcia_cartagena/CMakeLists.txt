cmake_minimum_required(VERSION 3.16)

project(Proyecto_Rutas_Murcia LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Tipo de compilacion" FORCE)
endif()

find_package(GDAL REQUIRED)
find_package(ZLIB REQUIRED)
find_package(EXPAT REQUIRED)
find_package(BZip2 REQUIRED)

find_path(OSMIUM_INCLUDE_DIR
    NAMES osmium/io/any_input.hpp
    REQUIRED
)

find_path(PROTOZERO_INCLUDE_DIR
    NAMES protozero/pbf_reader.hpp
    REQUIRED
)

add_executable(rutas
    src/main.cpp
    src/localidades.cpp
    src/carreteras.cpp
    src/algoritmos.cpp
    src/inundabilidad.cpp
    src/resultados.cpp
)

target_include_directories(rutas PRIVATE
    include
    ${OSMIUM_INCLUDE_DIR}
    ${PROTOZERO_INCLUDE_DIR}
)

target_link_libraries(rutas PRIVATE
    GDAL::GDAL
    ZLIB::ZLIB
    EXPAT::EXPAT
    BZip2::BZip2
)

target_compile_options(rutas PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

message(STATUS "GDAL: ${GDAL_VERSION}")
message(STATUS "C++: ${CMAKE_CXX_STANDARD}")
message(STATUS "Compilacion: ${CMAKE_BUILD_TYPE}")
