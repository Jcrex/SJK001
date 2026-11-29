# Plan · Rescue People con C++, ROS 2 y OpenCV

Objetivo: un dron sale del barco, busca a los civiles en el agua, reconoce cada cara, guarda su posición (en la imagen, en metros locales y en GPS) sin contar dos veces a nadie, y vuelve a la plataforma verde del barco a aterrizar. **La simulación no tiene batería, así que no hay recarga** (decisión del 2026-11-29): la misión termina al aterrizar.

Los datos del simulador en los que se basa este plan están en [`ENTORNO.md`](ENTORNO.md).

---

## 1. Misión: máquina de estados

```
 EN_BARCO ──despegar──▶ DESPEGUE ──h = h_busq──▶ TRANSITO ──llega a la pista GPS──▶ BARRIDO
 (plataforma                                                                          │  ▲
  verde)                                                            candidato nuevo   │  │ registrado o descartado
                                                                                      ▼  │
 FIN ◀── ATERRIZAJE ◀── APROX_BARCO ◀── REGRESO ◀── barrido completo           APROXIMACION ──▶ CONFIRMACION
 (informe)              (servo visual    (ir a la      o tiempo máximo          (centrar y bajar   (Haar en la ROI
                         sobre el verde)  pose del barco)                        a h_conf)          enderezada)
```

| Estado | Qué hace | Termina cuando |
|---|---|---|
| `DESPEGUE` | Arma el dron y sube a `h_busq` (≈ 10–12 m) sobre el barco | Altura alcanzada (±0.3 m) |
| `TRANSITO` | Vuela en línea recta a la pista GPS (E 40.6, N −29.9), ya convertida a coordenadas locales | Distancia < 1 m |
| `BARRIDO` | Recorre un patrón de búsqueda alrededor de la pista y segmenta cada fotograma | Hay un candidato sin registrar en la imagen, o el patrón termina |
| `APROXIMACION` | Lleva el candidato al centro de la imagen (servo visual) y baja a `h_conf` (≈ 4 m) | Candidato centrado (< 10 px) y a la altura buscada |
| `CONFIRMACION` | Endereza la ROI y pasa Haar en *N* fotogramas seguidos; si hace falta, compara puntos de interés | *k* de *N* fotogramas con cara → civil; ninguno → objeto descartado |
| `REGRESO` | Sube a `h_busq` y vuelve a la pose guardada del barco | Encima del barco |
| `APROX_BARCO` | Servo visual sobre la mancha verde (0, 255, 0) y bajada | Plataforma centrada a < 1 m de altura |
| `ATERRIZAJE` / `FIN` | Aterriza en la plataforma, desarma y publica el informe de la misión (civiles con coordenadas) | Dron en tierra |

**Condiciones de seguridad, válidas en cualquier estado:**

- Se pierde la imagen o la pose más de 1 s: el dron se queda quieto.
- Tiempo máximo de misión.

**Cuándo termina la búsqueda.** El número de civiles **no se conoce de antemano**: en este mundo son 6, pero no se debe dar por sabido. La búsqueda termina cuando el patrón ha cubierto toda la zona. El contador de civiles solo sirve para informar.

---

## 2. Percepción: limpiar el agua y trabajar con submatrices

La idea de partida es que **casi toda la imagen es agua de un color conocido**. Si se quita el agua, quedan unas pocas manchas (las submatrices), y la parte cara del proceso (enderezar la imagen, Haar y puntos de interés) solo se hace sobre ellas.

