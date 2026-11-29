# SJK001 · Rescue People (dron)

Ejercicio [**Rescue People**](https://jderobot.github.io/RoboticsAcademy/exercises/Drones/rescue_people) de JdeRobot Robotics Academy: un cuadricóptero (Aerostack2 sobre Gazebo Harmonic, ROS 2 Humble) sale de un barco y busca a los supervivientes en el agua con la cámara ventral. Tiene que reconocer sus caras, guardar sus coordenadas sin contar dos veces a nadie y volver a la plataforma verde del barco a aterrizar (no hay batería en la simulación, así que no hay recarga).

**Estado:** Fases 0–4 terminadas. La **misión completa en C++** (despegue desde el verde, zigzag a 5 m/s con perfil de frenado, confirmación facial en vuelo, regreso y aterrizaje centrado en el verde) **encuentra los 6 civiles en 120 s**, sin repetir, con 0.15 m de error y aterriza a menos de 1 cm del centro. Siguen la comparación de estrategias de búsqueda (espiral de Arquímedes) y la fiabilidad sobre N misiones.

![Civiles vistos por la cámara ventral a 20, 15, 10 y 8 m](docs/img/fase0_civiles_alturas.png)

![Barrido de la Fase 1: detecciones proyectadas frente a las posiciones reales](docs/img/fase1_mapa_detecciones.png)

| Documento | Contenido |
|---|---|
| [`docs/ENTORNO.md`](docs/ENTORNO.md) | Estudio del simulador: mundo, civiles, cámaras, topics de Aerostack2, geometría, GPS y cómo se ejecuta el código. |
| [`docs/PLAN.md`](docs/PLAN.md) | Estrategia: máquina de estados, limpieza del agua y submatrices, enderezado y Haar, puntos de interés, proyección a GPS, registro sin repetir, telemetría y fases. |

## Idea en una línea

Quitar el agua por color, quedarse con las manchas (submatrices), y en cada una enderezar el cuerpo y buscar la cara. Con esa cara se calcula la posición a partir del centro de la imagen, que es la vertical del dron.

## Estructura

| Ruta | Contenido |
|---|---|
| `ros2_ws/src/rescue_drone/` | Paquete ROS 2 (ament_cmake). Biblioteca sin ROS (segmentación, caras, proyección, registro, patrón) + nodo de misión. |
| `tools/compilar.sh` | Compila el paquete en el contenedor; `test` pasa gtest y el evaluador sobre `datos/capturas`; `eval DIR` evalúa otro conjunto. |
| `tools/vuelo.sh` | Con la simulación lanzada desde la web: `mision [etiqueta] [-p param:=valor]` (misión completa en C++), `barrido`, `caras`, `nodo`, `parar`. No lanza nunca la simulación, y al salir para el vuelo y el nodo. |
| `tools/analizar_mision.py` | Fase 4: compara misiones (tiempos, velocidad, inclinación, desvío de la calle, civiles, aterrizaje). |
| `tools/analizar_caras.py` | Fase 2: acierto de la cara según la altura, el giro y la cascada (reproyecta con la actitud). |
| `tools/analizar_vuelo.py` | Análisis de un vuelo: civiles vistos, error de posición, falsos, tiempos, desfase y mapa. |
| `tools/verdad_capturas.py` | Verdad de referencia de unas capturas (proyecta el `.world`; solo para evaluar). |
| `tools/sim_local.sh` | Lanza el mundo y el dron sin la web. **Solo si se pide expresamente**: la simulación la lanza el usuario desde la web. |
| `tools/sondas/` | Sondas de la Fase 0 en Python: `sonda.py` (topics e imágenes) y `vuelo_fase0.py` (vuelo de reconocimiento con capturas y telemetría). |
| `datos/texturas/` | Texturas de los 6 civiles y del agua, copiadas de la imagen, para pruebas sin simulador. |
| `datos/capturas/` | Fotogramas reales de la cámara ventral a distintas alturas (Fase 0). |
| `datos/capturas_barrido12/` | 17 fotogramas del barrido a 12 m con civiles enteros (Fase 1), con su verdad. |
| `docs/` | Documentación y figuras. |
| `logs/` | CSV y JSON de cada vuelo (no se suben a git). |

## Entorno

```bash
../../comun/robotics.sh        # contenedor compartido (desde la raíz: comun/robotics.sh)
# unibotics.org → ejercicio Rescue People → simulador local → play (levanta Gazebo y Aerostack2)
tools/compilar.sh test         # compila, gtest y evaluador (no necesita la simulación)
tools/vuelo.sh mision          # con la simulación en marcha (play en la web): misión completa a 5 m/s
tools/vuelo.sh mision prueba -p v_busqueda:=4.0   # con otros parámetros
```
