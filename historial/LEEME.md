# Evolución del código

El núcleo en C++ pasó por tres versiones. Las dos primeras se conservan aquí tal como estaban; la versión final es la de `src/` y `tests/`. **Las tres calculan exactamente lo mismo**: se comprobó comparando los ficheros de resultados de 15 configuraciones y repitiendo las 991.786 pruebas y las 120 comprobaciones con NetworkX.

| Versión | Dónde | Qué es |
|---|---|---|
| v1 | `historial/v1_codigo_inicial/` | Primera versión completa. Nombres propios (`componentes_conexas`, `puntos_criticos`, `dijkstra_clase`) y prefijo `std::`. |
| v2 | `historial/v2_nombres_de_las_diapositivas/` | Misma lógica, reestructurada con los nombres y los pasos de las diapositivas del tema 4. |
| v3 (final) | `src/` y `tests/` | Igual que v2, con `using namespace std;` en lugar del prefijo `std::`, como se usa en clase, y con los comentarios reescritos en nuestro estilo (solo cambian los comentarios). |

## Qué cambió de v1 a v2 (solo forma, no funcionamiento)

| v1 | v2 y v3 | Diapositivas |
|---|---|---|
| `componentes_conexas` (todo en una función) | `BFS_comp_aux` + `BFS_comp`, con `visitado`, `cola`, `componente` | 22-25, 30-32 |
| `puntos_criticos`, `Criticos` | `puntos_articulacion`, `Articulacion`, con los cuatro pasos de `ndfs`/`bajo` comentados | 77-81 |
| DFS dentro de la función de componentes fuertes | `DFS_orden` aparte y los tres pasos de la diapositiva 68 | 17-19, 66-70 |
| `dijkstra_clase`, campos `dist` y `padre` | `dijkstra`, campos `D` y `P`, con `T` y el orden de pasos de la diapositiva | 45-53 |
| `recuperar_camino` con un bucle propio | los mismos pasos que la diapositiva (`v <- t`, `camino <- [t]`, ...) | 51 |

## Qué no cambió a propósito
- Los recorridos DFS siguen siendo **iterativos**: la recursión de las diapositivas puede desbordar la pila con 38.595 nodos.
- Los nombres de columna `ms_dijkstra_clase` de los CSV de resultados, para no alterar los ficheros de salida ni los scripts de gráficas.

## Versión previa de Ruixiang (v0)
`historial/v0_ruta_murcia_cartagena/` contiene, sin cambios, el código que Ruixiang Zheng Lin desarrolló antes: una aplicación en C++17 (CMake, libosmium y GDAL) que construye el grafo de carreteras de la Región de Murcia (641.183 nodos y 687.414 segmentos dirigidos), lo cruza con las cuatro capas del SNCZI (R-tree + intersección exacta de OGR) y calcula la ruta entre dos localidades con Dijkstra y A\*, comparando la ruta más corta con la que minimiza los metros inundados.

**Por qué no es la base del código final.** Funcionaba, pero respondía a una pregunta más limitada (la mejor ruta entre Murcia y Cartagena). El concepto final del trabajo es el análisis de la resiliencia de toda la comarca (todos los núcleos, hospitales y escenarios), con componentes conexas, puntos de articulación, componentes fuertemente conexas, Dijkstra, Floyd y Warshall, y por eso se desarrolló una versión nueva en `src/`. Las decisiones de datos (capas del SNCZI, EPSG:25830, criterio de contacto) sí coinciden con las del código final. Su estilo es distinto: separa cabeceras y fuentes, usa `std::` y nombres como `calcularRuta`. Para compilarlo hacen falta libosmium y GDAL, que no son necesarios para el resto del repositorio.
