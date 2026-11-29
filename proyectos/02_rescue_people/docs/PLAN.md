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
| **2. Caras** ✔ *(2026-11-29)* | Enderezado, corrección ×0.71 y Haar en la ROI. Comparar con la imagen entera y con los planes B (LBP, DNN). Altura máxima a la que se confirma la cara. | En vivo (20 130 pruebas): Haar `default` 100 % a 3–8 m y 94 % a 10 m; `alt2` ≥ 99 % de 3 a 12 m. 0 falsos en las ROIs negativas. Proyección con actitud: 0.04 m. Registro: 6/6 confirmados sin duplicados (§12). |
| **3. Geometría y registro** ✔ *(con la Fase 2)* | Píxel → ENU → GPS con la corrección de inclinación. Registro sin repetir. Validar sobre la plataforma y sobre los civiles. | Error de posición < 0.5 m. Cero duplicados al pasar dos veces. |
| **4. Misión completa** ✔ *(2026-11-29, zigzag)* | Máquina de estados, patrón de búsqueda, servo visual, regreso y aterrizaje en la plataforma verde. | 6 de 6 civiles, error medio, tiempo de misión, aterrizaje a < 0.3 m del centro. |
| **5. Robustez** ✔ *(2026-11-29, 31 misiones)* | Mover los civiles (copia del `.world` con posiciones aleatorias) y cambiar la pista GPS y la altura. Repetir *N* misiones. | Fiabilidad sobre *N* misiones (como las tandas del proyecto 1). |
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

> **Corrección (Fase 2):** el diagnóstico de abajo era **equivocado**. Los sellos de pose e imagen coinciden (desfase 0 ms). El error proporcional a la velocidad lo causaba **la inclinación del dron**: para avanzar se inclina, y la proyección lo suponía nivelado. Ver §12.

**~~Hallazgo: desfase pose–imagen de ~170 ms.~~** El error no era aleatorio: iba **solo en la dirección de vuelo**, con +0.2 m en la calle hacia el Este y −0.15 m en la calle hacia el Oeste. El ajuste ΔE = 0.02 + 0.17–0.19·v_E dice que la última pose recibida va unos 5 fotogramas por delante de la imagen. Descontado eso, el sesgo es de **0.02 m**. **Corregido:** el nodo guarda un historial de poses (`HistorialPoses`) y usa la pose interpolada en el sello de la imagen. También registra el desfase medido (`desfase_pose_ms`). Queda por comprobarlo en el próximo vuelo.

Los 17 fotogramas del barrido con civiles enteros están en `datos/capturas_barrido12/` y forman parte de las pruebas: 7 gtest pasan.

---

## 10. Estrategias de búsqueda (para comparar en la Fase 4)

El zigzag de la Fase 1 es la referencia. Todas las estrategias generan los puntos de paso desde el mismo módulo (`patron.hpp`) y se comparan con las mismas métricas sobre *N* misiones:

- tiempo hasta el primer civil y hasta el último;
- distancia recorrida y cobertura;
- fotogramas en los que se ve entero cada civil;
- error de posición y civiles confirmados.

| Estrategia | Idea | Qué espera ganar | Riesgo |
|---|---|---|---|
| **Zigzag** (*lawnmower*) ✔ | Calles paralelas a 12 m, separadas 0.8 × huella | Cobertura completa y predecible. Referencia. | Lenta si los civiles están juntos (338 s para 40 × 40 m) |
| **Espiral de Arquímedes ascendente al primer contacto** *(propuesta del usuario)* | Se busca hasta el primer civil. Desde ese punto, el dron gira en una espiral r = a + bθ **mientras sube**, de modo que la huella crece con la altura (a 20 m caben 5 de los 6 civiles en una imagen). El paso *b* se adapta a la altura: b(h) = 0.8 · huella(h) / 2π. Con todos los objetos en pantalla se guardan sus **posiciones relativas**. Después se visitan en orden de vecino más cercano con mejora 2-opt, bajando a `h_conf` en cada uno para reconocer la cara. | Encontrar el grupo entero pronto, porque los civiles suelen estar juntos. Recorrido corto. | Que un civil quede fuera de la espiral. Error de posición mayor a más altura (inclinación y menos px/m). Se mide cuándo cortar la espiral: sin candidatos nuevos en una vuelta completa, o al llegar a la altura máxima. |
| **Espiral cuadrada expansiva** (IAMSAR, *expanding square*) | Cuadrados crecientes centrados en la pista GPS, a altura fija | Es la estándar en búsqueda y rescate cuando la posición es aproximada | Más giros |
| **Ascenso en la pista** (*zoom-out*) | Subir en vertical sobre la pista GPS hasta ver candidatos, o hasta 20–25 m | Lo más simple: un solo punto | Los civiles se ven pequeños y alguno puede quedar fuera |
| **Sector** (IAMSAR, *sector search*) | Pasadas radiales en abanico desde la pista | Mucha densidad cerca de la pista | Poca cobertura en los bordes |