```
imagen BGR 320×240
  │ 1. HSV + máscara de agua (H 95–110, S 80–125, V 120–150; medido) ──▶ invertir = "no agua"
  │ 2. morfología: abrir (quita brillos sueltos) y cerrar (une el cuerpo)
  │ 3. connectedComponentsWithStats ──▶ manchas: caja, área, centroide
  │ 4. clasificar cada mancha por color, área esperada a la altura h y forma
  │       ├─ verde (H≈60, S alto)      ──▶ PLATAFORMA (aterrizaje)
  │       ├─ gris verdosa (S < 45), alargada, área ≈ 1.95·(f/h)² px ──▶ CANDIDATO A CIVIL
  │       └─ el resto (barco, espuma, bordes) ──▶ descartar
  │ 5. por cada candidato (submatriz):
  │       a. orientación: momentos de 2.º orden → ángulo del eje largo
  │       b. sentido: la piel dentro de la mancha marca la cabeza
  │       c. warpAffine: girar la ROI con la cabeza arriba, encoger ×0.71 en vertical y ampliar si la cara mide < 30 px
  │       d. equalizeHist + Haar detectMultiScale solo en la mitad de la cabeza
  │       e. (si hace falta) ORB/AKAZE en la cara para afinar o reconocer a la persona
  ▼
detecciones: (u, v) de la cara en la imagen, ángulo, puntuación
```

### 2.1 Máscara de agua (segmentación por color)

- **Medido en la Fase 0** (ENTORNO §2.1): el agua tiene H 102 (95–110), S 89–112 y V 131–142, muy estable entre 3 y 20 m aunque refleje el cielo. La máscara empieza en H ∈ [95, 110], S ∈ [80, 125] y V ∈ [120, 150]. La Fase 1 la ajusta con más capturas.
- **El cuerpo no es blanco: es gris verdoso** (H 59, **S ≈ 25**, V 125), así que se separa del agua solo con la saturación. La cara tiene H 16–20, y la plataforma H 60 con S alta. Basta con umbrales; no hace falta aprendizaje.
- Opcional, si el agua cambia mucho de un fotograma a otro: un modelo adaptativo (media y desviación del agua actualizadas con los píxeles que quedan fuera de las manchas).

### 2.2 Submatrices (segmentación por objeto)

- `cv::connectedComponentsWithStats` da cada mancha con su caja, su área y su centroide en una sola pasada.
- **Filtro por tamaño según la altura.** El área esperada de un civil es ≈ 1.95·(f/h)² px: ~1550 px a 10 m y ~690 px a 15 m. Así se descartan la espuma y los objetos grandes, y la altura viene de la pose del dron.
- **Forma.** La caja mínima girada (`minAreaRect`) debe tener una proporción de ≈ 2 : 1. Se mide también qué parte de la mancha tiene S baja (cuerpo).
- La ROI se recorta con un margen del 20 % para no cortar la cabeza.

### 2.3 Enderezar la ROI y buscar la cara

- **Ángulo:** $\theta = \tfrac12\,\mathrm{atan2}(2\mu_{11},\ \mu_{20}-\mu_{02})$ con `cv::moments` de la máscara. Da el eje largo del cuerpo con una duda de 180°.
- **Sentido:** el centroide de los píxeles de tono cálido (H < 35: piel y pelo) cae del lado de la cabeza. Si no está claro, se prueban θ y θ + 180°.
- **Corregir el estiramiento:** se encoge la ROI ×0.71 en vertical para que la cara recupere su proporción (ver ENTORNO §2.1).
- **Haar** (`haarcascade_frontalface_default.xml`, el del ejercicio) sobre la mitad de arriba de la ROI enderezada, con `minSize` según la altura. Hay que **medir** `scaleFactor` (1.05–1.2) y `minNeighbors` (3–6).
- **Plan B**, si Haar falla con estas caras: probar `lbpcascade_frontalface` (más rápido) o el detector DNN `res10_300x300_ssd` del módulo `dnn` de OpenCV 4.5 (más robusto al giro). Se comparan en la Fase 2.

### 2.4 Puntos de interés (solo si hace falta más precisión)

Se usan en tres casos, y solo dentro de la ROI:

1. **Afinar el centro de la cara** cuando la caja de Haar baila entre fotogramas: centroide de los puntos ORB dentro de la caja.
2. **Saber quién es cada persona.** Se guardan los descriptores ORB/AKAZE de cada cara registrada. Si dos detecciones caen cerca, la comparación de descriptores decide si son la misma persona. Así se evita contar dos veces a alguien aunque la posición tenga error.
3. **Seguir la cara entre fotogramas** en `APROXIMACION` (flujo óptico o emparejamiento) sin repetir Haar en cada fotograma.

