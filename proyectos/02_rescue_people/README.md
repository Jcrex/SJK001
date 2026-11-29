# SJK001 · Rescue People (dron)

Ejercicio [**Rescue People**](https://jderobot.github.io/RoboticsAcademy/exercises/Drones/rescue_people) de JdeRobot Robotics Academy: un cuadricóptero (Aerostack2 sobre Gazebo Harmonic, ROS 2 Humble) sale de un barco y busca a los supervivientes en el agua con la cámara ventral. Tiene que reconocer sus caras, guardar sus coordenadas sin contar dos veces a nadie y volver a la plataforma verde del barco a aterrizar y recargar.

**Estado:** Fase 0 (reconocimiento del simulador) terminada el 2026-11-29; sigue la Fase 1 (segmentación). Implementación en **C++ con ROS 2 y OpenCV**.

![Civiles vistos por la cámara ventral a 20, 15, 10 y 8 m](docs/img/fase0_civiles_alturas.png)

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
| `tools/sim_local.sh` | Lanza el mundo y el dron en el contenedor sin la web (`stop`, `estado`). |
| `tools/sondas/` | Sondas de la Fase 0 en Python: `sonda.py` (topics e imágenes) y `vuelo_fase0.py` (vuelo de reconocimiento con capturas y telemetría). |
| `datos/texturas/` | Texturas de los 6 civiles y del agua, copiadas de la imagen, para pruebas sin simulador. |
| `datos/capturas/` | Fotogramas reales de la cámara ventral a distintas alturas (Fase 0). |
| `docs/` | Documentación y figuras. |
| `logs/` | CSV y JSON de cada vuelo (no se suben a git). |

## Entorno

```bash
../../comun/robotics.sh        # contenedor compartido (desde la raíz: comun/robotics.sh)
# unibotics.org → ejercicio Rescue People → simulador local → play (levanta Gazebo y Aerostack2)
tools/sim_local.sh             # o sin la web: mundo + dron sobre la plataforma, sin pausa
tools/sim_local.sh estado      # nodos y topics
tools/sim_local.sh stop
```