Todas acaban igual: lista de candidatos → visita ordenada (vecino más cercano y 2-opt) → confirmación de la cara a `h_conf` → regreso y aterrizaje.

---

## 11. Métodos de reconocimiento (Fase 2 y siguientes)

Inventario de lo que hay en el contenedor (OpenCV 4.5.4 de C++ con los módulos *contrib*):

| Método | Para qué | Qué aporta | Cuándo probarlo |
|---|---|---|---|
| **Haar `frontalface_default`** en la ROI enderezada y corregida ×0.71 | Detectar la cara | Es el del ejercicio. Ya sabemos que detecta a 4–5 m | **Fase 2** (referencia) |
| Haar `alt`, `alt2`, `alt_tree` · **LBP `frontalface_improved`** | Detectar la cara | Otras cascadas; LBP es 2–3 veces más rápida y a veces más robusta con poca resolución | Fase 2 (comparativa) |
| **YuNet** (`cv::FaceDetectorYN`, DNN) | Detectar la cara | Más robusta al giro y a caras pequeñas; da 5 puntos de referencia (ojos, nariz, boca) para afinar el centro y el ángulo | Fase 2b. Hay que descargar el ONNX (~340 kB) |
| **Forma de la silueta** (momentos de Hu, `matchShapes`, `shape`) | Saber si una mancha es una persona **sin ver la cara** | Invariante al giro y a la escala; funciona a 15–20 m, donde la cara mide < 10 px | Fase 2b, como confirmación previa a la bajada |
| **Identidad**: SFace (`FaceRecognizerSF`), LBPH (`face`) u ORB/AKAZE | Saber **quién** es cada cara | Evita contar dos veces a alguien aunque la posición tenga error | Fase 3 (registro sin repetir) |
| **Superresolución** (`dnn_superres`, ESPCN/FSRCNN ×2–×4) | Ampliar la ROI de la cara | Podría permitir confirmar a 7–8 m en vez de a 4–5 m | Fase 2b, si la altura de confirmación limita el tiempo |
| **Seguimiento** (KCF/CSRT, `tracking`) y **votación en varios fotogramas** | Confirmar sin repetir Haar en cada fotograma | Robustez frente a fallos sueltos; menos cálculo | Fase 3–4 |
| Plantillas de las 6 texturas | — | **No se usa**: sería hacer trampa, porque el algoritmo no debe saber de antemano qué caras hay. Solo sirve para evaluar | — |

La Fase 2 mide la **curva de acierto según la altura** para cada detector, sobre las mismas ROIs. De ahí sale `h_conf`, y con ella el tiempo de la misión.

---

## 12. Resultados · Fase 2 (caras)

**Código nuevo:**

| Fichero | Qué hace |
|---|---|
| `caras.{hpp,cpp}` | Para cada civil: ROI alrededor de la cabeza. **Un solo `warpAffine`** la gira con la cabeza arriba (ángulo de la Fase 1), la encoge ×0.71 en vertical y la amplía hasta que la cara mide 48 px. Después, la cascada con el tamaño acotado (`detectMultiScale` con `minSize` y `maxSize`, y `levelWeights` como puntuación). |
| `registro.{hpp,cpp}` | Civiles **sin repetir**. Cada observación se asocia al civil más cercano a < 1.5 m y se confirma con **3 caras de las últimas 5**. Guarda la media de E y N, el **GPS** (GeographicLib, origen en el barco, en grados y en DMS) y **el píxel y la altura de la confirmación**. |
| `proyeccion.hpp` | **Rayo con la actitud completa** (Rz·Ry·Rx) cortado con el agua, en lugar de suponer el dron nivelado. |
| `evaluar_caras.cpp` | Compara cascadas sobre capturas con verdad, con **controles negativos**: la misma ROI en las piernas y en el agua. |
| `tools/analizar_caras.py`, `tools/sondas/vuelo_caras.py` | Análisis por altura y giro, y vuelo que baja sobre cada civil **estimado por la percepción** (no por el `.world`). |