### 2.5 Coste: ¿merece la pena recortar?

La imagen es pequeña (320 × 240), así que una pasada de Haar por la imagen entera ya es barata. La ganancia de las submatrices **no es tanto de velocidad como de robustez**:

- Haar tendría que pasarse por la imagen entera en 8–12 giros para encontrar caras giradas. Con el recorte se pasa una vez por ROI, ya enderezada.
- Los falsos positivos sobre el agua desaparecen, porque Haar no la ve nunca.
- La escala se fija con la altura, así que no se recorre toda la pirámide de escalas.

En la Fase 2 se medirán los milisegundos por fotograma de las tres opciones (imagen entera sin girar, imagen entera con giros y ROI enderezada) y la tasa de aciertos y falsos positivos de cada una.

---

## 3. Geometría: de píxel a metros y a GPS

Como **el centro de la imagen (cx, cy) = (160, 120) es la vertical del dron**, con el dron nivelado a altura *h* sobre el agua:

```math
\begin{aligned}
x_{cuerpo} &= -\frac{(v - c_y)\,h}{f} &&\text{(hacia delante)}\\
y_{cuerpo} &= -\frac{(u - c_x)\,h}{f} &&\text{(hacia la izquierda)}\\
\begin{bmatrix}E\\N\end{bmatrix} &= \begin{bmatrix}E_d\\N_d\end{bmatrix} + R(\psi)\begin{bmatrix}x_{cuerpo}\\y_{cuerpo}\end{bmatrix}
\end{aligned}
```

