# Estudio del entorno · Rescue People

Datos sacados de la imagen `jderobot/robotics-backend:latest` y de la [página del ejercicio](https://jderobot.github.io/RoboticsAcademy/exercises/Drones/rescue_people). **La Fase 0 los comprobó con el simulador en marcha el 2026-11-29**: un vuelo de reconocimiento con `tools/sondas/vuelo_fase0.py`, cuyas capturas están en `datos/capturas/` y la telemetría en `logs/fase0_vuelo_telemetria.csv`. Lo marcado ✔ se ha comprobado en ese vuelo.

## 1. Ficheros del ejercicio dentro de la imagen

| Ruta | Qué es |
|---|---|
| `/opt/jderobot/Launchers/rescue_people.launch.py` | Lanza Gazebo (servidor, `-s` **sin** `-r`: arranca **en pausa**) con el mundo y el puente de `/clock`. |
| `custom_robots/launch/quadrotor.launch.py` | **El dron del ejercicio** ✔. Recibe `x y z R P Y entity namespace` y lanza: creación del modelo, puentes (pose, IMU, `cmd_vel`, armado), `image_bridge` de las dos cámaras, `ground_truth_bridge` y Aerostack2 (`as2_default_gazebo_sim.launch.py`). |
| `/opt/jderobot/Scenes/rescue_people_harmonic.world` | Mundo: sol, 6 caras, barco y océano. |
| `custom_robots/models/quadrotor/quadrotor*.urdf.xacro` | Modelo del dron: cámaras, controlador de velocidad de Gazebo e IMU. **No tiene batería** ✔. |
| `/home/ws/src/jderobot_drones/jderobot_drones/drone_wrapper.py` | El HAL de Python (Aerostack2: `as2_python_api`). |
| `/home/ws/src/jderobot_drones/jderobot_drones/image_sub.py` | Imágenes del HAL. **Escucha `/drone0/sensor_measurements/…`, que no existe con este dron** ✔. Hay que suscribirse a `/drone/<cam>_cam/image_raw`. |
| `custom_robots/bridges/rescue_people.yaml`, `quadrotor_dual_cam.sdf`, `world.json` | Configuración de otra versión del ejercicio (`drone0`, `sensor_measurements/…`, batería). **El lanzamiento actual no la usa** ✔. |
| `/resources/exercises/rescue_people/haarcascade_frontalface_default.xml` | Clasificador Haar del ejercicio. |
| `/usr/local/lib/python3.10/dist-packages/robotics_application_manager/` | El gestor (RAM). La web le manda la escena, el *launch* del robot y la pose inicial; después quita la pausa. |

En el contenedor hay **OpenCV 4.5.5** en Python (pip) y **4.5.4** en C++ (paquetes del sistema; no hay bibliotecas 4.5.5 de C++). **El clasificador Haar es el mismo fichero** en los tres sitios (md5 `a03f92a7…` en `/resources/exercises/rescue_people/`, `cv2/data/` y `/usr/share/opencv4/haarcascades/`), y `detectMultiScale` funciona igual en 4.5.4 y 4.5.5. Además hay `colcon`, `g++`, `cmake`, `cv_bridge`, `image_transport`, `tf2_geometry_msgs`, `geographic_msgs`, **GeographicLib** y `as2_motion_reference_handlers` (C++).

**Lanzado desde la web** ✔ (comprobado el 2026-11-29): el gestor ejecuta `quadrotor.launch.py x:=0 y:=0 z:=1.45 … entity:=drone` (el dron aparece **sobre la plataforma verde**) y abre además `gz sim -g` con la vista `visualization/rescue_people.config`. El mundo queda **en pausa** (reloj en 0) hasta que se pulsa play. Los procesos usan el **RMW por defecto (Fast DDS)**: nuestros nodos no deben fijar `RMW_IMPLEMENTATION`.

**Lanzarlo sin la web** (solo si el usuario lo pide): `tools/sim_local.sh` hace lo mismo que el gestor: lanza el mundo, después el dron (por defecto en 0, 0, 1.4, sobre la plataforma) y quita la pausa con `gz service … /world/default/control 'pause: false'`. La pose inicial que manda la web no se conoce, pero el código no debe depender de ella: la misión toma como «casa» la pose del despegue.

## 2. El mundo

El marco `earth` de Aerostack2 **coincide con el mundo de Gazebo** ✔: el dron posado da `earth = (0, 0, 1.405)`, encima de la plataforma. Se toma la convención de Gazebo, **x = Este, y = Norte (ENU)**, porque cuadra con la pista GPS (cae a 9 m del grupo de civiles). El «Norte +x, Oeste +y» de la página del ejercicio no corresponde a esta versión.

| Objeto | Pose (x, y, z, yaw) | Notas |
|---|---|---|
| Barco `boat_beacon` | (0, 0, 0, 0.785) | Plataforma **verde** de 0.9 × 0.9 m, con la superficie a ≈ 1.35 m. |
| `face1`…`face6` | (35, −35, −1.57) · (42, −40, 0.57) · (32, −39, 2.57) · (40, −34, 0) · (25, −35, 1.11) · (37, −31, −1.0) | Fijas en el mundo; **el algoritmo no las usa**, solo sirven para evaluar. |
| Océano | (0, 0, −0.02) | Plano (`Nwaves = 0`), pero **refleja el cielo**: se ve con manchas tipo nube. |

- Las personas están en un rectángulo de 17 × 9 m (x 25–42, y −31…−40), con el centro en (33.5, −35.5). La distancia mínima entre dos es **4.24 m**.
- La pista GPS cae en (E 40.6, N −29.9), a 50.5 m del barco y con rumbo 126°.

### 2.1 Cómo se ve un civil

Cada civil es un plano de 1.5 × 3 m con la textura de una silueta y una foto de cara (512 × 725 px). La textura se estira al pegarse en el plano, así que **la cara sale ×1.41 más alta de lo normal**: mide ≈ 0.40 × 0.81 m. Medido ✔ a 5 m, la cabeza ocupa 24 × 48 px, frente a 22 × 45 px previstos.

**Colores reales en la imagen ventral** ✔ (HSV de OpenCV, agrupados con k-means en capturas a 3, 10 y 20 m):

| Clase | H | S | V | Notas |
|---|---|---|---|---|
| **Agua** | 102 (95–110) | **89–112** | 131–142 | Muy estable con la altura y entre fotogramas; las «nubes» apenas mueven S y V. |
| **Cuerpo** | 59–60 | **24–26** | 125 | **No es blanco**: el material tiñe la silueta de **gris verdoso**. Se separa del agua solo con S. |
| **Cara** (piel y pelo) | 16–20 | ~100 | 80–110 | La única zona de tono cálido. Marca dónde está la cabeza. |
| **Plataforma** | 60 | alto | alto | Verde vivo a 3–10 m. **A < 0.5 m se ve oscura** (≈ 0, 100, 0), porque la tapa el propio dron. |

## 3. El dron

Modelo `quadrotor.urdf.xacro`, *namespace* **`drone`** ✔.

| Cámara | Pose respecto al dron | Imagen | HFOV | Frecuencia |
|---|---|---|---|---|
| Frontal | (0, 0, 0), sin giro | 320 × 240, `rgb8` | 1.0297 rad (59°) | 30 Hz |
| **Ventral** | (0, 0, 0), pitch 1.57: mira hacia abajo | 320 × 240, `rgb8` | 1.0297 rad (59°) | 30 Hz |

**Geometría de la cámara ventral, comprobada** ✔:

- **El centro de la imagen es la vertical del dron.** Con el dron encima de la plataforma, su centroide cae en (159.8, 120.3) a 3.65 m, en (159.2, 120.7) a 8.75 m y en (160.5, 119.0) a 1.54 m.
- **Focal:** 283–285 px medida con el área de la plataforma, frente a 282.8 px calculados.
- **Orientación con yaw = 0:** **arriba en la imagen = delante del dron (+x)** e **izquierda = +y**. Al mover el dron +2 m en x, la plataforma baja 116 px; al moverlo +2 m en y, se va a la derecha. Por eso $x_{cuerpo} = -(v - c_y)\,h/f$ y $y_{cuerpo} = -(u - c_x)\,h/f$.
- **Inclinación:** en crucero (≤ 1.3 m/s) la media es 1.3° y el máximo 6.5° en los arranques. A 10 m, 1.3° desplaza la vertical 0.23 m. **Medido en la Fase 2:** el error de suponer el dron nivelado es 1.06·h·tan(pitch) (correlación 0.99); con morro abajo, la cámara mira hacia atrás. `proyeccion.hpp` usa la actitud completa, con 0.04 m de error medio.

| Altura | Huella | cm/px | Cuerpo (px) | Cara (px) | Plataforma (px) |
|---|---|---|---|---|---|
| 3 m | 3.4 × 2.5 m | 1.1 | 141 × 282 | 37 × 76 | 84 |
| 4 m | 4.5 × 3.4 m | 1.4 | 106 × 212 | 28 × 57 | 63 |
| 5 m | 5.7 × 4.2 m | 1.8 | 84 × 169 | 22 × 45 | 50 |
| 8 m | 9.1 × 6.8 m | 2.8 | 53 × 106 | 14 × 28 | 31 |
| 10 m | 11.3 × 8.5 m | 3.5 | 42 × 84 | 11 × 22 | 25 |
| 15 m | 17.0 × 12.7 m | 5.3 | 28 × 56 | 7 × 15 | 16 |
| 20 m | 22.6 × 17.0 m | 7.1 | 21 × 42 | 5 × 11 | 12 |

A 20 m caben 5 de los 6 civiles en una sola imagen (`datos/capturas/civiles_h20.png`).

**Vuelo (control de posición del HAL)** ✔:

| Medida | Valor |
|---|---|
| Velocidad horizontal máxima | **1.3 m/s**, el límite del controlador en modo posición. 45 m cuestan 42 s. |
| Velocidad vertical máxima | 1.0 m/s |
| Error de altura en reposo | **≈ −0.1 m** (control P sin integral: 9.89 m al pedir 10). |
| Aterrizaje desde 3 m | 7.3 s. Queda en z = 1.405, encima de la plataforma. |
| Batería | **No hay** topic ni plugin. La misión no incluye recarga. |

## 4. Interfaz ROS 2 ✔

| Topic / servicio | Tipo | QoS / marco | Uso |
|---|---|---|---|
| `/drone/ventral_cam/image_raw` | `sensor_msgs/Image` (`rgb8`) | *best effort* | Buscar. **No hay `camera_info`**: se usan f = 283, c = (160, 120). |
| `/drone/frontal_cam/image_raw` | `sensor_msgs/Image` (`rgb8`) | *best effort* | Opcional. |
| `/drone/self_localization/pose` | `PoseStamped` | *best effort*, `earth` | Pose (también `/drone/ground_truth/pose`). |
| `/drone/self_localization/twist` | `TwistStamped` | *best effort*, `drone/base_link` | Velocidad en el marco del cuerpo. |
| `/drone/motion_reference/pose` · `/twist` | `PoseStamped` · `TwistStamped` (publicar) | | Referencias de posición y de velocidad. |
| `/drone/platform/info` | `as2_msgs/PlatformInfo` | | `armed`, `offboard`, `status.state` (0 desarmado, 1 en tierra, 2 despegando, 3 volando, 4 aterrizando). |
| `/drone/platform/state_machine_event` | `as2_msgs/srv/SetPlatformStateMachineEvent` | | ARM 0, DISARM 1, TAKE_OFF 2, TOOK_OFF 3, LAND 4, LANDED 5. |
| `/webgui/image_debug_left` · `_right` | `sensor_msgs/Image` (publicar) | | Depuración en la web. |

- La IMU se publica en `/gz/drone/imu`, fuera del *namespace*. Roll y pitch salen también de la orientación de `self_localization/pose`.
- **No hay comportamientos de Aerostack2** (avisa «Trajectory generator service not found»). El despegue y el aterrizaje se hacen como el HAL: armar, pasar a *offboard*, mandar el evento TAKE_OFF, enviar referencias de posición y después TOOK_OFF. Para aterrizar: LAND, bajar en velocidad, LANDED y desarmar.
- En C++, `as2_motion_reference_handlers` (`PositionMotion`, `SpeedMotion`, `SpeedInAPlaneMotion`) hace lo mismo que el HAL.

**GPS.** El mundo no tiene `<spherical_coordinates>`, así que no hay GPS simulado. El origen GPS es el barco (40°16'48.2" N, 3°49'03.5" W) y la conversión se hace con `GeographicLib::LocalCartesian`. Coordenadas de referencia de cada civil:

| Civil | Local (E, N) | GPS |
|---|---|---|
| 1 | (35, −35) | 40°16'47.07" N, 3°49'02.02" W |
| 2 | (42, −40) | 40°16'46.90" N, 3°49'01.72" W |
| 3 | (32, −39) | 40°16'46.94" N, 3°49'02.15" W |
| 4 | (40, −34) | 40°16'47.10" N, 3°49'01.81" W |
| 5 | (25, −35) | 40°16'47.07" N, 3°49'02.44" W |
| 6 | (37, −31) | 40°16'47.19" N, 3°49'01.93" W |

## 5. Cómo se ejecuta el código

1. **Web de Unibotics (editor).** Fichero único con `#define USER_NODE` y `class UserNode : rclcpp::Node`. Sirve para la entrega final.
2. **Paquete propio en el contenedor (para desarrollar).** **El usuario levanta la simulación desde la web** (simulador local, play) y la sigue por las cámaras. `tools/sim_local.sh` solo se usa si lo pide expresamente. Después se copia `ros2_ws/` al contenedor con `docker cp`, se compila con `colcon build` y se ejecuta con `ros2 run`. Las sondas de Python de `tools/sondas/` se ejecutan igual (`docker cp` y `python3`).

## 6. Primeros datos de reconocimiento facial (Fase 0)

Prueba rápida con OpenCV 4.5.5 del contenedor sobre las capturas reales (`haarcascade_frontalface_default`, `scaleFactor` 1.05, `minNeighbors` 3):

| Entrada | Resultado |
|---|---|
| Imagen entera, sin preproceso, a 3–15 m | **No encuentra la cara de face1** (derecha en la imagen) a ninguna altura, y da **falsos positivos sobre el agua** (1–3 por imagen al ampliar ×2). |
| ROI de la cabeza (mancha sin agua + piel), sin corregir el estiramiento | 0 detecciones a 3, 4 y 5 m, con ampliación ×1, ×2 y ×3. |
| ROI de la cabeza **encogida ×0.71 en vertical** y ampliada ×2–3 | **Detecta la cara a 4 y 5 m.** A 3 m la cabeza sale cortada por el borde. |

Esto confirma lo que proponía el plan: segmentar, recortar, corregir la proporción y ampliar. El ajuste fino y la comparación con LBP y DNN son la Fase 2.