**1. Sin simulador** (`tools/compilar.sh caras`, 35 civiles):

- La cascada sobre la **imagen entera no encuentra ninguna cara** a ninguna altura, y la del ejercicio da **40 falsos positivos** sobre el agua.
- **En la ROI enderezada:** `alt2` acierta 22/22 a 12 m; `default` acierta el 100 % hasta 10 m. LBP y `alt_tree` no sirven (0–18 %).
- **Controles negativos:** **0 disparos** en 77 ROIs de piernas y agua.

**2. En vivo** (vuelo de 635 s sobre los 6 civiles estimados en el barrido; alturas de 12 a 3 m; giros de 90°, 180° y 270° a 6 m; 7 750 fotogramas con civiles, 20 130 pruebas):

![Acierto según la altura](img/fase2_caras_altura.png)

| Altura | `default` (ejercicio), quieto | `alt2`, quieto | `default`, 3 de 5 |
|---|---|---|---|
| 3–8 m | 100 % | 100 % | 100 % |
| 10 m | 94 % | 100 % | 98.7 % (97.4 %*) |
| 11 m | 83 % | 99 % | 91 % (88.1 %*) |
| 12 m | 71 % (63 % en movimiento) | **99 %** (98 % en movimiento) | 80 % (76.9 %*) |

\* Con las ventanas de 5 intentos de cada civil por separado ([`ESTUDIO_RESCATE.md`](ESTUDIO_RESCATE.md) §4.2). La primera cifra se calculó con ventanas que mezclaban civiles.

- **Giro:** con la proyección corregida, el acierto es del 100 % en los cuatro giros. Los fallos que aparecían en mitad del giro eran caras bien detectadas pero mal situadas por la inclinación.
- **Coste:** 3.8 ms por ROI con `default` y 4.3 ms con `alt2`. Por eso el nodo busca caras uno de cada 2 fotogramas.

**3. Hallazgo: la inclinación, no un desfase de tiempo.** Ajustando el error de posición frente a la velocidad y la inclinación a la vez, **ΔE = 1.06·h·tan(pitch)** (correlación 0.99), y la velocidad se queda en 0.01. Con morro abajo, la cámara ventral mira hacia atrás. Con el rayo girado por roll, pitch y yaw:

| Vuelo | Nivelado: medio / p95 / máx | Con actitud: medio / p95 / máx |
|---|---|---|
| Barrido (Fase 1) | 0.17 / 0.24 / 0.29 m | **0.04 / 0.08 / 0.09 m** |
| Bajadas (Fase 2) | 0.13 / 0.54 / **1.82** m | **0.04 / 0.07 / 0.13 m** |

*(Error del **centroide de la mancha** frente al centro del civil. Para las **caras** frente a la referencia aproximada de la cabeza, el error es de 0.15 / 0.23 / 0.27 m, casi todo sesgo fijo de esa referencia: ESTUDIO_RESCATE §5.5.)*

Con la proyección corregida, **ninguna de las 18 949 caras detectadas cae a más de 0.5 m de una cabeza real**.

**4. El parpadeo que se veía en la web** tenía dos causas:

- **De visualización:** la cara solo se busca uno de cada 2 fotogramas, así que el círculo aparecía en la mitad de las imágenes.
- **Fallos sueltos:** sobre todo con `default` a 10–12 m.

**Solución:** el registro confirma con 3 de 5, y el nodo dibuja **siempre** los civiles confirmados (círculo verde fijo con su número).

**5. Registro, reproducido sobre el vuelo grabado:** 6 pistas, **6/6 confirmados sin duplicados**, a 0.07–0.22 m de la cabeza real, casi todos **a 12 m, al llegar**.

**6. Comprobación en vivo: barrido a 12 m con el registro** (2026-11-29, la cascada del ejercicio vota en el registro):

