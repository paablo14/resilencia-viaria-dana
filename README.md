<div align="center">

# Resiliencia de la red viaria ante inundaciones por DANA
### Mar Menor y Campo de Cartagena · Grafos en C++

![CI](https://github.com/paablo14/resilencia-viaria-dana/actions/workflows/ci.yml/badge.svg)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![Python](https://img.shields.io/badge/Python-3.12-3776AB?logo=python&logoColor=white)
![OpenStreetMap](https://img.shields.io/badge/datos-OpenStreetMap%20%2B%20SNCZI-7EBC6F)
![Licencia MIT](https://img.shields.io/badge/licencia-MIT-green)
[![Panel interactivo](https://img.shields.io/badge/panel-interactivo-E4572E)](https://paablo14.github.io/resilencia-viaria-dana/)

**Algoritmos y Estructuras de Datos I** · Universidad de Murcia · Curso 2026/27 · Grupo 3.4
Actividad del tema 4: Grafos

<img src="docs/img/mapa_T100.png" width="82%" alt="Tramos cortados por la inundación T=100 en el Campo de Cartagena">

<sub>Tramos cortados (rojo) por una inundación de periodo de retorno T=100, zonas inundables (azul), núcleos con acceso (verde) y sin acceso (cruz) y hospitales de referencia (estrella).</sub>

</div>

---

<p align="center"><b><a href="https://paablo14.github.io/resilencia-viaria-dana/">Ver el panel interactivo de resultados</a></b> · <a href="https://paablo14.github.io/resilencia-viaria-dana/panel_escenarios.html">Mapas por escenario</a> · <a href="memoria/memoria.pdf">Memoria (PDF)</a></p>

## Índice
[¿De qué trata?](#de-qué-trata) · [Cómo funciona](#cómo-funciona) · [Resultados](#resultados) · [Algoritmos](#algoritmos-del-temario-y-dónde-están) · [Verificación](#verificación) · [Cómo usarlo](#cómo-usarlo) · [Estructura](#estructura-del-repositorio) · [Datos](#datos-y-licencias) · [Autores](#autores)

## ¿De qué trata?
Cuando llueve de forma torrencial, las ramblas del Mar Menor desbordan y cortan carreteras. La pregunta es qué ocurre entonces con el acceso a los hospitales.
La red de carreteras de la comarca (OpenStreetMap) se modela como un **grafo etiquetado** de 38.595 nodos y 54.057 aristas y se le quitan los tramos afectados por las zonas inundables oficiales (SNCZI, MITECO) en cuatro escenarios.
Con algoritmos de grafos del temario, programados en C++, se responde a cuatro preguntas:

| | Pregunta | Algoritmos |
|---|---|---|
| **PI1** | ¿Qué intersecciones y tramos son críticos? | Tarjan (puntos de articulación y puentes, con impacto) |
| **PI2** | ¿Cuánto se fragmenta la red al subir el periodo de retorno? | BFS, componentes fuertemente conexas |
| **PI3** | ¿Qué núcleos son más vulnerables y cuánto se alarga su acceso al hospital? | Dijkstra inverso multifuente |
| **PI4** | ¿Cuánto influyen el algoritmo y el criterio de corte? | Dijkstra de clase y con cola, Floyd, Warshall |

> **Qué significan T10, T50, T100 y T500.** No son tiempos: son el *periodo de retorno* de la inundación en años. Un periodo T tiene probabilidad 1/T de ocurrir o superarse en un año cualquiera (10 %, 2 %, 1 % y 0,2 %). Cuanto mayor es T, más rara y más extensa es la inundación.

## Cómo funciona
<div align="center"><img src="docs/img/fig_flujo.png" width="90%" alt="Flujo de trabajo del proyecto"></div>

El preprocesado de datos está en Python y el núcleo algorítmico en C++; entre ambos solo se intercambian ficheros CSV, lo que hace el proceso reproducible. La inundación se representa como una **máscara de aristas cortadas**: el grafo no se modifica y cada algoritmo ignora esas aristas.
Un tramo puede considerarse cortado por *contacto* con la zona inundable, por *umbral* (al menos el 25, 50 o 90 % de su longitud inundada) o con *penalización* (sigue usable con coste ×2, ×4 u ×8). Se prueban todos para no depender de un único criterio.

## Resultados

| | |
|---|---|
| **Red base** | Una sola componente conexa; todos los núcleos llegan a un hospital; mediana de 8,8 min y máximo de 28,8 min |
| **Criticidad** | 5.488 puentes y 5.053 puntos de articulación; solo 68 puentes y 87 puntos de articulación aíslan 50 nodos o más |
| **Fragmentación** | Crece con T con cualquier criterio de corte; con corte por contacto se corta entre el 19,6 % (T=10) y el 41,0 % (T=500) de los tramos |
| **Acceso al hospital** | Con tramos ≥ 50 % inundados a coste ×4, la mediana sube entre un 31 % (T=10) y un 86 % (T=500) |
| **Rendimiento** | Dijkstra con cola de prioridad es 168 veces más rápido que el de clase en la red completa |

<div align="center">
<img src="docs/img/t4_criticidad_mapa.png" width="48%" alt="Puentes y puntos de articulación críticos"> <img src="docs/img/fig_vulnerables.png" width="48%" alt="Núcleos más afectados">
<br><sub>Izquierda: puentes y puntos de articulación que aíslan 50 nodos o más. Derecha: núcleos con mayor aumento del tiempo hasta el hospital.</sub>
<br><br>
<img src="docs/img/t4_sensibilidad.png" width="48%" alt="Sensibilidad al criterio de corte"> <img src="docs/img/t4_rendimiento.png" width="48%" alt="Rendimiento de los algoritmos">
<br><sub>Izquierda: sensibilidad al criterio de corte. Derecha: rendimiento en escala logarítmica (pendientes 2,01; 1,22 y 3,16, como predice la teoría).</sub>
</div>

### Los cuatro escenarios
<div align="center">
<img src="docs/img/mapa_T10.png" width="24%"> <img src="docs/img/mapa_T50.png" width="24%"> <img src="docs/img/mapa_T100.png" width="24%"> <img src="docs/img/mapa_T500.png" width="24%">
<br><sub>De izquierda a derecha: T=10, 50, 100 y 500.</sub>
</div>

Las conclusiones completas, con tablas y limitaciones, están en la memoria: [`memoria/memoria.pdf`](memoria/memoria.pdf) (fuentes LaTeX en [`memoria/main.tex`](memoria/main.tex)).

## Algoritmos del temario y dónde están
Todo está en [`src/algoritmos.hpp`](src/algoritmos.hpp), con el TAD grafo (listas de adyacencia) en [`src/grafo.hpp`](src/grafo.hpp).

| Algoritmo (diapositivas) | Coste | Función | Para qué se usa |
|---|---|---|---|
| BFS y componentes conexas (22-25, 30-32) | O(\|V\|+\|E\|) | `BFS_comp_aux`, `BFS_comp` | Fragmentación de la red |
| DFS (17-19), en versión iterativa | O(\|V\|+\|E\|) | `DFS_orden` | Primer paso de las componentes fuertes |
| Tarjan: articulación y puentes (77-81) | O(\|V\|+\|E\|) | `puntos_articulacion` | Puntos críticos, ampliado con el impacto |
| Componentes fuertemente conexas (66-70) | O(\|V\|+\|E\|) | `componentes_fuertemente_conexas` | Zonas sin salida en calles de sentido único |
| Dijkstra de clase (45-53) | O(\|V\|²+\|E\|) | `dijkstra` | Comparativa |
| Dijkstra con cola de prioridad (53) | O((\|V\|+\|E\|) log \|V\|) | `dijkstra_heap` | Tiempo de cada núcleo al hospital |
| Floyd y `camino(i, j)` (54-62) | O(\|V\|³) | `floyd`, `camino_floyd` | Contraste sobre subgrafos |
| Warshall (63-65) | O(\|V\|³) | `warshall` | Alcanzabilidad sobre subgrafos |

El código usa los nombres y los pasos de las diapositivas del tema 4 (`D`, `P`, `T` en Dijkstra; `ndfs` y `bajo` en Tarjan; `visitado`, `cola` y `componente` en BFS). La única diferencia deliberada es que los recorridos DFS son iterativos y no recursivos, para no desbordar la pila con 38.595 nodos; el orden de visita y el coste son los mismos.

## Evolución del código
El código pasó por tres versiones que calculan exactamente lo mismo; las anteriores se conservan en [`historial/`](historial/LEEME.md) para ver cómo evolucionó (nombres propios, luego los de las diapositivas y, por último, `using namespace std;`).

## Verificación
- **991.786 pruebas unitarias** sin fallos: casos hechos a mano y grafos aleatorios contrastados con fuerza bruta (`make test`).
- **120 comprobaciones con NetworkX** sobre los datos reales; todas coinciden (`scripts/05_verificar_networkx.py`).
- **Validación con cortes documentados en prensa**: el modelo acierta en la franja Los Urrutias–Los Alcázares y en la RM-F54, y se queda corto en la A-30 (`scripts/08_validacion.py`).
- La integración continua de GitHub compila el código y pasa las pruebas en cada subida.

## Cómo usarlo
Requisitos: `g++` con soporte de C++17. Para los scripts de Python: `pip install -r requirements.txt`.

```bash
make && make test                                        # compila y pasa las pruebas
./aed_grafos --escenario base                            # red sin inundación
./aed_grafos --escenario T100 --umbral 0.5 --factor 4    # tramos >= 50 % inundados, coste x4
./aed_grafos --escenario T100 --puentes                  # puentes y túneles transitables
./aed_grafos --rendimiento                               # curvas de rendimiento
python scripts/05_verificar_networkx.py                  # contraste con NetworkX
```

<details>
<summary><b>Todas las opciones del programa</b></summary>

| Opción | Efecto |
|---|---|
| `--escenario base\|T10\|T50\|T100\|T500` | Escenario de inundación |
| `--umbral U` | Corta solo si la fracción inundada del tramo es ≥ U (0 a 1) |
| `--factor X` | Los tramos cortados siguen usables con coste × X |
| `--puentes` | Los puentes y túneles no se cortan |
| `--peso tiempo\|distancia` | Coste de las aristas |
| `--hospitales referencia\|todos` | Hospitales de destino |
| `--dijkstra heap\|clase` | Versión de Dijkstra |
| `--comparar` | Ejecuta ambas versiones de Dijkstra y las contrasta |
| `--apsp N` | Contrasta Floyd y Warshall con Dijkstra en un subgrafo de N nodos |
| `--rendimiento` | Mide los algoritmos según el tamaño |

Los resultados se escriben en `resultados/<etiqueta>/`: `resumen.csv`, `acceso_nucleos.csv`, `puentes.csv` y `puntos_articulacion.csv`.
</details>

<details>
<summary><b>Regenerar los datos desde cero</b></summary>

Los ficheros originales (`.pbf` de OpenStreetMap y shapefiles del SNCZI, varios GB) no se incluyen en el repositorio. Los pasos están en el anexo A de la memoria y en [`datasets/FUENTES.md`](datasets/FUENTES.md), con la fecha del extracto y su huella SHA-256. El CSV ya procesado está en `datasets/procesado/`, así que el programa C++ funciona sin repetir el preprocesado.
</details>

## Estructura del repositorio
```
├── src/          núcleo en C++17: grafo.hpp (TAD), algoritmos.hpp, main.cpp
├── tests/        pruebas unitarias y contraste con fuerza bruta
├── scripts/      preprocesado y análisis en Python (00-02 datos, 05 verificación, 06-11 experimentos y figuras)
├── datasets/     FUENTES.md (origen, licencias, SHA-256) y procesado/ (CSV de entrada al programa C++)
├── resultados/   salida de cada simulación
├── figuras/      mapas y gráficas del análisis
├── memoria/      fuentes LaTeX de la memoria
├── docs/         panel interactivo (GitHub Pages) y bitácora del trabajo con IA
└── .github/      integración continua
```

La bitácora, con el registro del trabajo asistido por IA y las decisiones tomadas, está en [`docs/BITACORA.md`](docs/BITACORA.md).

## Datos y licencias
- **OpenStreetMap**, extracto de Geofabrik del 18-12-2026: licencia ODbL, © colaboradores de OpenStreetMap.
- **Zonas inundables (SNCZI)**, tercer ciclo, versión 27-07-2026: © Ministerio para la Transición Ecológica y el Reto Demográfico.
- **Código**: licencia MIT (véase [`LICENSE`](LICENSE)).

## Autores
**Pablo García Guerrero** · **Ruixiang Zheng Lin** — Grupo 3.4

Trabajo realizado con asistencia de IA generativa; el detalle de qué hizo cada miembro y cada herramienta está en el apartado 5 de la memoria.
