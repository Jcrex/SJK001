# Estudio del entorno · Rescue People

Datos sacados de la imagen `jderobot/robotics-backend:latest` (inspeccionada el 2026-11-29 con un contenedor desechable) y de la [página del ejercicio](https://jderobot.github.io/RoboticsAcademy/exercises/Drones/rescue_people). Lo marcado **[verificar]** sale de la configuración y hay que confirmarlo con el simulador en marcha (Fase 0 del plan).

## 1. Ficheros del ejercicio dentro de la imagen

| Ruta | Qué es |
|---|---|
| `/opt/jderobot/Launchers/rescue_people.launch.py` | Lanza Gazebo (`gz_sim`, servidor) con el mundo y el puente de `/clock`. El dron y Aerostack2 los añade el gestor de Robotics Academy al pulsar play. |
| `/opt/jderobot/Scenes/rescue_people_harmonic.world` | Mundo: sol, 6 caras, barco y océano (75 líneas). |
| `/home/ws/install/custom_robots/share/custom_robots/bridges/rescue_people.yaml` | Puente Gazebo↔ROS 2: IMU, TF, batería, `cmd_vel`, armado y las dos cámaras con su `camera_info`. |
| `/home/ws/src/CustomRobots/drone_assets/models/` | Modelos `face1`…`face6`, `boat_beacon`, `ocean`, `quadrotor_dual_cam`. |
| `/home/ws/src/jderobot_drones/` | `drone_wrapper.py` (el HAL de Python), `launch/as2_default_gazebo_sim.launch.py`, `sim_config/gzsim/as2_config.yaml` y `world.json`. |
| `/home/drones_ws/install/` | Aerostack2 completo: `as2_platform_gazebo`, `as2_state_estimator`, `as2_motion_controller`, `as2_motion_reference_handlers` (C++), `as2_msgs`… |
| `/resources/exercises/rescue_people/haarcascade_frontalface_default.xml` | Clasificador Haar de caras frontales que propone el ejercicio. |
| `/home/ws/src/common_interfaces_cpp/` | HAL genérico en C++ (cámara, odometría, WebGUI). No trae el HAL de drones: en C++ se trabaja con ROS 2 directamente. |

Herramientas disponibles para compilar en C++: `colcon`, `g++`, `cmake`, OpenCV **4.5.4**, `cv_bridge`, `image_transport`, `tf2_geometry_msgs`, `geographic_msgs` y **GeographicLib** (`UTMUPS.hpp`, `LocalCartesian.hpp`), con lo que la conversión GPS↔metros no necesita código propio.

## 2. El mundo

Gazebo usa ejes **x = Este, y = Norte, z = arriba** (ENU), con el origen en el barco **[verificar el sentido con el dron]**.

| Objeto | Pose (x, y, z, yaw) | Notas |
|---|---|---|
| Barco `boat_beacon` | (0, 0, 0, 0.785) | Plataforma **verde** de 0.9 × 0.9 m a **1.3 m** de altura, color `ambient/diffuse = 0 1 0` (RGB 0,255,0; HSV de OpenCV ≈ 60, 255, 255). |
| `face1` | (35, −35, 0, −1.57) | |
| `face2` | (42, −40, 0, 0.57) | |
| `face3` | (32, −39, 0, 2.57) | |
| `face4` | (40, −34, 0, 0) | |
| `face5` | (25, −35, 0, 1.11) | |
| `face6` | (37, −31, 0, −1.0) | |
| Océano | (0, 0, −0.02) | Malla con *shader* de olas Gerstner, pero `Nwaves = 0`: el agua es **plana**. Textura `waterlow.png`: RGB medio (83, 130, 153), σ ≈ 17; HSV de OpenCV ≈ (100, 117, 153). |

- Las personas están en un rectángulo de **17 × 9 m** (x 25–42, y −31…−40), con el centro en (33.5, −35.5). La distancia mínima entre dos de ellas es **4.24 m**.
- **Las posiciones son fijas en el mundo**, no aleatorias. El algoritmo **no debe usarlas**: buscará a partir de la pista GPS. Solo sirven como referencia para medir el error de las detecciones.
- La pista GPS del enunciado cae en (E 40.6, N −29.9), a 50.5 m del barco y con rumbo 126°. El centro real del grupo está a ~9 m de ese punto, así que la pista solo dice dónde **empezar** a buscar.

### 2.1 Cómo es un civil

Cada civil es un **plano horizontal de 1.5 × 3 m** con una textura RGBA de 512 × 725 px: una **silueta blanca** (cuerpo con brazos y piernas abiertos) y una **foto de cara a color** en la parte de arriba. El resto de la textura es transparente.

| Medida | En la textura | En el mundo |
|---|---|---|
| Parte opaca | 43 % de la textura | ≈ 1.95 m² |
| Blanco puro (cuerpo) | 37 % | ≈ 1.65 m² |
| Cara (piel y pelo) | ≈ 135 × 195 px | **≈ 0.40 × 0.81 m** |

Tres consecuencias para la visión:

1. **La cara sale estirada en vertical ×1.41.** La textura (512 × 725, proporción 0.71) se pega en un plano de proporción 0.5. Una cara normal (≈ 1 : 1.4) queda en ≈ 1 : 2. El clasificador Haar se entrenó con caras de proporción normal, así que conviene **encoger la ROI en vertical ×0.71** antes de pasarla.
2. **Cada civil está girado** (yaw de −1.57 a 2.57 rad). Haar frontal solo tolera unos ±15° de giro en el plano: hay que **enderezar la ROI** antes de buscar la cara.
3. **El cuerpo es blanco y alargado sobre agua azul.** Es mucho más fácil de encontrar que la cara y se ve desde más alto. Su eje largo da la orientación, y el lado donde está la piel indica dónde está la cabeza.

Las texturas están copiadas en `datos/texturas/` para hacer pruebas sin el simulador.

## 3. El dron

Modelo de Aerostack2 `quadrotor_base` (configuración en `world.json`) con dos cámaras `hd_camera` **[verificar qué modelo carga el ejercicio: `quadrotor_dual_cam` tiene las mismas cámaras]**.

| Cámara | Pose respecto al dron | Resolución | HFOV | Frecuencia |
|---|---|---|---|---|
| Frontal | (0, 0, 0.05), sin giro | 320 × 240 | 1.0297 rad (59°) | 30 Hz |
| **Ventral** | (0, 0, −0.05), **pitch 1.57**: mira hacia abajo | 320 × 240 | 1.0297 rad (59°) | 30 Hz |

**Geometría de la cámara ventral.** Su focal es $f = 160 / \tan(1.0297/2) = 282.8$ px y su VFOV 46°. Está en el eje del dron (sin desplazamiento horizontal), así que **el centro de la imagen (160, 120) es la vertical del dron** mientras este vuela nivelado.

| Altura | Huella en el suelo | cm/px | Cuerpo (px) | Cara (px) | Plataforma (px) |
|---|---|---|---|---|---|
| 3 m | 3.4 × 2.5 m | 1.1 | 141 × 282 | 37 × 76 | 84 |
| 4 m | 4.5 × 3.4 m | 1.4 | 106 × 212 | 28 × 57 | 63 |
| 5 m | 5.7 × 4.2 m | 1.8 | 84 × 169 | 22 × 45 | 50 |
| 8 m | 9.1 × 6.8 m | 2.8 | 53 × 106 | 14 × 28 | 31 |
| **10 m** | **11.3 × 8.5 m** | 3.5 | 42 × 84 | 11 × 22 | 25 |
| 15 m | 17.0 × 12.7 m | 5.3 | 28 × 56 | 7 × 15 | 16 |
| 20 m | 22.6 × 17.0 m | 7.1 | 21 × 42 | 5 × 11 | 12 |

La ventana mínima de `haarcascade_frontalface_default` es de 24 × 24 px. Por eso:

- **El cuerpo se detecta bien a 10–15 m** (barrido rápido, huella grande).
- **La cara necesita ≤ 4–5 m**, o ampliar la ROI ×2 a unos 8 m (a costa de nitidez). Esto lleva a buscar en dos niveles: barrido alto y bajada a confirmar.
- **Inclinación.** Si el dron se inclina θ, la vertical se desplaza $h \tan\theta$: 0.87 m a 10 m con 5°. Las coordenadas se corrigen con roll y pitch, o se miden con el dron parado.

## 4. Interfaz ROS 2

El *namespace* es `drone0` en el puente y en `drone_wrapper.py`, y `drone` por defecto en el *launch* y en la página del ejercicio **[verificar con `ros2 topic list`]**.

| Topic / servicio | Tipo | Uso |
|---|---|---|
| `/<ns>/sensor_measurements/ventral_camera/image_raw` | `sensor_msgs/Image` | Imagen para buscar (la web lo llama `ventral_cam/image_raw`). |
| `/<ns>/sensor_measurements/ventral_camera/camera_info` | `sensor_msgs/CameraInfo` | Focal y centro reales (comprobar contra los 282.8 / 160 / 120 calculados). |
| `/<ns>/sensor_measurements/frontal_camera/image_raw` | `sensor_msgs/Image` | Opcional (aproximación al barco). |
| `/<ns>/self_localization/pose` y `/twist` | `PoseStamped` / `TwistStamped` | Pose y velocidad del estimador *ground truth* de Aerostack2 en el marco `earth`. |
| `/<ns>/sensor_measurements/battery` | `sensor_msgs/BatteryState` | Batería lineal, si el modelo carga el plugin **[verificar: `quadrotor_dual_cam` no lo tiene]**. |
| `/<ns>/sensor_measurements/imu` | `sensor_msgs/Imu` | Roll y pitch para corregir la proyección. |
| `/<ns>/motion_reference/pose` | `PoseStamped` (publicar) | Ir a una posición (lo que usa `set_cmd_pos`). |
| `/<ns>/motion_reference/twist` | `TwistStamped` (publicar) | Velocidad (para el servo visual). |
| `/<ns>/platform/info` | `as2_msgs/PlatformInfo` | Estado: armado, despegado, volando, aterrizando. |
| `/<ns>/platform/state_machine_event` | servicio `as2_msgs/SetPlatformStateMachineEvent` | Transiciones de despegue y aterrizaje. |
| `/webgui/image_debug_left`, `/webgui/image_debug_right` | `sensor_msgs/Image` (publicar) | Imágenes de depuración en la web. |

En C++, `as2_motion_reference_handlers` trae `PositionMotion`, `SpeedMotion` y `SpeedInAPlaneMotion`, que envuelven estos topics y fijan el modo de control.

**Control (Aerostack2).** El `pid_speed_controller` funciona con `kp = 1` en posición y `use_bypass: true`, a 30 Hz. El HAL de Python manda las posiciones en el marco `earth` (`set_cmd_pos`) y la velocidad en el marco del cuerpo. La página del ejercicio describe el control de posición como «Norte +x, Oeste +y», pero Aerostack2 usa ENU: **la Fase 0 decide cuál es el bueno.**

**GPS.** El mundo no tiene `<spherical_coordinates>`, así que el simulador no da GPS. El origen GPS es el **barco: 40°16'48.2" N, 3°49'03.5" W**. La conversión local↔GPS se hace con `GeographicLib::LocalCartesian` (origen en el barco). Como referencia, estas son las coordenadas GPS de cada civil:

| Civil | Local (E, N) | GPS |
|---|---|---|
| 1 | (35, −35) | 40°16'47.07" N, 3°49'02.02" W |
| 2 | (42, −40) | 40°16'46.90" N, 3°49'01.72" W |
| 3 | (32, −39) | 40°16'46.94" N, 3°49'02.15" W |
| 4 | (40, −34) | 40°16'47.10" N, 3°49'01.81" W |
| 5 | (25, −35) | 40°16'47.07" N, 3°49'02.44" W |
| 6 | (37, −31) | 40°16'47.19" N, 3°49'01.93" W |

## 5. Cómo se ejecuta el código

1. **Web de Unibotics (editor).** El ejercicio en C++ admite un único fichero con `#define USER_NODE` y una clase `UserNode : rclcpp::Node`. Es cómodo para la entrega, pero no para desarrollar con varios módulos y pruebas.
2. **Paquete propio en el contenedor (elegido para desarrollar).** Se lanza el ejercicio desde la web, que levanta Gazebo y Aerostack2; después se copia `ros2_ws/` al contenedor con `docker cp`, se compila con `colcon build` y se ejecuta con `ros2 run`. Es el mismo esquema que `tools/vuelta.sh` en el proyecto 1. Si la entrega tiene que ser por la web, al final se junta todo en un solo fichero.