| Civil confirmado | Civil real | Error | Confirmado (desde el despegue) | Píxel de confirmación | GPS |
|---|---|---|---|---|---|
| #1 | 3 | 0.23 m | 73 s | (81, 43) | 40°16'46.91" N 3°49'02.17" W |
| #2 | 2 | 0.17 m | 84 s | (68, 41) | 40°16'46.93" N 3°49'01.74" W |
| #3 | 4 | 0.17 m | 143 s | (175, 216) | 40°16'47.13" N 3°49'01.80" W |
| #4 | 6 | 0.12 m | 147 s | (117, 175) | 40°16'47.21" N 3°49'01.90" W |
| #5 | 1 | 0.09 m | 149 s | (224, 179) | 40°16'47.06" N 3°49'01.98" W |
| #6 | 5 | 0.09 m | 160 s | (210, 227) | 40°16'47.08" N 3°49'02.48" W |

- **6/6 confirmados, sin duplicados y sin bajar de 12 m.** El último llega a los 160 s del despegue; el barrido completo dura 338 s.
- El civil #4 solo dio cara en 20 de 128 intentos (16 %), pero la votación de 3 de 5 lo confirmó igualmente.
- **La corrección de la inclinación funciona en vivo:** el error que dependía de la velocidad baja de 0.18·v a 0.016·v. 0 detecciones de civil a más de 2 m de uno real (de 1565). Segmentación: 1.06 ms de media.

![Barrido con el registro](img/fase2_barrido_registro.png)

**Conclusión para la misión:** no hace falta bajar a 4–5 m como suponía el plan.

- Con la cascada del ejercicio (`default`), **`h_conf` = 8–10 m**.
- Con `alt2`, la cara se confirma **desde la altura de barrido (12 m)**, y el reconocimiento se puede hacer durante la búsqueda. `APROXIMACION` solo haría falta para los civiles que no se hayan confirmado.

---

## 13. Resultados · Fases 3 y 4 (misión completa en C++)

La **Fase 3** (geometría y registro) quedó cubierta con la Fase 2:

- proyección con la actitud completa (0.04 m);
- registro con votación y sin duplicados en dos pasadas;
- GPS validado con la pista del enunciado.

Lo único que no se ha hecho es la identidad por descriptores (§11), porque con la posición basta: no ha habido ningún duplicado.

**Código de la Fase 4:**

| Fichero | Qué hace |
|---|---|
| `patron.hpp` | Zigzag y orden por vecino más cercano. La espiral de Arquímedes y las demás estrategias de §10 irán aquí. |
| `percepcion.{hpp,cpp}` | Un fotograma completo: segmentación, caras, registro y **la plataforma verde en (E, N)** sobre el plano de la cubierta (z = 1.35 m). |
| `mision.{hpp,cpp}` | Máquina de estados sin ROS: `ESPERA → DESPEGUE → TRANSITO → BUSQUEDA → APROXIMACION` (solo a las pistas vistas sin confirmar) `→ REGRESO → APROX_BARCO` (centrar sobre el verde visto) `→ ATERRIZAJE → FIN`. Sin recarga. |
| `mision_node.cpp` | `as2::Node` en `/drone`: `PositionMotion` **con límite de velocidad por eje**, `SpeedMotion` para aterrizar, y los servicios de armado, *offboard* y eventos de la plataforma en cola. Percepción en un grupo de *callbacks* aparte (`MultiThreadedExecutor`). Tiempo de simulación. Escribe el informe y termina solo. |
| `test/test_mision.cpp` | La misión completa en un simulador cinemático: 6/6, aproximación a un civil que solo enseña la cara bajando y aterrizaje a < 0.2 m de un verde desplazado de la casa. |
| `tools/vuelo.sh mision`, `tools/analizar_mision.py` | Lanzar la misión con parámetros y comparar misiones: tiempos, velocidad, inclinación, desvío de la calle, civiles y aterrizaje. |

**Velocidad.** El límite de 1.3 m/s venía del HAL de Python: `set_cmd_pos` manda cada referencia con un límite fijo de 1.0 m/s por eje. El controlador de Gazebo del dron admite **5 m/s** con **1 m/s²** de aceleración (`MulticopterVelocityControl`). Pasos del barrido de velocidades, en vivo, cada misión despegando y aterrizando en el verde:

1. A 4–5 m/s el dron **se pasaba de las esquinas** (para frenar desde 5 m/s necesita v²/2a ≈ 12.5 m). Al entrar en la primera calle se desviaba hasta **3.1 m**, y a 5 m/s el civil 3 quedó siempre cortado por el borde: 5/6.
2. Subir el límite del eje transversal (`v_corr_min`) **no cambió nada**: no era el límite, era la inercia.
3. **Solución: un perfil de frenado** v ≤ √(2·a·d) + 0.3 con a = 0.8 m/s² (`a_frenado`). El desvío vuelve a ser ≤ 0.73 m a cualquier velocidad.