- Hay que **comprobar los signos y el giro de los ejes de la imagen** respecto al cuerpo en la Fase 0. Para ello se pone el dron encima de la plataforma verde, cuya posición se conoce, y se mueve en +x y en +y.
- *h* es la altura **sobre el agua**, que es **directamente la *z* de `earth`** ✔: el marco `earth` es el mundo de Gazebo, con el agua en z = 0, y el dron posado en la plataforma da z = 1.405. Los signos y ejes de arriba están **comprobados** (ENTORNO §3): arriba en la imagen es +x del cuerpo e izquierda es +y.
- **Inclinación:** se usa el rayo completo $K^{-1}[u, v, 1]^T$ girado con roll, pitch y yaw (de la IMU o de la pose) y se corta con el plano z = 0. Esto es necesario cuando se mide en movimiento.
- **GPS:** `GeographicLib::LocalCartesian` con origen en el barco (40°16'48.2" N, 3°49'03.5" W) da latitud y longitud. También se pueden dar las coordenadas UTM (zona 30N) con `UTMUPS`.
- **Registro sin repetir:** cada civil se guarda con su posición, su número de observaciones y sus descriptores. Una detección a menos de **2 m** de un civil ya registrado (la separación mínima entre civiles es 4.24 m) se suma a ese civil y actualiza la media de su posición. Si no hay ninguno cerca, se crea uno nuevo. En caso de duda, deciden los descriptores (§2.4).

Para cada civil se guarda: id, (u, v) en el fotograma de confirmación, (E, N) local, latitud y longitud, hora, altura de la medida, número de observaciones y una miniatura de la cara.

---

## 4. Control del dron

- **Posición** (`motion_reference/pose`) en `TRANSITO`, `BARRIDO` y `REGRESO`, siguiendo puntos de paso.
- **Velocidad** (`motion_reference/twist`) en los servos visuales: un PI sobre el error en píxeles pasado a metros, $e = (u - c_x, v - c_y)\cdot h/f$, con saturación y zona muerta. Es la experiencia del PID del proyecto 1, ahora en 2D, y con la altura como tercer eje.
- **Patrón de búsqueda.** Una espiral cuadrada o un barrido en zigzag (*lawnmower*) alrededor de la pista GPS, con calles separadas `0.8 × huella` (≈ 7 m a 10 m de altura). Se cubre una zona de ~40 × 40 m. El yaw se mantiene fijo (modo *heads free*) para simplificar la proyección.
- **Velocidad de barrido.** En modo posición el controlador la limita a **1.3 m/s** (Fase 0: 45 m en 42 s). Para ir más rápido se usa el modo velocidad (`motion_reference/twist`) con el patrón como guía. A 10 m y 2 m/s cada fotograma avanza 6.7 cm (2 px), y un cuerpo de 3 m se ve en ~40 fotogramas. Se ajusta en la Fase 4.
- **Altura:** el control P deja un error de ≈ −0.1 m en reposo. Se usa la *z* medida, nunca la pedida.
- **Aterrizaje.** Servo visual sobre la plataforma verde mientras se baja por tramos: la plataforma ocupa 25 px a 10 m y 84 px a 3 m.

---

## 5. Telemetría y análisis

El nodo escribe un CSV por vuelo en `logs/`, como en el proyecto 1, con esta información en cada fotograma:

- Tiempo, estado, pose (E, N, h, roll, pitch, yaw) y velocidad.
- Número de manchas, candidatos y caras encontradas.
- Milisegundos de cada etapa: máscara, componentes, enderezado, Haar y descriptores.

Además guarda un **JSON con los civiles** registrados.

Herramientas de análisis previstas (`tools/`):

| Herramienta | Qué hace |
|---|---|
| `mapa_vuelo.py` | Dibuja la trayectoria, la zona cubierta y las detecciones sobre el mapa, junto a la posición real de los civiles (sacada del `.world`, **solo para evaluar**). |
| `informe_vuelo.py` | Calcula las métricas: civiles encontrados de 6, error de posición en metros (media y máximo), falsos positivos, duplicados, tiempo de misión y ms por fotograma. |
| `calibrar_agua.py` | Saca histogramas HSV de fotogramas guardados para fijar los umbrales de la máscara. |
| `vuelo.sh` | Copia `ros2_ws` al contenedor, compila, lanza el nodo y recoge los logs (como `vuelta.sh` en el proyecto 1). |

---

## 6. Organización del código

```
ros2_ws/src/rescue_drone/            paquete ament_cmake
├── include/rescue_drone/
│   ├── segmentacion.hpp     máscara de agua, manchas y su clasificación   (sin ROS)
│   ├── caras.hpp            orientación, enderezado, Haar y descriptores  (sin ROS)
│   ├── proyeccion.hpp       píxel → cuerpo → ENU → GPS (GeographicLib)     (sin ROS)
│   ├── registro.hpp         civiles sin repetir                           (sin ROS)
│   ├── patron.hpp           puntos de paso del barrido                     (sin ROS)
│   └── mision.hpp           máquina de estados
├── src/                     lo mismo + rescue_node.cpp (rclcpp, cv_bridge, as2)
├── test/                    gtest sobre las imágenes sintéticas de datos/texturas
├── config/params.yaml       umbrales HSV, alturas, velocidades, patrón y GPS del barco
└── launch/rescue.launch.py
```

Lo que no depende de ROS va en una biblioteca aparte, para **probarlo sin simulador**. El generador de imágenes sintéticas (en `test/`) pega las texturas giradas sobre `waterlow.png` a la escala de cada altura. Con él se mide qué parte de las caras encuentra Haar según la altura y el giro antes de volar.

---

## 7. Fases

| Fase | Contenido | Entregable / medida |
|---|---|---|
| **0. Reconocimiento** ✔ *(2026-11-29)* | `tools/sim_local.sh` (mundo y dron sin la web), sonda de topics y vuelo de reconocimiento (`tools/sondas/`): ejes, centro y focal de la cámara, colores, velocidades, despegue y aterrizaje. Prueba rápida de Haar. | ENTORNO.md comprobado; 13 capturas a 3–20 m en `datos/capturas/`; `logs/fase0_vuelo_telemetria.csv`. |
| **1. Segmentación** ✔ *(2026-11-29)* | Calibrar la máscara de agua con capturas reales. Componentes conexas, filtro por área según la altura y clasificación (civil, plataforma, otro). | Capturas: 11/11 civiles enteros, 0 falsos positivos. **En vivo (barrido a 12 m, 10 497 fotogramas):** 6/6 civiles vistos, 0 detecciones falsas, error de posición de 0.11–0.22 m (por un desfase de 170 ms entre la pose y la imagen, ya corregido), 1.1 ms por fotograma (§9). |
| **2. Caras** | Enderezado, corrección ×0.71 y Haar en la ROI. Comparar con la imagen entera y con los planes B (LBP, DNN). Altura máxima a la que se confirma la cara. | Tabla de aciertos según la altura y el giro (sintética y real). ms por etapa. Elegir `h_conf`. |
| **3. Geometría y registro** | Píxel → ENU → GPS con la corrección de inclinación. Registro sin repetir. Validar sobre la plataforma y sobre los civiles. | Error de posición < 0.5 m. Cero duplicados al pasar dos veces. |
| **4. Misión completa** | Máquina de estados, patrón de búsqueda, servo visual, regreso y aterrizaje en la plataforma verde. | 6 de 6 civiles, error medio, tiempo de misión, aterrizaje a < 0.3 m del centro. |
| **5. Robustez** | Mover los civiles (copia del `.world` con posiciones aleatorias) y cambiar la pista GPS y la altura. Repetir *N* misiones. | Fiabilidad sobre *N* misiones (como las tandas del proyecto 1). |
| **6. Cierre** | Ajuste de parámetros con barridos, documentación y vídeo. Versión en un solo fichero para la web si la entrega lo pide. | README con resultados, ESTUDIO con figuras. |

---

## 8. Riesgos y preguntas abiertas

- **Haar con caras pintadas en un plano, estiradas y vistas desde arriba.** Sigue siendo el mayor riesgo. **La Fase 0 lo confirma:** sobre la imagen entera no encuentra la cara ni con ella derecha, y da falsos positivos en el agua. En la ROI encogida ×0.71 y ampliada ×2–3 sí la detecta a 4–5 m (ENTORNO §6). La Fase 2 lo mide en serio y compara con los planes B (§2.3).
- **El color del agua:** la Fase 0 la ve estable. La máscara adaptativa (§2.1) queda como reserva.
- ~~Marco de referencia y origen del despegue~~: resuelto en la Fase 0 (`earth` = mundo de Gazebo, ENU, agua en z = 0).
- **Pose inicial:** confirmado por el usuario desde la web: el dron aparece sobre la plataforma verde del barco. Aun así, la misión guarda como «casa» la pose del despegue.
- ~~Batería y recarga~~: la simulación no tiene batería, así que se omiten la recarga y el regreso por batería baja (decisión del usuario, 2026-11-29).
- **«Volver a trabajar si se requiere»:** hay que decidir la interfaz (un servicio `~/nueva_mision` con la zona o la pista GPS) y si la segunda misión debe saltarse los civiles ya registrados.
- **Entrega:** ¿paquete propio o fichero único en el editor de Unibotics? No cambia el diseño, solo el empaquetado final.

---

## 9. Resultados · Fase 1 (segmentación)

**Código** (`ros2_ws/src/rescue_drone/`):

| Fichero | Qué hace |
|---|---|
| `segmentacion.{hpp,cpp}` | Biblioteca sin ROS. Usa tres máscaras HSV (agua, cuerpo y verde) y una de piel. Invierte la del agua y le aplica una apertura 3×3. Después saca las componentes conexas y, dentro de la caja de cada mancha, mide las fracciones de cuerpo, piel y verde, el eje (momentos) y el alargamiento (`minAreaRect`), y la cabeza (centroide de la piel). Con eso clasifica en civil, plataforma u otro, usando el área esperada a la altura *h*. |
| `proyeccion.hpp` | Píxel ↔ (E, N), con el dron nivelado. |
| `evaluacion.{hpp,cpp}`, `evaluar_segmentacion.cpp` | Compara con la verdad proyectada desde el `.world` (`tools/verdad_capturas.py`, solo para medir). |
| `segmentacion_node.cpp` | Nodo **pasivo** (no manda nada al dron). Publica la imagen anotada en `/webgui/image_debug_right` y la máscara en `_left`. Escribe CSV por fotograma y por mancha (con E y N estimados) y guarda un fotograma cada 2 s con su pose. |
| `test/test_segmentacion.cpp` | 5 pruebas gtest: las capturas reales, la plataforma en la vertical del dron, un civil sintético girado de 0 a 330° a 8, 12 y 16 m, solo agua, y la proyección ida y vuelta. |

**Decisiones:**

- **El cuerpo se segmenta por su propio color** (H 50–70, S 15–45), además de quitar el agua. Así el barco (gris neutro, S ≈ 0, y oscuro) no se confunde con un civil aunque sea alargado.
- **La dirección de la cabeza** se toma del centroide de la mancha al centroide de la piel. No hace falta resolver la duda de 180° del eje de momentos.
- **Una mancha que toca el borde** solo se descarta si es demasiado grande. Los trozos de un civil cortado cuentan como fragmentos, no como falsos positivos: la misión los confirma al acercarse.

**Resultado sin simulador** (`tools/compilar.sh test`, 13 capturas de la Fase 0, OpenCV 4.5.4 en C++, Release):

| Medida | Valor |
|---|---|
| Civiles enteros encontrados | **11 / 11** (de 8 a 20 m) |
| Falsos positivos | **0** |
| Plataforma | **4 / 4**, centro a < 3 px de la vertical del dron |
| Error de posición del centroide | ≤ 0.24 m |
| Error de la dirección de la cabeza | ≤ 5.1° en capturas reales; < 20° en los 36 casos sintéticos |
| Tiempo | **0.55–0.8 ms por fotograma a 8–20 m**; 1–2 ms a 3–5 m; 5 ms con el barco llenando la imagen a 3 m |

**En vivo** (2026-11-29, simulación lanzada por el usuario desde la web). `tools/vuelo.sh barrido` hizo un zigzag a 12 m: 4 calles de 40 m alrededor de la pista GPS, a 1.3 m/s. Duró 338 s, y el dron despegó y aterrizó en la plataforma. El nodo segmentó **todos** los fotogramas (`tools/analizar_vuelo.py`):

![Mapa de detecciones del barrido](img/fase1_mapa_detecciones.png)

| Medida | Valor |
|---|---|
| Fotogramas | 10 497 a 30.3 Hz; **1.08 ms de media**, 7.4 ms en el p99 y 17 ms como máximo (con el barco llenando la imagen a poca altura). El presupuesto es de 33 ms. |
| Civiles vistos | **6 / 6**, cada uno entero en 244–290 fotogramas |
| Detecciones de civil a > 2 m de un civil real | **0** de 1561 |
| Error de posición (E, N) | **0.11–0.22 m de media** por civil, p95 ≤ 0.27 m |
| Evaluación de los 173 fotogramas guardados | 22/22 civiles enteros, 0 falsos positivos, 30/30 plataforma, cabeza ≤ 6° |
| Manchas «otro» lejos del barco | 469. Todas tocan el borde y son casi solo piel: cabezas cortadas, bien descartadas. |

**Hallazgo: desfase pose–imagen de ~170 ms.** El error no era aleatorio: iba **solo en la dirección de vuelo**, con +0.2 m en la calle hacia el Este y −0.15 m en la calle hacia el Oeste. El ajuste ΔE = 0.02 + 0.17–0.19·v_E dice que la última pose recibida va unos 5 fotogramas por delante de la imagen. Descontado eso, el sesgo es de **0.02 m**. **Corregido:** el nodo guarda un historial de poses (`HistorialPoses`) y usa la pose interpolada en el sello de la imagen. También registra el desfase medido (`desfase_pose_ms`). Queda por comprobarlo en el próximo vuelo.

Los 17 fotogramas del barrido con civiles enteros están en `datos/capturas_barrido12/` y forman parte de las pruebas: 7 gtest pasan.
