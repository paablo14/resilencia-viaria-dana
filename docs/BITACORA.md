# Bitácora del proyecto

Registro de lo que se hizo, con las decisiones y las incidencias. La versión resumida en forma de tabla está en el apartado 5.4 de la memoria.
Los textos entre corchetes son datos que deben completar los autores.

## 1. Versión previa de Ruixiang (no es el código final)

Antes de la fase A, Ruixiang desarrolló por su cuenta una aplicación en C++17 (CMake, libosmium y GDAL) que calcula la ruta entre dos localidades de la Región de Murcia con Dijkstra y A*, y compara la ruta más corta con otra que minimiza la longitud de tramos inundables y, en segundo lugar, la distancia. Se probó con Murcia–Cartagena en los cuatro escenarios. Funcionaba y aplicaba lo visto en clase, pero respondía a una pregunta más limitada (la mejor ruta entre dos ciudades). El objetivo final era analizar la resiliencia de toda la zona, con todos sus núcleos y los hospitales, y por eso se desarrolló una versión nueva.

El código y los resultados de este repositorio **no** son los de esa versión; son los de la versión final (`src/`). De la versión previa se conserva lo siguiente, por coincidir con decisiones de la versión final:

| Aspecto | Versión previa (Ruixiang) | Versión final (este repositorio) |
|---|---|---|
| Entorno | Ubuntu 24.04, g++ 13.3 | g++ 13.3, `-std=c++17 -O2` |
| Capas de inundabilidad | SNCZI, tercer ciclo, 27-07-2026, Q10, Q50, Q100, Q500, EPSG:25830 | las mismas, recortadas a la comarca (`00_recortar_snczi.py`) |
| Sistema de referencia | red proyectada de EPSG:4326 a EPSG:25830 | igual (`01_construir_grafo.py`) |
| Criterio de afectación | un tramo que toca el polígono (incluido el borde) está afectado y se cuenta entero; criterio conservador | es el criterio de *contacto* de EXP3; se complementa con la fracción inundada, la penalización y los puentes transitables |
| Geometrías inválidas | aviso de GDAL en Q500 (anillos mal orientados, autocorregidos) | se reparan explícitamente con `make_valid` |
| Tendencia | tramos afectados de 45.795 (Q10) a 135.197 (Q500); desvío Murcia–Cartagena de +12,8 % a +31,2 % | la fragmentación crece con T en todos los criterios |
| Pendientes de la versión previa | retirar mensajes de depuración; comprobar los sistemas de referencia; documentar el aviso de Q500 | no hay mensajes de depuración; EPSG:25830 en red y capas; aviso resuelto con `make_valid` |

Los valores de ambas versiones no son comparables en cifras porque la red (toda la Región frente a la comarca) y la medida (una ruta frente a 84 núcleos y dos hospitales) son distintas. Solo la tendencia es comparable.

Lo que **no** pasó a la versión final: A* (no es uno de los algoritmos seleccionados del tema 4), la ruta de menor longitud inundada como objetivo y la tabla de localidades.

## 2. Cronología del código final

Ver la tabla del apartado 5.4 de la memoria (filas 1 a 13). Fechas y comprobaciones personales: [completar].

## 3. Decisiones técnicas principales (código final)

1. Grafo con listas de adyacencia (salientes, entrantes y no dirigida) porque una matriz necesitaría entre 1,5 y 11,9 GB.
2. Recorridos iterativos con pila o cola explícita, para no desbordar la pila con 38.595 nodos.
3. La inundación es una máscara de aristas cortadas; los datos del grafo no se modifican.
4. Dijkstra inverso multifuente desde los hospitales para calcular el tiempo de cada núcleo con una sola ejecución.
5. Puntos de articulación con *impacto* (tamaño del subárbol de la DFS) para distinguir calles sin salida de cortes graves.
6. Núcleos y hospitales ajustados a la mayor componente fuertemente conexa (incidencia de Los Alcázares).

## 4. Incidencias del código final

Véase la memoria para el detalle de cada incidencia.

**16 · 21-12-2026 · T5.** Comprobamos la reestructuración del código con los nombres de las diapositivas y recogimos la versión previa de Ruixiang en `historial/`. Compilamos, repetimos las 991.786 pruebas y comparamos los resultados de seis escenarios: solo cambiaron los tiempos.

**17 · 21-12-2026 · T5.** Dejamos los comentarios del código en nuestro estilo y completamos la memoria con la valoración y el tiempo empleado. Comprobamos que el código es el mismo salvo los comentarios y que las pruebas y los resultados no cambian.