| Misión | 2.5 m/s | 4 m/s + `v_corr_min` | 5 m/s + `v_corr_min` | 4 m/s + frenado | **5 m/s + frenado** |
|---|---|---|---|---|---|
| Duración (despegue → posado) | 169 s | 137 s | 111 s | 139 s | **120 s** |
| Búsqueda | 94 s | 70 s | 63 s | 73 s | 69 s |
| Velocidad media buscando | 2.1 m/s | 2.9 m/s | 3.4 m/s | 2.7 m/s | 2.8 m/s |
| Inclinación media / máxima | 3.0° / 9.4° | 5.0° / 9.5° | 6.0° / 9.6° | 4.5° / 9.1° | 4.9° / 8.6° |
| Desvío de la calle (p95 / máx) | 0.66 / 0.82 m | 1.63 / 1.73 m | 2.70 / 3.14 m | 0.67 / 0.73 m | **0.67 / 0.71 m** |
| Civiles confirmados | 6 (1 aproximación) | 6 (1 aproximación) | **5** | 6 (1 aproximación) | **6, todos al pasar** |
| Último confirmado | 135 s | 106 s | — | 109 s | **55 s** |
| Error medio / máximo | 0.15 / 0.23 m | 0.14 / 0.23 m | 0.13 / 0.17 m | 0.15 / 0.23 m | 0.15 / 0.23 m |
| Aterrizaje (distancia al centro del verde) | 0.01 m | 0.01 m | 0.01 m | 0.01 m | **0.00 m** |

(El barrido de referencia con el HAL de Python a 1.3 m/s tardaba 338 s solo en la búsqueda. Las columnas «+ `v_corr_min`» son las misiones repetidas con ese cambio (`175205`, `175432`). Las primeras, sin él, dieron a 4 m/s 121 s y 6/6 al pasar (`174557`), y a 5 m/s 129 s y 5/6, con una aproximación de 9.9 s (`174807`). Corrección del macroanálisis, [`ESTUDIO_RESCATE.md`](ESTUDIO_RESCATE.md) §8.2.)

**Valores por defecto:** `v_busqueda = v_transito = 5 m/s` con `a_frenado = 0.8`.

- La velocidad media buscando se queda en ~2.8 m/s, porque cada calle de 40 m empieza y acaba frenando. Para ganar más hacen falta menos esquinas (calles más largas o espirales, §10), no más velocidad.
- Las aproximaciones que aparecen a 2.5–4 m/s se deben a la cascada del ejercicio a 12 m (63–71 % por fotograma en movimiento). Con `alt2` (98–99 %), o con un registro más tolerante, la confirmación al pasar sería casi segura.
- Cada configuración se ha probado **una vez**. Antes de fijar nada definitivo conviene repetir *N* misiones por configuración (Fase 5, como las tandas del proyecto 1).

---

## 14. Métodos de reconocimiento alternativos (§11 hecho)

Evaluados con `tools/compilar.sh caras`: las mismas ROIs enderezadas, con controles negativos (piernas y agua) y la imagen entera como referencia. Son 33 civiles de las capturas de la Fase 0 y del barrido a 12 m, con 65 controles negativos.

*(Cifras corregidas con la última ejecución de `logs/eval_caras`, la que analiza [`ESTUDIO_RESCATE.md`](ESTUDIO_RESCATE.md) §4.1. La primera versión de esta sección decía 35 civiles y 77 negativos.)*

| Detector | ROI 5–12 m | ROI 15 m | ROI 20 m | Negativos | ms/ROI | Imagen entera |
|---|---|---|---|---|---|---|
| **YuNet** (`cv::FaceDetectorYN`, OpenCV Zoo **2022mar**) | **100 %** | 67 % | **4/4** | 0/65 | **1.46** | 7/33 caras, 5 falsos |
| Haar `alt2` | 100 % | 67 % | 0/4 | 0/65 | 3.80 | 0/33, 5 falsos |
| Haar `default` (ejercicio) | 59–100 % | 67 % | 2/4 | 0/65 | 3.30 | 0/33, **43 falsos** |
| Haar `alt_tree` | 0–50 % | 33 % | 0/4 | 0/65 | 3.08 | 0/33 |
| LBP `frontalface_improved` | 0 % | 0 % | 0/4 | 0/65 | 1.02 | 0/33 |

- **YuNet funciona con OpenCV 4.5** solo con el modelo `2022mar`, sacado del historial de `opencv_zoo` (commit `c97242c`, sha256 `50ef07f7…`).
  - El `2023mar` carga pero falla al ejecutarse, porque necesita OpenCV ≥ 4.8.
  - La entrada tiene que ser **múltiplo de 32**: la ROI se rellena por la derecha y por abajo.
  - Está en `datos/modelos/`, y la misión lo usa con `-p cascada:=yunet`.
- YuNet es **2.3 veces más rápido** que Haar por ROI y el único que confirma a 20 m. Además encuentra algunas caras en la imagen entera sin enderezar, aunque la ROI sigue siendo mucho mejor.
- **Forma de la silueta (momentos de Hu, `matchShapes` con la silueta de la textura):**
  - con un umbral de 0.3 acepta el 97 % de los civiles, pero también el 12 % de las otras manchas (barco, trozos de borde);
  - **separa peor que el color**, que ya da 0 falsos positivos, así que no se integra.
- **No hechos, y por qué:**
  - **Superresolución:** YuNet ya confirma a 20 m.
  - **Identidad (SFace/LBPH/ORB):** en ninguna misión ha habido duplicados por posición.
  - **Seguimiento KCF/CSRT:** la votación de 3 de 5 en el registro cumple esa función.

---

## 15. Resultados · estrategias de búsqueda y Fase 5 (31 misiones en vivo)

**Código:**

| Fichero | Qué hace |
|---|---|
| `patron.hpp` | `espiral_cuadrada`, `sector` (6 pétalos), `ascenso`, `arquimedes` (r = b(h)·θ, subiendo de 12 a 20 m, con el paso de cada vuelta adaptado a la huella de su altura), `mejorar_2opt`, `MapaCobertura` (celdas de 2 m vistas con un civil entero) y `zigzag_pendiente` (solo las calles sin ver). |
| `mision.cpp` | Parámetro `estrategia`. Arquímedes: espiral cuadrada hasta la **primera pista**; desde ahí, la espiral ascendente centrada en ella, seguida con **punto adelantado** y con la velocidad limitada por la curvatura (v ≤ √(a·r)). Se corta tras una vuelta sin pistas nuevas (mínimo 2) y, si queda zona sin ver, recorre las calles pendientes (`completar_cobertura`). Visita a las pistas sin confirmar: vecino más cercano + 2-opt, con el barco como destino. |
| `mision_node.cpp` | Parámetros `estrategia`, `cascada:=default|alt2|yunet`, `h_max`, `r_espiral`, `completar_cobertura`. Publica también la máscara en `/webgui/image_debug_left`. **Abandona la misión si el reloj de la simulación vuelve atrás** (la web la ha relanzado). |
| `tools/tanda.sh`, `tools/mover_civiles.py`, `tools/resumen_tandas.py` | N misiones por configuración. Los civiles se recolocan al azar **en la simulación en marcha** (`/world/default/set_pose`, sin relanzar nada); la verdad de cada misión se guarda en `logs/*_mundo.json` y al final se devuelven al `.world`. |

![Estrategias y detectores](img/fase5_estrategias.png)

| Configuración (YuNet salvo indicación) | Misiones 6/6 | Civiles | Duración | Último confirmado | Error medio / máx | Cobertura |
|---|---|---|---|---|---|---|
| Ascenso en la pista | **0/3** | 4.0 | 69 s | 36 s | 0.10 / 0.17 m | — |
| **Arquímedes** (civiles del `.world`) | 3/3 | 6.0 | **91 s** | 58 s | 0.13 / 0.22 m | — |
| Arquímedes, civiles movidos | **0/3** | 3.3 | 94 s | — | 0.10 / 0.20 m | — |
| **Zigzag** | 3/3 | 6.0 | **119 s** | 55 s | 0.13 / 0.20 m | — |
| **Zigzag, civiles movidos** | **3/3** | 6.0 | 119 s | 79 s | 0.12 / 0.20 m | — |
| Zigzag + `alt2` | 3/3 | 6.0 | 119 s | 55 s | 0.15 / 0.23 m | — |
| Zigzag + `default` (ejercicio) | 3/3 | 6.0 | 124 s | 71 s | 0.14 / 0.23 m | — |
| Arquímedes + cobertura | 2/2 | 6.0 | 163 s | 58 s | 0.13 / 0.21 m | 95 % |
| Arquímedes + cobertura, civiles movidos | **3/3** | 6.0 | 168 s | 122 s | 0.12 / 0.20 m | 95 % |
| Espiral cuadrada | 3/3 | 6.0 | 206 s | 88 s | 0.13 / 0.21 m | — |
| Sector | 3/3 | 6.0 | 212 s | 126 s | 0.13 / 0.21 m | — |

En todas las misiones: **0 civiles duplicados**, aterrizaje a ≤ 0.02 m del centro del verde, y cada misión despega del barco y vuelve a él.

**Conclusiones:**

1. **La espiral de Arquímedes ascendente es la más rápida (91 s) cuando los civiles están agrupados**, como en el `.world`, donde el grupo ocupa 17 × 9 m. Desde el primer contacto, subiendo, se ven todos en menos de dos vueltas.
2. **Con los civiles repartidos por todo el cuadrado, Arquímedes pierde civiles (2, 3 y 5 de 6)**: la espiral alrededor del primero no llega a los que están lejos, y ni se ven. Con `completar_cobertura` (calles sin ver al acabar la espiral) vuelve a ser **6/6 siempre**, pero tarda 163–168 s, más que el zigzag.
3. **El zigzag es la estrategia más robusta**: 6/6 en las 12 misiones, con los civiles en su sitio o movidos, a cualquier cascada, en 119 s. **Es la recomendada** cuando la distribución de los civiles no se conoce.
4. El ascenso es el más corto, pero a 20 m sobre la pista la huella no llega a los civiles lejanos de ella. La espiral cuadrada y el sector cubren bien, pero recorren 2–3 veces más camino.
5. **Detector:** con el zigzag, YuNet y `alt2` confirman al pasar en las 6 misiones (0 s de aproximación). La cascada del ejercicio necesita a veces bajar a 8 m (+3 s de media, hasta 132 s). **YuNet es la opción recomendada** (`-p cascada:=yunet`): es la más rápida por ROI y la única que confirma a 20 m. Por defecto se mantiene la del ejercicio.
6. Con 2–3 misiones por configuración, las diferencias de 0–5 s no son significativas. Las de 30 s o más, y los civiles perdidos, sí.

**Incidencias de la simulación de la web:** se cerró dos veces durante las tandas. El nodo de la misión anterior seguía vivo y podía mandar órdenes al dron de la simulación nueva. Ahora `vuelo.sh` limpia al salir, y `mision_node` se cierra solo si el reloj de la simulación vuelve atrás.

**Pendiente, si se quiere seguir:**

- una espiral que cubra el cuadrado entero (centrada en la pista y con más radio) en lugar de completar con calles;
- más misiones por configuración para afinar las diferencias pequeñas;
- la versión en un solo fichero para el editor de Unibotics (Fase 6).

---

## 16. Macroanálisis

El análisis completo con toda la telemetría está en [`ESTUDIO_RESCATE.md`](ESTUDIO_RESCATE.md). Incluye:

- el modelo matemático y los datos que lo validan;
- la segmentación, las caras y el registro;
- las 5 estrategias y el caso de los civiles movidos;
- la velocidad y el control;
- las limitaciones con su incertidumbre.

Lo regenera `tools/macro_analisis.py`, con 14 figuras en `docs/img/estudio/`. Además de corregir algunas cifras de este plan (marcadas arriba), aporta:

- **Precisión frente a exactitud.** La posición de cada civil se repite con 0.3–3 cm de diferencia entre misiones. Los 0.08–0.22 m de error son un sesgo fijo por civil, debido sobre todo a la referencia aproximada de la cabeza (1.1 m del centro del plano).
- **Solape del zigzag.** Para que un civil entero quepa en al menos una calle hace falta un solape ≥ 0.25 a 12 m. Con 0.2 quedan franjas de ~0.7 m entre calles: la cobertura medida es del 92–93 %. Ningún civil cayó ahí en estas misiones, pero está sin probar: es lo primero pendiente.
- **Dirección de la cabeza.** Tiene un sesgo constante de +4.6° (p95 de 6°). No afecta a la detección, porque Haar y YuNet toleran ±15°.
- **El simulador es casi determinista.** Las repeticiones difieren en ≤ 0.2 s. Las tandas de 3 miden 3 distribuciones de civiles, no ruido: 3/3 solo da un IC95 del 29–100 %. El zigzag lleva 12/12 (IC95 del 74–100 %).
