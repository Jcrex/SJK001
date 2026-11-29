# Macroanálisis del dron de rescate

> **Versión final (2026-11-29).** Este estudio reúne toda la telemetría registrada del proyecto Rescue People. Incluye:
>
> - el vuelo de reconocimiento de la Fase 0;
> - tres vuelos de percepción (Fases 1 y 2): 40 490 fotogramas y 21 694 pruebas de cara;
> - la evaluación offline de 5 detectores de caras;
> - 8 misiones del barrido de velocidades (Fase 4);
> - 32 misiones en tandas (Fase 5), 9 de ellas con los civiles movidos al azar.
>
> Todas las cifras y figuras salen de `tools/macro_analisis.py`, que solo lee los registros: no lanza la simulación
> ni ningún vuelo. Los resultados por fases, y el porqué de cada decisión, están en [`PLAN.md`](PLAN.md).
>
> **Sobre la verdad.** Las posiciones reales de los civiles (`datos/verdad/mundo.json` y, en las misiones con
> civiles movidos, `logs/*_mundo.json`) se usan **solo para evaluar**. El algoritmo no las lee nunca. Como
> referencia de cada cabeza se toma el centro del plano desplazado 1.1 m según su orientación, igual que en
> `tools/analizar_*.py`.

```bash
cd proyectos/02_rescue_people
uv run --with pandas --with numpy --with matplotlib --with scipy python tools/macro_analisis.py
```

## Resumen

**Configuración recomendada:** zigzag a 12 m con YuNet (`-p cascada:=yunet`), a 5 m/s y con el perfil de frenado
(`a_frenado = 0.8`).

- Encontró a los 6 civiles en **12 de 12 misiones** (IC95 % de Clopper-Pearson: 74–100 %), también con los
  civiles movidos al azar.
- Cada misión dura **119 s** del despegue al posado, sin ningún duplicado.
- El error de posición es de 0.12–0.13 m de media y 0.20 m como máximo.
- El aterrizaje queda a ≤ 2.4 cm del centro del verde.

![Decisión](img/estudio/14_decision.png)

### Conclusiones principales

1. **Los modelos geométricos se cumplen casi exactamente en el simulador.**
   - El área de un civil sigue $A = 1.95\,(f/h)^2$ con una mediana de 0.996 (p5–p95: 0.98–1.02) en 20 126 manchas
     de 3 a 12 m.
   - El ajuste del error de suponer el dron nivelado da $1.06\,h\tan\theta$ (r = 0.98 en cabeceo y −0.99 en
     alabeo). El modelo con un píxel fuera del eje predice un coeficiente de 1.01–1.04 (§2.4).
2. **La segmentación por color es perfecta en los datos:**
   - 0 detecciones falsas de 23 252 manchas de civil enteras;
   - el 100 % de los fotogramas con un civil entero lo detectan (19 430 casos, de 4 a 12 m);
   - 1.06–1.19 ms por fotograma, frente a un presupuesto de 33 ms.
3. **La inclinación era el «desfase de 170 ms».**
   - El error frente a la velocidad cae de 0.188 a 0.017 m por m/s al proyectar con la actitud.
   - El desfase real entre la pose y la imagen es de 0 ms (p5–p95: ±4 ms).
   - Con la actitud completa, el error medio baja de 0.13–0.17 m a 0.04 m.
4. **YuNet es el mejor detector de caras.**
   - Encuentra la cara en 32 de 33 ROIs (97 %), y es el único que lo hace en las 4 de 20 m.
   - Tarda 1.46 ms por ROI, 2.3 veces menos que Haar.
   - Da 0 falsos en 65 controles negativos.
   - El Haar del ejercicio baja al 67 % por intento a 12 m en vivo (62 % en movimiento). Sobre la imagen entera,
     da 43 falsos positivos y ninguna cara.
5. **El registro no ha fallado nunca:**
   - 0 duplicados en 32 misiones (178 confirmaciones);
   - la repetición en Python reproduce el CSV del nodo al milímetro;
   - con la proyección corregida es insensible al radio (de 0.5 a 5 m da siempre 6 pistas).
   - Con la proyección nivelada y un radio < 2 m habría abierto hasta 13 pistas y 7 duplicados con 1.5 m (§5.4).
6. **El zigzag es la estrategia robusta.**
   - Tarda 119 s y encuentra 6/6 tanto con los civiles del `.world` como movidos.
   - Recorre 268 m, y su velocidad media buscando es de 2.82 m/s: la mitad del tiempo de búsqueda se va en
     frenar y acelerar.
7. **La espiral de Arquímedes es la más rápida con el grupo junto, pero no es fiable.**
   - Con los civiles del `.world`: 91 s y 168 m recorridos.
   - Con los civiles repartidos: 2, 3 y 5 de 6. Ningún civil perdido entró nunca en la imagen: lo más cerca que
     estuvieron fue a 1.16–2.95 semihuellas del centro.
   - Completar la cobertura con las calles pendientes la devuelve a 6/6, pero tarda 163–171 s.
8. **Ir más rápido saca al dron de la calle si no frena.**
   - A 5 m/s sin perfil de frenado se desvía hasta 3.14 m, y el civil 3 queda siempre cortado por el borde (5/6).
   - Con $v \le \sqrt{2ad} + 0.3$ el desvío máximo vuelve a ser 0.71 m.
   - La inclinación sigue $g\tan\phi \approx a + 0.14\,v$ (r = 0.99 en el eje Norte).
9. **La precisión real es de centímetros.** Entre misiones, la posición de cada civil varía 0.3–3 cm. Los
   0.08–0.22 m de «error» son un sesgo fijo por civil, sobre todo de la referencia aproximada de la cabeza (§5.5).
10. **El simulador es casi determinista.** Tres repeticiones del zigzag duran 119.35–119.50 s. Las tandas de 3
    misiones miden poco el ruido; miden sobre todo cuántas distribuciones de civiles se han probado (3 semillas).
    Esa es la mayor limitación del estudio (§8).

---

## 1. Datos

| Conjunto | Ficheros | Qué contiene | Sección |
|---|---|---|---|
| Fase 0 | `logs/fase0_vuelo_telemetria.csv`, `datos/capturas/` | 1696 poses a 10 Hz (HAL de Python) y 13 capturas de 3 a 20 m | §2.1, §6 |
| Fase 1 · barrido a 12 m | `logs/20261129-163520_seg_*` | 10 497 fotogramas y 7315 manchas, con la proyección **nivelada** | §3, §2.4 |
| Fase 2 · bajadas y giros | `logs/20261129-165756_seg_*` | 19 503 fotogramas y 20 130 pruebas de cara (`default` y `alt2`), de 12 a 3 m | §3, §4, §5 |
| Fase 2 · barrido con registro | `logs/20261129-172250_seg_*` | 10 490 fotogramas, con el registro en vivo y la proyección con actitud | §5 |
| Evaluación offline | `logs/eval_caras/`, `logs/eval_capturas/` | 33 civiles × 5 detectores, controles negativos y la imagen entera | §4 |
| Fase 4 · velocidades | `logs/*_mision_v*` | 8 misiones a 2.5, 4 y 5 m/s (zigzag, Haar `default`) | §7 |
| Fase 5 · tandas | `logs/*_t_*` | 32 misiones: 5 estrategias, 3 detectores y civiles movidos (semillas 100–102) | §5, §6 |

**Misión descartada.** `20261129-173902_mision_v2.5` tiene el tiempo escrito con el reloj de pared y solo 6 cifras
(todas las filas valen `1.79597e+09`). No se pueden sacar tiempos ni velocidades de ella. La tabla de la Fase 4 usa
la otra misión a 2.5 m/s (`174258`), igual que PLAN §13.

---

## 2. Modelo matemático

### 2.1 Cámara ventral

La cámara es de tipo *pinhole*, de 320 × 240 px, con un HFOV de 1.0297 rad. Su focal es
$f = \frac{320/2}{\tan(\mathrm{HFOV}/2)} = 282.8$ px; la medida da 283 (ENTORNO §3). El centro óptico,
$(c_x, c_y) = (160, 120)$, es la vertical del dron. A una altura $h$ sobre el agua:

```math
\text{huella} = \Big(\tfrac{320\,h}{f},\ \tfrac{240\,h}{f}\Big) = (1.131\,h,\ 0.848\,h)\ \text{m},
\qquad \frac{\text{px}}{\text{m}} = \frac{f}{h},
\qquad A_{\text{civil}}(h) = 1.95\Big(\frac{f}{h}\Big)^{2}\ \text{px}.
```

El 1.95 m² es la parte opaca del plano de 1.5 × 3 m. La cara mide 0.40 × 0.81 m, porque la textura la estira
×1.41 en vertical. Su ancho en la imagen es $0.40\,f/h$.

| h (m) | Huella (m) | cm/px | Área de un civil (px) | Cara (px) | Ampliación de la ROI |
|---|---|---|---|---|---|
| 3 | 3.4 × 2.5 | 1.06 | 17 353 | 37.7 | ×1.27 |
| 5 | 5.7 × 4.2 | 1.77 | 6 247 | 22.6 | ×2.12 |
| 8 | 9.0 × 6.8 | 2.83 | 2 440 | 14.2 | ×3.39 |
| 10 | 11.3 × 8.5 | 3.53 | 1 562 | 11.3 | ×4.24 |
| **12** | **13.6 × 10.2** | **4.24** | **1 085** | **9.4** | **×5.09** |
| 15 | 17.0 × 12.7 | 5.30 | 694 | 7.5 | ×6 (tope) |
| 20 | 22.6 × 17.0 | 7.07 | 390 | 5.7 | ×6 (tope) |

![Geometría](img/estudio/01_geometria_camara.png)

**Validación:** en el vuelo de bajadas (`165756`), el cociente entre el área medida y $A_{\text{civil}}(h)$ tiene una
mediana de **0.996** (p5–p95: 0.98–1.02). En cada metro de altura entre 3 y 12 m, la mediana está entre 0.992 y
1.006. El modelo de la cámara es exacto al 1–2 %.

La banda que acepta el clasificador ($\times 0.35$–$\times 2.2$) es mucho más ancha de lo necesario. Ninguna
mancha de civil entera cae fuera de ella, y ninguna mancha con color de cuerpo se ha rechazado por el área.

El panel derecho explica por qué se amplía la ROI. Por encima de unos 5 m, la cara mide menos que la ventana de
Haar (24 px). El código la amplía hasta 48 px, con un tope de ×6. Ese tope se alcanza a 14.1 m: más arriba, la
cara ampliada ya no llega a 48 px (34 px a 20 m).

### 2.2 Segmentación HSV y componentes conexas

Cada píxel se clasifica por intervalos en HSV (escala de OpenCV: H de 0 a 180, S y V de 0 a 255), con los rangos de
`segmentacion.hpp`:

```math
\begin{aligned}
\text{agua}   &: H\in[95,110],\ S\in[80,125],\ V\in[115,155] \\
\text{cuerpo} &: H\in[50,70],\ S\in[15,45],\ V\in[90,170] \\
\text{verde}  &: H\in[45,75],\ S\in[120,255],\ V\in[50,255] \\
\text{piel}   &: (H\le 35 \ \lor\ H\ge 170),\ S\ge 40,\ V\ge 30
\end{aligned}
```

La máscara de objetos es $\overline{\text{agua}}$, abierta con un cuadrado de 3 × 3. Sus componentes conexas
(vecindad 8, `connectedComponentsWithStats`) son las manchas.

Cada mancha $\mathcal{M}$ se clasifica por la fracción de cada color:

- **plataforma**, si $\phi_{\text{verde}} \ge 0.05$;
- **civil**, si $\phi_{\text{cuerpo}} \ge 0.35$ y $0.35 \le |\mathcal{M}|/A_{\text{civil}}(h) \le 2.2$ (el límite
  inferior no se aplica si la mancha toca el borde);
- **otro**, en los demás casos.

![HSV](img/estudio/02_hsv_rangos.png)

En 6 capturas reales, las medianas son:

| Clase | H | S | V |
|---|---|---|---|
| Agua | 102 | 105 | 135 |
| Cuerpo | 60 | 25 | 126 |
| Piel | 18 | 105 | 92 |
| Verde | 60 | 253 | 216 |

Todas caen dentro de sus cajas y lejos de los bordes. Entre el 92 y el 94 % de los píxeles de una captura con
civiles a 8–10 m es agua. El cuerpo es gris verdoso (S ≈ 25) y **se separa del agua solo por la saturación**: es la
nube del panel S–V. El barco es gris neutro (S ≈ 0) y cae en «otro», por eso no se confunde con un civil.

### 2.3 Orientación y dirección de la cabeza

El eje largo de la mancha sale de sus momentos centrales de 2.º orden:

```math
\theta_{\text{eje}} = \tfrac12\,\operatorname{atan2}\!\big(2\mu_{11},\ \mu_{20}-\mu_{02}\big).
```

Esta fórmula tiene una ambigüedad de 180°. El sentido lo da el vector del centroide de la mancha
$(\bar u, \bar v)$ al centroide de la piel $(u_p, v_p)$. Medido en sentido horario desde «arriba en la imagen»:

```math
\alpha_{\text{cabeza}} = \operatorname{atan2}\big(u_p-\bar u,\ -(v_p-\bar v)\big).
```

Como verdad se toma la orientación del civil en el mundo, llevada al cuerpo del dron con su yaw. En 23 252
manchas de los tres vuelos, el error tiene un **sesgo de +4.6°** y una mediana de |error| de 4.6°. El p95 es de 6.0° y
el máximo de 6.7°; ninguna pasa de 20°. El sesgo es casi constante con la altura (p95 de 5.8 a 6.1° entre 3 y
12 m). Lo más probable es que venga de la textura: la cara y el pelo no están centrados en el eje del cuerpo.
Para enderezar la cara basta: las cascadas toleran unos ±15° de giro.

### 2.4 Transformación afín de la ROI

Un solo `warpAffine` gira la ROI para dejar la cabeza arriba, deshace el estiramiento vertical y la amplía. Con
$c = \cos\alpha$, $s_\alpha = \sin\alpha$ y $(u_p, v_p)$ llevado al centro de una salida de $W \times H$:

```math
s = \min\!\Big(6,\ \frac{48}{0.40\,f/h}\Big),\quad s_y = 0.71\,s,\qquad
M = \begin{bmatrix} s\,c & s\,s_\alpha & t_x\\ -s_y\,s_\alpha & s_y\,c & t_y\end{bmatrix},\quad
\begin{bmatrix}t_x\\t_y\end{bmatrix} = \begin{bmatrix}W/2\\H/2\end{bmatrix} - M_{2\times2}\begin{bmatrix}u_p\\v_p\end{bmatrix}.
```

La ROI mide $2.2$ anchos de cara en cada eje: $W = 2.2 \cdot 0.40\,(f/h)\,s$ y $H = 2.2 \cdot 0.81\,(f/h)\,s_y$.
El 0.71 ≈ 1/1.41 devuelve la cara a unos 0.40 × 0.57 m.

El detector busca caras de $[0.6, 1.6] \times 48$ px. El centro de la cara se lleva a la imagen original con
$M^{-1}$ (`invertAffineTransform`). La figura 4 muestra ROIs reales de 5 a 20 m: la cara sale derecha y con la
proporción normal.

![Orientación y ROI](img/estudio/04_orientacion_roi.png)

### 2.5 Proyección píxel → (E, N) con la actitud completa

El rayo de un píxel en el cuerpo del dron (FLU, cámara hacia abajo; arriba en la imagen = delante) es:

```math
\mathbf d_b = \Big(-\frac{v-c_y}{f},\ -\frac{u-c_x}{f},\ -1\Big)^{\!T},\qquad
\mathbf d = R\,\mathbf d_b,\qquad R = R_z(\psi)\,R_y(\theta)\,R_x(\phi).
```

Se corta con el plano $z = z_o$: el agua ($z_o = 0$) para los civiles, o la cubierta ($z_o = 1.35$) para la
plataforma.

```math
t^\ast = \frac{z_d - z_o}{-d_z},\qquad (E, N) = (E_d, N_d) + t^\ast\,(d_x, d_y).
```

**El error de suponer el dron nivelado.** Si se toma $\theta = \phi = 0$, un píxel que forma un ángulo $\beta$ con
la vertical ($\tan\beta = (v - c_y)/f$) cae en $h\tan\beta$ en lugar de en $h\tan(\beta + \theta)$. A primer orden:

```math
\Delta x \approx h\,\theta\,\sec^2\beta \;\approx\; h\tan\theta\,\big(1+\tan^2\beta\big),
\qquad \overline{1+\tan^2\beta} = 1.01\text{–}1.04\ \text{(medido en las detecciones)}.
```

Con morro abajo ($\theta > 0$, que es como avanza el dron), la cámara mira hacia atrás. La proyección nivelada
sitúa entonces al civil por delante de donde está.

![Proyección](img/estudio/05_proyeccion_inclinacion.png)

| Vuelo | Detecciones | Nivelado: media / p95 / máx | Con actitud: media / p95 / máx | Ajuste en cabeceo (r) | Ajuste en alabeo (r) |
|---|---|---|---|---|---|
| Fase 1 · barrido | 1 561 | 0.17 / 0.24 / 0.29 m | **0.04 / 0.08 / 0.09 m** | 1.14 · h tanθ (0.987) | −1.03 (−0.82) |
| Fase 2 · bajadas | 20 126 | 0.13 / 0.54 / **1.82** m | **0.04 / 0.07 / 0.13 m** | **1.06** · h tanθ (0.978) | −1.08 (**−0.990**) |

Las cifras de la tabla son la distancia de la mancha al centro real del civil.

- **Se reproduce el ajuste de PLAN §12** (1.06, r ≈ 0.99) en el vuelo de bajadas, con las manchas de civil. Con
  ±1.2 m de h·tanθ, los puntos siguen la recta sin curvatura (figura 5, izquierda).
- El coeficiente medido (1.06–1.14) es algo mayor que el que predice el modelo de un píxel fuera del eje
  (1.01–1.04). La diferencia es pequeña. Con estos datos no se puede atribuir a una causa concreta: podría ser la
  respuesta de la actitud entre dos poses o la geometría exacta de la cámara.
- En el ajuste múltiple, con h·tanθ y la velocidad como regresores, la velocidad se queda en 0.006–0.026 m por
  m/s. **No hay desfase temporal**: lo confirma el desfase registrado entre la pose y la imagen (§8.1).

### 2.6 Conversión a GPS

El origen es el barco: $(\varphi_0, \lambda_0) = $ 40°16'48.2" N, 3°49'03.5" W, con altura 0 en WGS84. El marco
`earth` es ENU local, y se convierte con `GeographicLib::LocalCartesian`:

```math
\mathbf X = \mathbf X_0 + R_{\text{ENU}}^{T}\begin{bmatrix}E\\N\\0\end{bmatrix},\quad
R_{\text{ENU}} = \begin{bmatrix}-\sin\lambda_0 & \cos\lambda_0 & 0\\ -\sin\varphi_0\cos\lambda_0 & -\sin\varphi_0\sin\lambda_0 & \cos\varphi_0\\ \cos\varphi_0\cos\lambda_0 & \cos\varphi_0\sin\lambda_0 & \sin\varphi_0\end{bmatrix},
```

donde $\mathbf X_0$ es el origen en coordenadas ECEF. Después, $\mathbf X$ se pasa de ECEF a geodésicas
$(\varphi, \lambda)$ por iteración. El script lo reimplementa en Python y coincide con el CSV del nodo a menos de
$4\cdot10^{-8}$° (≈ 4 mm).

A esta latitud, 1" equivale a 30.9 m en latitud y 23.6 m en longitud. El informe da los grados, minutos y segundos
(DMS) con 0.01" de resolución, es decir, **0.31 × 0.24 m**: del orden del propio error. El CSV guarda además los
grados con 7 decimales (≈ 1 cm).

### 2.7 Registro: asociación por radio y votación *k* de *N*

Cada fotograma aporta una observación por cada civil entero: la cara, si se encuentra, o la cabeza en su lugar.
La observación $o = (E, N, c)$, con $c \in \{0, 1\}$ la cara, se asocia así:

```math
j^\ast = \arg\min_{j\,\text{libre}}\ \lVert (E,N) - \mu_j\rVert \quad\text{si}\ \min < r = 1.5\ \text{m};\ \text{si no, pista nueva.}
```

La posición $\mu_j$ es la media de las observaciones con cara; mientras no haya ninguna, la de todas. Un civil se
confirma una sola vez, cuando $\sum_{i=n-N+1}^{n} c_i \ge k$, con $k = 3$ y $N = 5$.

Si las caras de un intento a otro fueran independientes con probabilidad $p$, la de confirmar en una ventana sería:

```math
P_{\text{ventana}} = \sum_{i=k}^{N}\binom{N}{i}p^{i}(1-p)^{N-i}.
```

Con el Haar del ejercicio a 12 m ($p = 0.67$) da 0.80, y las ventanas reales dan 0.77 (§4.2). Para el civil más
difícil del barrido ($p = 0.16$, 20 caras en 128 intentos), $P_{\text{ventana}} = 0.03$. Aun así, en unas 125
ventanas basta con una para confirmarlo, y lo confirmó.

El radio de 1.5 m está por debajo de la mitad de la separación mínima entre civiles (4.24 / 2 = 2.12 m).

### 2.8 Control: límite por eje, perfil de frenado y curvatura

El controlador de posición recibe una referencia y un límite de velocidad por eje. En `mision.cpp` se calculan así,
con $d$ la distancia al punto de paso y $(\Delta E, \Delta N)$ su dirección:

```math
v_h = \min\!\big(v_{\text{bus}},\ \sqrt{2\,a_f\,d} + 0.3\big),\qquad
v_{\lim,E} = \max\!\Big(v_{\min},\ v_h\tfrac{|\Delta E|}{d}\Big),\quad
v_{\lim,N} = \max\!\Big(v_{\min},\ v_h\tfrac{|\Delta N|}{d}\Big).
```

Los valores son $a_f = 0.8$ m/s², $v_{\min} = \min(v_h, 1)$ y $v_{\text{bus}} = 5$ m/s. El perfil
$v = \sqrt{2ad}$ es el de una frenada uniforme. Sin él, para parar desde 5 m/s con el 1 m/s² del controlador de
Gazebo hacen falta $v^2/2a = 12.5$ m.

En la espiral, el dron sigue un punto adelantado $L = \max(2, v)$ m y limita la velocidad por la aceleración
lateral:

```math
v \le \sqrt{a_{\text{lat}}\,\max(1.5,\ r)},\qquad a_{\text{lat}} = 0.8\ \text{m/s}^2.
```

**Inclinación.** Un multicóptero se inclina para acelerar y para vencer el arrastre. En la misión a 5 m/s con
frenado:

```math
-g\tan\phi \approx 0.99\,a_N + 0.137\,v_N\quad (r = 0.99),\qquad g\tan\theta \approx 0.49\,a_E + 0.136\,v_E\quad (r = 0.80).
```

En el eje Norte (alabeo) se cumple el modelo físico casi exacto: coeficiente 1 para la aceleración, más un término
de arrastre de 0.14 s⁻¹. En el eje Este (cabeceo) el ajuste es peor. Con estos datos no se explica por qué; es una
cuestión abierta. De aquí sale la inclinación de 4.5–6° de media buscando, con picos de 8.6–9.6°.

### 2.9 Patrones de búsqueda y cobertura

Todos se generan en `patron.hpp`, centrados en la pista $(E, N) = (40.6, -29.9)$ y con lado $L = 40$ m. El ancho
de la huella es $w = 1.131\,h$, y el alto $w_v = 0.848\,h$.

- **Zigzag**: calles separadas $p = (1 - \sigma)\,w$, con un solape $\sigma = 0.2$. Su número es
  $k = \lceil (L - w)/p \rceil + 1$. A 12 m: $w = 13.57$, $p = 10.86$ m y $k = 4$ calles. Longitud:
  $4 \cdot 40 + 3 \cdot 10.86 = 192.6$ m.
- **Espiral cuadrada** (IAMSAR): tramos $s, s, 2s, 2s, 3s, \dots$, con $s = 0.8\,\min(w, w_v) = 8.14$ m. Son 13
  tramos y 399 m.
- **Sector**: 6 pétalos triangulares de radio $R = 20$. Cada uno mide $2R + R = 3R$ (la cuerda de 60° vale $R$):
  360 m.
- **Espiral de Arquímedes ascendente**: empieza en el primer contacto y sube con el radio.

  ```math
  r = b(h)\,\theta,\quad b(h) = \frac{(1-\sigma)\,\min\big(w(h), w_v(h)\big)}{2\pi},\quad h(r) = 12 + 8\min(1, r/16).
  ```

  El paso va de $b = 1.30$ m/rad a 12 m a $2.16$ m/rad a 20 m. Hacen falta **1.53 vueltas y 72 m** para llegar a
  $r = 16$. Se corta tras una vuelta sin pistas nuevas, con un mínimo de 2.
- **Mapa de cobertura**: celdas de 2 m. Una celda cuenta como vista si un civil entero cabría en la imagen:

  ```math
  |x_b| \le \tfrac{w_v(h)}{2} - 1.7,\qquad |y_b| \le \tfrac{w(h)}{2} - 1.7,
  ```

  con 1.7 m la semidiagonal de un civil, $(x_b, y_b)$ el centro de la celda en el cuerpo del dron, y $h \ge 3$ m.
  El script lo replica en Python y da lo mismo que el nodo (94.7 % frente a 94.7 % en las misiones que lo
  registran).
- **Visita de las pistas sin confirmar**: primero el vecino más cercano; después, 2-opt con los extremos fijos
  (el dron y el barco). 2-opt invierte el tramo $[i, j]$ mientras eso acorte el camino.

**Consecuencia del modelo de cobertura para el zigzag.** Para que un civil quepa entero en al menos una calle, la
separación debe cumplir $p \le w - 2 \cdot 1.7$, es decir, $\sigma \ge 3.4/w = 0.25$ a 12 m. Con el $\sigma = 0.2$
actual quedan franjas de unos 0.7 m entre calles donde un civil solo se ve cortado. Por eso el zigzag cubre el
92–93 % y no el 100 % (franjas rojas de la figura 8).

Como esas franjas son estrechas y el dron se desvía unos decímetros de la calle, ningún civil de las 12 misiones
de zigzag cayó en ellas. Aun así, es un riesgo real con otras distribuciones (§9).

---

## 3. Segmentación en vivo

Verdad: cada civil se proyecta con la pose de cada fotograma. Cuenta como «entero» si un disco de 1.68 m a su
alrededor cabe en la imagen. Una detección es correcta si su centroide, proyectado con la actitud, cae a menos de
2 m del civil.

| Vuelo | Fotogramas | Hz | ms: media / p99 / máx | Detecciones enteras | Falsas (> 2 m) | Fotogramas con un civil entero | Detectados | Civiles |
|---|---|---|---|---|---|---|---|---|
| Fase 1 · barrido a 12 m | 10 497 | 30.3 | 1.08 / 7.4 / 17.1 | 1 561 | **0** | 1 348 | **100 %** | 6/6 |
| Fase 2 · bajadas 12→3 m | 19 503 | 30.3 | 1.19 / 7.0 / 9.9 | 20 126 | **0** | 16 728 | **100 %** | 6/6 |
| Fase 2 · barrido con registro | 10 490 | 30.3 | 1.06 / 7.2 / 8.3 | 1 565 | **0** | 1 354 | **100 %** | 6/6 |

- **Precisión y exhaustividad del 100 %** en los tres vuelos, y a todas las alturas de 4 a 12 m. La segmentación
  por color no es el cuello de botella de nada.
- Los **fragmentos** (manchas de civil que tocan el borde: 1 898–10 653 por vuelo) no cuentan como falsos. No se
  pasan al detector de caras ni al registro; el civil se confirma cuando entra entero.
- **Coste:** la etapa que crece es «medir y clasificar» (momentos, `minAreaRect` y fracciones de color dentro de la
  caja). Cuesta 0.05 ms a 12 m y 2.6 ms a 3–6 m, porque a poca altura las manchas son más grandes. Convertir a HSV
  (0.12 ms) y hacer las máscaras (0.32 ms) cuesta lo mismo siempre. Los fotogramas de 5–8 ms son los del barco
  llenando la imagen a poca altura (figura 3, centro).

![Segmentación](img/estudio/03_segmentacion.png)

---

## 4. Reconocimiento facial

### 4.1 Offline: 5 detectores sobre las mismas ROIs

Los datos son `logs/eval_caras/`: 33 civiles enteros (11 de las capturas de la Fase 0 y 22 del barrido a 12 m),
con cada detector sobre la misma ROI enderezada. Un acierto es una cara a menos de 0.5 m de la cabeza real. Hay
dos controles negativos con la misma geometría: la ROI centrada en las piernas y en una zona de agua sin manchas.

| Detector | ROIs con cara | IC95 % | Negativos: piernas / agua | ms por ROI | Imagen entera ×2: caras / falsos | Error de la cara |
|---|---|---|---|---|---|---|
| **YuNet 2022mar** | **32/33 (97 %)** | 84–100 % | **0/33 · 0/32** | **1.46** | 7/33 · 5 | 0.14 m |
| Haar `alt2` | 28/33 (85 %) | 68–95 % | 0/33 · 0/32 | 3.80 | 0/33 · 5 | 0.15 m |
| Haar `default` (el del ejercicio) | 21/33 (64 %) | 45–80 % | 0/33 · 0/32 | 3.30 | 0/33 · **43** | 0.15 m |
| Haar `alt_tree` | 6/33 (18 %) | 7–35 % | 0/33 · 0/32 | 3.08 | 0/33 · 0 | 0.22 m |
| LBP `improved` | 0/33 | 0–11 % | 0/33 · 0/32 | 1.02 | 0/33 · 1 | — |

| Altura | 5 m | 8 m | 10 m | 12 m | 15 m | 20 m |
|---|---|---|---|---|---|---|
| YuNet | 1/1 | 1/1 | 2/2 | 22/22 | 2/3 | **4/4** |
| Haar `alt2` | 1/1 | 1/1 | 2/2 | 22/22 | 2/3 | 0/4 |
| Haar `default` | 1/1 | 1/1 | 2/2 | 13/22 | 2/3 | 2/4 |

- **ROI frente a imagen entera.** Ninguna cascada Haar encuentra una sola cara en la imagen entera, ni ampliada
  ×2. La del ejercicio da 43 falsos positivos sobre el agua. YuNet encuentra 7 de 33 caras en la imagen entera,
  frente a 32 de 33 en la ROI.
- **YuNet frente a Haar.** YuNet es el único que confirma a 20 m y el más rápido de los que funcionan (2.3 veces
  menos que Haar). Además, no necesita ecualizar la imagen.
- **Muestra pequeña.** A 15–20 m solo hay 7 ROIs. El intervalo de YuNet a 20 m (4/4) va del 40 al 100 %.

### 4.2 En vivo: acierto según la altura y en movimiento

Los datos son el vuelo `165756`: 7750 fotogramas con civiles enteros y 20 130 pruebas (las dos cascadas Haar en
cada ROI). Las caras se reproyectan con la actitud.

| Altura | `default` · quieto | `default` · en movimiento | `default` · ventana 3 de 5 | `alt2` · quieto | `alt2` · en movimiento | `alt2` · 3 de 5 |
|---|---|---|---|---|---|---|
| 3–8 m | 99.9–100 % | — | 100 % | 100 % | — | 100 % |
| 10 m | 95.2 % | — | 97.4 % | 100 % | — | 100 % |
| 11 m | 82.8 % | — | 88.1 % | 99.2 % | — | 100 % |
| 12 m | **71.1 %** | **62.4 %** (1 482) | 76.9 % | **99.1 %** | **97.7 %** | 99.9 % |

![Caras](img/estudio/06_caras_altura.png)

- **0 caras falsas** (a más de 0.5 m de una cabeza) en las 20 130 pruebas.
- **Giros:** a 6 m, con el dron girado de 0 a 350°, el acierto es del 100 % en todos los ángulos, con las dos
  cascadas.
- **Coste en vivo:** 3.79 ms por ROI con `default` y 4.27 ms con `alt2` (p99: 5.2 y 5.9 ms). Por eso se buscan
  caras uno de cada 2 fotogramas.
- La **votación 3 de 5** sube el Haar del ejercicio del 67 % al 77 % a 12 m. Es menos que el 80 % del modelo
  binomial, porque los fallos llegan seguidos.
- En el barrido con registro (`172250`, 12 m, en movimiento), `alt2` acierta el 98 % y `default` el 67 %.

---

## 5. Registro y civiles confirmados

### 5.1 Repetición exacta

`macro_analisis.py` reimplementa `RegistroCiviles` en Python y lo pasa por las observaciones del barrido `172250`.
Reproduce las 6 confirmaciones del CSV del nodo: la misma posición al milímetro, el mismo instante, y el mismo
número de observaciones y de caras. El modelo de §2.7 es, por tanto, exactamente lo que corre en el dron.

### 5.2 Sensibilidad al radio y a la votación

![Registro](img/estudio/07_registro_sensibilidad.png)

**Barrido a 12 m, con actitud.** De 0.5 a 5 m de radio y con cualquier votación (de 1 de 1 a 5 de 5, y 3 de 10),
el resultado es siempre **6 pistas, 6 confirmados y 0 duplicados**. La votación solo retrasa la última
confirmación: 159.7 s con 1 de 1 y 159.9 s con 5 de 5.

**Prueba de esfuerzo con el vuelo de bajadas y giros** (`165756`), que tiene errores de hasta 1.8 m con la
proyección nivelada:

| Radio | Nivelado, 1 de 1: pistas / duplicados | Nivelado, 3 de 5 | Con actitud, 3 de 5 |
|---|---|---|---|
| 0.25 m | 108 / 99 | 108 / 78 | 7 / 0 |
| 0.5 m | 44 / 38 | 44 / 36 | 6 / 0 |
| 1.0 m | 19 / 13 | 19 / 12 | 6 / 0 |
| **1.5 m** | 13 / 7 | 13 / 7 | **6 / 0** |
| 2–5 m | 6 / 0 | 6 / 0 | 6 / 0 |

- **La proyección con la actitud es lo que hace robusto al registro.** Con ella, cualquier radio ≥ 0.5 m da 6/6
  sin duplicados.
- Con la proyección nivelada, el radio de 1.5 m habría contado **7 duplicados**. La votación no los evita, porque
  cada pista falsa también tiene caras.
- Un radio de 2–3 m sería más tolerante y aún está por debajo de la separación mínima de 4.24 m. Pero con los
  civiles movidos (separación ≥ 4 m) el margen sería menor.

### 5.3 Las 32 misiones de las tandas

| | Valor |
|---|---|
| Civiles confirmados | **178 de 192.** Los 14 que faltan son 2 por misión del ascenso y 8 de Arquímedes con los civiles movidos (§6.3). |
| Duplicados | **0** |
| Pistas sin confirmar al aterrizar | 0 en todas. Durante la misión, como mucho 1 abierta a la vez (2 con `default`). |
| Error de posición | media **0.129 m**, mediana 0.123, p95 0.213 y máx 0.232 m |
| Sesgo medio | ΔE +0.037 m, ΔN +0.002 m |
| Altura de confirmación | 11.8–12.1 m en el zigzag, la espiral cuadrada y el sector. Hasta 19.5–20.1 m en Arquímedes y el ascenso (YuNet). 8.3 m en la única aproximación del zigzag con `default`. |
| Aterrizaje | ≤ 0.024 m del centro del verde en las 32 |

![Confirmados](img/estudio/13_confirmados.png)

### 5.4 Coordenadas de cada civil (misión de referencia: zigzag + YuNet, `181607`)

| Confirmado | Civil real | E, N (m) | GPS estimado | GPS real (cabeza) | GPS real (centro del plano) | Error | Δlat, Δlon | Confirmado | Píxel | Altura | Obs. / caras |
|---|---|---|---|---|---|---|---|---|---|---|---|
| #1 | 3 | 31.47, −39.73 | 40°16'46.91"N 3°49'02.17"W | 40°16'46.91"N 3°49'02.17"W | 40°16'46.94"N 3°49'02.15"W | 0.20 m | +0.006", +0.003" | 30.5 s | (71, 56) | 11.9 m | 32 / 32 |
| #2 | 2 | 41.56, −39.10 | 40°16'46.93"N 3°49'01.74"W | 40°16'46.93"N 3°49'01.75"W | 40°16'46.90"N 3°49'01.72"W | 0.15 m | −0.001", +0.006" | 33.0 s | (62, 59) | 12.0 m | 27 / 27 |
| #3 | 4 | 40.10, −33.00 | 40°16'47.13"N 3°49'01.80"W | 40°16'47.13"N 3°49'01.81"W | 40°16'47.10"N 3°49'01.81"W | 0.14 m | −0.003", +0.004" | 51.7 s | (183, 201) | 12.0 m | 28 / 28 |
| #4 | 6 | 37.85, −30.44 | 40°16'47.21"N 3°49'01.90"W | 40°16'47.21"N 3°49'01.89"W | 40°16'47.19"N 3°49'01.93"W | 0.08 m | −0.001", −0.003" | 52.4 s | (121, 164) | 12.0 m | 23 / 23 |
| #5 | 1 | 36.01, −35.05 | 40°16'47.06"N 3°49'01.98"W | 40°16'47.07"N 3°49'01.97"W | 40°16'47.07"N 3°49'02.02"W | 0.11 m | −0.002", −0.004" | 52.8 s | (229, 162) | 12.0 m | 22 / 22 |
| #6 | 5 | 24.10, −34.48 | 40°16'47.08"N 3°49'02.48"W | 40°16'47.08"N 3°49'02.48"W | 40°16'47.07"N 3°49'02.44"W | 0.09 m | +0.001", +0.004" | 54.8 s | (211, 210) | 12.0 m | 32 / 32 |

- La tabla GPS de ENTORNO §4 da el **centro del plano**, y el algoritmo informa de la **cara**. Entre las dos hay
  1.1 m, unas 0.03–0.04" de diferencia.
- Frente a la cabeza real, las diferencias son de ≤ 0.006", por debajo de la resolución de 0.01" del DMS.
- Con YuNet, cada intento sobre un civil entero da cara (observaciones = caras). Con el Haar del ejercicio, en el
  barrido `172250`, el civil 4 dio cara en 20 de 128 intentos.

### 5.5 Precisión frente a exactitud

Agrupando las confirmaciones de los civiles del `.world` por civil real:

| Civil | Confirmaciones | Error medio | Sesgo ΔE / ΔN | Desviación entre misiones (E / N) |
|---|---|---|---|---|
| 1 | 23 | 0.10 m | −0.08 / −0.05 | 0.020 / 0.006 m |
| 2 | 23 | 0.16 m | +0.16 / −0.02 | 0.011 / 0.006 m |
| 3 | 20 | 0.22 m | +0.07 / **+0.21** | 0.010 / 0.011 m |
| 4 | 23 | 0.15 m | +0.11 / −0.10 | 0.008 / 0.014 m |
| 5 | 20 | 0.10 m | +0.09 / +0.04 | 0.003 / 0.020 m |
| 6 | 23 | 0.08 m | −0.05 / −0.05 | 0.027 / 0.030 m |

La posición estimada de cada civil se repite con **0.3–3 cm** entre misiones, aunque cambien la estrategia, la
altura de confirmación y el detector. El «error» de 0.08–0.22 m es un sesgo fijo y distinto para cada civil.

La explicación más probable es la referencia: la cabeza se sitúa a 1.1 m del centro del plano, a lo largo de su
eje. Si la cara de la textura no está exactamente ahí, aparece un sesgo que depende de la orientación del civil.
Con los datos disponibles no se puede separar este sesgo de uno real del estimador, así que **0.13 m es una cota
superior del error**.

---

## 6. Estrategias de descubrimiento

### 6.1 Comparación con los civiles del `.world` (YuNet, 5 m/s)

| Estrategia | 6/6 | Duración | Búsqueda | Primer civil | Último civil | Recorrido total / buscando | v media buscando | Inclinación media / máx | z máx | Cobertura |
|---|---|---|---|---|---|---|---|---|---|---|
| Ascenso | 0/3 (4.0) | **68.6 s** | 11.7 s | 23.3 s | 36.0 s | 103 / 1 m | — | 0.9° / 9.0° | 20.1 m | 28 % |
| **Arquímedes** | 3/3 | **91.2 s** | 34.4 s | 23.2 s | 58.2 s | **168 / 72 m** | 2.08 m/s | 4.4° / 9.1° | 19.9 m | 64 % |
| **Zigzag** | 3/3 | 119.4 s | 69.3 s | 30.5 s | **54.8 s** | 268 / 195 m | 2.82 m/s | 4.9° / 8.6° | 12.2 m | 93 % |
| Arquímedes + cobertura | 2/2 | 162.7 s | 112.5 s | 23.3 s | 58.3 s | 352 / 277 m | 2.46 m/s | 4.5° / 8.6° | 19.9 m | 95 % |
| Espiral cuadrada | 3/3 | 206.2 s | 139.2 s | 23.3 s | 87.6 s | 549 / 404 m | 2.90 m/s | 4.8° / 9.1° | 12.1 m | 99 % |
| Sector | 3/3 | 212.3 s | 156.0 s | 23.3 s | 126.1 s | 485 / 382 m | 2.45 m/s | 5.4° / 9.3° | 12.1 m | 97 % |

![Trayectorias](img/estudio/08_trayectorias_estrategias.png)

![Tiempos](img/estudio/09_tiempos_descubrimiento.png)

**Despegue, tránsito y vuelta son iguales para todas.** El despegue dura 11.3–11.7 s, el tránsito a la pista
14.3–14.4 s, la aproximación al barco 8.0 s y el aterrizaje 8.8 s. La diferencia está en la búsqueda y en el
regreso: el regreso va de 7.6 s si el patrón acaba cerca del barco a 24.3 s en la espiral cuadrada, que acaba en
la esquina opuesta.

**Zigzag.** El recorrido real (195 m) es el teórico más un 1.5 %. La velocidad media buscando es de 2.82 m/s
porque cada calle de 40 m empieza y acaba frenando. Un perfil trapezoidal (1 m/s² al acelerar, 0.8 m/s² al frenar
y 5 m/s de crucero) da unos 13.6 s por calle y 7 s por cambio de calle: unos 76 s en total, frente a los 69.3 s
medidos. Los medidos son algo menos porque el perfil de frenado suma 0.3 m/s y acepta llegar a 0.5 m del punto.
**La mitad del tiempo de búsqueda se va en frenar y acelerar**: a 5 m/s constantes serían 39 s.

**Arquímedes.**

- Hasta el primer contacto busca con la espiral cuadrada, igual que esta: el primer civil sale a los 23.2 s.
- Desde ahí, la espiral sube de 12 a 20 m en 1.53 vueltas.
- Solo recorre 72 m buscando, el 37 % de lo que recorre el zigzag, pero lo hace a 2.08 m/s: el límite de
  curvatura $\sqrt{0.8\,r}$ no deja pasar de 3.2 m/s a $r = 16$ m (figura 12).
- Confirma la mitad de los civiles por encima de 14 m (14.1, 15.1 y 19.5 m), cosa que solo YuNet permite.

**Espiral cuadrada y sector.**

- Cubren el 97–99 %, pero recorren 1.8–2.0 veces más que el zigzag. La espiral cuadrada se sale del cuadrado para
  cerrar su última vuelta (figura 8).
- El sector pasa 6 veces por el centro y deja los civiles de los bordes para el final: el último llega a los 126 s.

**Ascenso.** Desde 20 m sobre la pista, la huella es de ±8.5 m en E y ±11.3 m en N. Los civiles 3 (ΔE −9.2,
ΔN −10.0 m) y 5 (ΔE −16.6 m) quedan fuera. Es el más corto, pero no puede encontrar a quien no cabe en una sola
imagen.

![Arquímedes](img/estudio/12_arquimedes.png)

### 6.2 Detectores con el zigzag

| Detector | 6/6 | Duración | Último civil | Aproximaciones | Error medio |
|---|---|---|---|---|---|
| YuNet | 3/3 | 119.4 s (119.35–119.50) | 54.8 s | 0 | 0.13 m |
| Haar `alt2` | 3/3 | 119.5 s (119.35–119.50) | 54.7 s | 0 | 0.15 m |
| Haar `default` | 3/3 | 123.5 s (**119.2–131.9**) | 70.9 s | 1 de 3 misiones (8.2 s, baja a 8.3 m) | 0.14 m |

El Haar del ejercicio confirma al pasar en 2 de las 3 misiones. En la otra le falta un civil, al que vuelve a 8 m
(+12.5 s). Es el efecto del 62 % de acierto en movimiento a 12 m.

### 6.3 Civiles movidos al azar: por qué Arquímedes pierde civiles

Las mismas tres distribuciones (semillas 100, 101 y 102) se usaron con cada estrategia, así que la comparación
es emparejada.

| Semilla | Zigzag | Arquímedes | Arquímedes + cobertura |
|---|---|---|---|
| 100 | 6/6 · 119.2 s · 92 % | **2/6** · 94.5 s · 31 % | 6/6 · 171.0 s · 95 % |
| 101 | 6/6 · 119.4 s · 92 % | **3/6** · 92.8 s · 44 % | 6/6 · 167.0 s · 95 % |
| 102 | 6/6 · 119.4 s · 92 % | **5/6** · 94.7 s · 44 % | 6/6 · 166.9 s · 95 % |

![Civiles movidos](img/estudio/10_civiles_movidos.png)

**Mecanismo.** La espiral se centra en el **primer contacto**, que con los civiles repartidos suele estar cerca de
un borde del cuadrado (en la semilla 100, en (26.2, −15.6)). Una parte de la espiral cae fuera de la zona, y la
espiral termina en $r = 16$ m tras 1.5 vueltas. Para cada civil perdido, el script calcula lo más cerca que estuvo
de la imagen, en semihuellas (1 = el borde de la imagen):

| Misión | Civiles perdidos | Lo más cerca que estuvieron |
|---|---|---|
| Semilla 100 | 4 | 1.54, 1.70, 2.15 y 2.95 semihuellas (9–30 m en horizontal) |
| Semilla 101 | 3 | 1.16, 1.36 y 1.93 (12–14 m) |
| Semilla 102 | 1 | 2.12 (15.4 m) |

**Ninguno entró nunca en la imagen**, ni siquiera cortado. No es un fallo del detector ni del registro: es
cobertura. La cobertura de la misión (31–44 %) lo anticipa.

**Arreglo.** Con `completar_cobertura`, al acabar la espiral se recorren solo las calles del zigzag cuya banda
está vista menos del 90 %. Así llega al 94.7 % y a 6/6 en las 3 semillas, pero tarda 167–171 s, unos 50 s más que
el zigzag. Con los civiles del `.world`, la cobertura añade 72 s (de 91 a 163 s) sin encontrar a nadie más: ese es
el precio del seguro.

---

## 7. Velocidad y control (Fase 4)

Misiones en zigzag con el Haar del ejercicio. Las variantes `corr` suben el límite transversal (`v_corr_min`) y
las `fren` añaden el perfil de frenado.

| Misión | Duración | Búsqueda | v media | v p99 | Inclinación media / máx | Desvío p95 / máx | Civiles | Aproximación | Último civil |
|---|---|---|---|---|---|---|---|---|---|
| 2.5 m/s | 169.1 s | 94.2 s | 2.07 m/s | 2.8 m/s | 3.0° / 9.4° | 0.66 / 0.82 m | 6 | 10.6 s | 135.2 s |
| 4 m/s | 120.6 s | 70.1 s | 2.89 | 3.8 | 5.0° / 9.5° | 1.64 / 1.73 m | 6 | 0 | 57.1 s |
| 4 m/s · corr | 137.3 s | 69.9 s | 2.89 | 3.8 | 5.0° / 9.5° | 1.63 / 1.73 m | 6 | 9.9 s | 106.4 s |
| 4 m/s · fren | 139.4 s | 73.0 s | 2.68 | 3.8 | 4.5° / 9.1° | **0.67 / 0.73 m** | 6 | 8.7 s | 108.8 s |
| 5 m/s | 129.5 s | 63.2 s | 3.28 | 4.7 | 6.0° / 9.6° | 2.76 / **3.14 m** | **5** (falta el 3) | 9.9 s | 97.9 s |
| 5 m/s · corr | 110.8 s | 63.2 s | 3.29 | 4.7 | 6.0° / 9.6° | 2.70 / 3.14 m | **5** (falta el 3) | 0 | 52.2 s |
| **5 m/s · fren** | **119.6 s** | 69.5 s | 2.82 | 4.7 | 4.9° / 8.6° | **0.67 / 0.71 m** | **6** | **0** | **54.8 s** |

![Velocidad](img/estudio/11_velocidad_frenado.png)

- **El desvío crece con la velocidad** (0.82, 1.73 y 3.14 m) porque el dron llega a cada esquina sin haber
  frenado y se pasa. Subir `v_corr_min` no cambia nada: el desvío de las variantes `corr` es idéntico.
- **A 5 m/s sin frenado, el civil 3 queda siempre cortado** por el borde en la primera calle (las dos misiones).
- **Con el perfil de frenado**, la velocidad sigue la envolvente $\sqrt{1.6\,d} + 0.3$ al acercarse a cada punto
  (figura 11, centro), y el desvío vuelve a 0.71 m. El precio son 6 s más de búsqueda que sin frenado.
- **La velocidad media se queda en 2.8–3.3 m/s** con cualquier consigna de 4–5 m/s. Con calles de 40 m no hay
  distancia para mantener la velocidad de crucero.
- Las aproximaciones (de 8.7 a 10.6 s) dependen del Haar del ejercicio, no de la velocidad. La misión a 4 m/s sin
  `corr` no tuvo ninguna y es de las más rápidas (120.6 s). Con una sola misión por configuración, esas
  diferencias son ruido del detector.

---

## 8. Hallazgos, incidencias y discrepancias

### 8.1 El «desfase de 170 ms» era la inclinación

En la Fase 1 se ajustó $\Delta E = 0.02 + 0.17\text{–}0.19\,v_E$ y se interpretó como un retraso de la imagen
respecto a la pose. Los datos lo descartan:

- El error es proporcional a $h\tan\theta$, con r = 0.98–0.99 (§2.5). Al proyectar con la actitud, la pendiente
  frente a $v_E$ cae de 0.188 a 0.017 (Fase 1) y de 0.183 a 0.013 (Fase 2).
- En el ajuste conjunto, la velocidad no explica nada: 0.006 m por m/s.
- El desfase entre la pose y la imagen, que el nodo registra desde la Fase 2, tiene una **mediana de 0 ms** y un
  p5–p95 de −4 a +4 ms.

La correlación con la velocidad era indirecta: para avanzar, el dron se inclina (§2.8).

### 8.2 Discrepancias con `PLAN.md`

| Dónde | PLAN dice | Los datos dan |
|---|---|---|
| §13, columnas «4 m/s» y «5 m/s» | 137 s / 1.63 / 1.73 m y 111 s / 2.70 / 3.14 m | Son las misiones **`_corr`** (`175205`, `175432`). Las misiones simples dan 120.6 s y 6/6 sin aproximación a 4 m/s (`174557`), y 129.5 s y 5/6 con 9.9 s de aproximación a 5 m/s (`174807`). |
| §13, «velocidad media buscando» | 2.1 / 2.9 / 3.4 / 2.7 / 2.8 m/s | Con la distancia recorrida entre el tiempo: 2.07 / 2.89 / 3.29 / 2.68 / 2.82. La diferencia es de método: PLAN promedia la velocidad instantánea. |
| §12, tabla de proyección, fila «Caras (Fase 2)» | 0.13 / 0.54 / 1.82 → 0.04 / 0.07 / 0.13 m | Se reproduce exacto, pero con los **centroides de las manchas** frente al centro del civil. Las **caras** frente a la cabeza de referencia dan 0.21 / 0.52 / 1.90 m nivelado y 0.15 / 0.23 / 0.27 m con actitud, por el sesgo de §5.5. |
| §12, ajuste 1.06 · h · tanθ | r = 0.99 | 1.056 (r = 0.978) en cabeceo y −1.077 (r = −0.990) en alabeo, en el vuelo de bajadas. El barrido de la Fase 1 da 1.14 (r = 0.987). |
| §12, «`default`, 3 de 5» | 98.7 % / 91 % / 80 % a 10 / 11 / 12 m | 97.4 / 88.1 / 76.9 % con ventanas deslizantes de 5 intentos por civil. Probablemente se contó de otra forma. |
| §14, evaluación offline | 35 civiles y 77 ROIs negativas; YuNet en la imagen entera 6/33 y 3 falsos; `default` 40 falsos | `logs/eval_caras/` (19:13) tiene **33** civiles por detector y **65** negativos (33 de piernas y 32 de agua). En la imagen entera, YuNet da **7/33 y 5 falsos** y `default` **43**. Lo más probable es que la evaluación se regenerara después de escribir §14. Las cifras por altura de YuNet (100 % de 5 a 12 m, 2/3 a 15 m y 4/4 a 20 m) coinciden. |
| §9, dirección de la cabeza | ≤ 5.1° en capturas y ≤ 6° en vivo | p95 de 6.0° y máximo de 6.7° en 23 252 manchas, con un **sesgo constante de +4.6°** que PLAN no menciona. |

### 8.3 Incidencias en los datos y las herramientas

- **Sello de tiempo de la misión `173902`.** Se escribió con el reloj de pared y 6 cifras. No se puede usar.
- **Primera fila de cada `*_mision.csv`.** Tiene t = 0, antes de que llegue el reloj de simulación. Hace que la
  primera $\Delta t$ valga hasta 3800 s. `macro_analisis.py` acota $\Delta t$ a 0.5 s.
- **Sellos de tiempo con fluctuaciones.** El ciclo de control va por reloj de pared, y dos filas seguidas pueden
  tener casi el mismo t simulado. Con `np.gradient`, `analizar_mision.py` daría picos de hasta 52 m/s. Aquí la
  velocidad se calcula con diferencias centradas en ±2 muestras, y se informa el p99 en lugar del máximo.
- **`analizar_mision.py` con un solo prefijo.** Imprime el error de cada civil frente a la verdad del `.world`
  aunque la misión tenga civiles movidos: usa `cab` en lugar de `cab_p`. La tabla comparativa sí usa la verdad
  correcta.
- **`*_parametros.txt` no guarda** `completar_cobertura`, `h_max`, `r_espiral` ni `vueltas_min`. Las misiones
  `t_arquimedes_yunet_*` se hicieron antes de que existiera la cobertura (su CSV no tiene esa columna). Hoy el
  valor por defecto es `completar_cobertura = true`, así que no se pueden repetir con los parámetros por defecto.
- **La simulación de la web se cerró dos veces** durante las tandas (PLAN §15). Ninguna de las 32 misiones
  analizadas está afectada: todas terminan en `FIN` sobre la plataforma.

---

## 9. Limitaciones e incertidumbre

1. **Pocas misiones por configuración (2–3).** Con 3/3, el intervalo de Clopper-Pearson al 95 % va del 29 al
   100 %. Con 0/3, del 0 al 71 %. Solo el zigzag, juntando cascadas y civiles movidos, llega a 12/12 (74–100 %).
2. **El simulador es casi determinista.** Las repeticiones con la misma configuración duran lo mismo con
   ±0.1–0.2 s, salvo `default` (119–132 s, por una aproximación). Repetir apenas añade información: lo que importa
   es variar las condiciones. Solo se han probado **3 distribuciones de civiles**, y todas dentro del cuadrado de
   búsqueda.
3. **Las diferencias pequeñas no son significativas.** Por ejemplo, los 0.1 s entre YuNet y `alt2`, o los 4 s de
   `default`. Las diferencias de ≥ 30 s y los civiles perdidos sí lo son: se repiten en todas las misiones.
4. **Pocas ROIs a gran altura en la evaluación offline:** 3 a 15 m y 4 a 20 m. Que YuNet confirme a 20 m está
   respaldado en vivo (confirmaciones a 19.5–20.1 m en Arquímedes y el ascenso), pero no está medido con caras
   negativas a esa altura.
5. **La verdad de la cabeza es aproximada.** El desplazamiento de 1.1 m es una estimación, y el error de 0.13 m
   es una cota superior (§5.5).
6. **No se ha probado:**
   - el zigzag con solape ≥ 0.25 (§2.9);
   - civiles fuera del cuadrado o cerca de su borde;
   - otra pista GPS u otra altura de búsqueda;
   - el detector en condiciones visuales distintas: el agua del simulador es muy estable, H 102 ± 5.

---

## 10. Recomendación final y trabajo pendiente

**Configuración recomendada** para cuando no se conoce la distribución de los civiles:

| Parámetro | Valor | Respaldo |
|---|---|---|
| `estrategia` | `zigzag` | 12/12 misiones con 6/6, también con los civiles movidos (§6) |
| `cascada` | `yunet` | 97 % de las ROIs, 0 falsos, 1.46 ms; confirma al pasar a 12 m (§4) |
| `h_busqueda` | 12 m | Huella de 13.6 × 10.2 m; YuNet y `alt2` confirman sin bajar |
| `v_busqueda`, `v_transito` | 5 m/s | 119 s con frenado; ir más despacio no aporta fiabilidad (§7) |
| `a_frenado` | 0.8 m/s² | Desvío ≤ 0.71 m; sin él se pierde un civil a 5 m/s |
| Registro | radio 1.5 m, 3 de 5 | 0 duplicados en 178 confirmaciones. Con la actitud, cualquier radio de 0.5 a 5 m funciona (§5.2) |

**Alternativa:** si se sabe que los civiles están agrupados alrededor de la pista, `arquimedes` sin cobertura
tarda 91 s, un 24 % menos. Pero pierde civiles en cuanto se reparten, y con la cobertura activada es más lenta que
el zigzag. Para la entrega, el zigzag es la opción segura.

**Pendiente** (por orden de impacto esperado):

1. **Solape del zigzag de 0.25** (o ≥ 0.25 con margen), para que no queden franjas donde un civil solo se ve
   cortado (§2.9). Añade, como mucho, una calle más.
2. **Más distribuciones de civiles** (≥ 10 semillas, algunas con civiles en el borde del cuadrado). Así se podrá
   dar la fiabilidad con un intervalo útil.
3. **Una espiral que cubra el cuadrado entero**, centrada en la pista, en lugar de completar con calles. O un
   zigzag con calles más largas, para reducir el tiempo perdido en frenar.
4. **Guardar todos los parámetros de la misión** en `*_parametros.txt` y escribir el tiempo de simulación con más
   cifras (§8.3).
5. Medir el sesgo de la cabeza sobre la textura, para separar la exactitud del estimador de la de la referencia.
6. La versión en un solo fichero para el editor de Unibotics (Fase 6).

---

## Índice de figuras

| Figura | Fichero | Contenido |
|---|---|---|
| 1 | `01_geometria_camara.png` | Huella, área esperada de un civil frente a las 20 126 manchas, y tamaño de la cara con la ampliación |
| 2 | `02_hsv_rangos.png` | Histogramas H–S y S–V de 6 capturas con los rangos del código |
| 3 | `03_segmentacion.png` | ms por fotograma, coste frente al número de manchas y coste por etapa según la altura |
| 4 | `04_orientacion_roi.png` | Error de la dirección de la cabeza y ROIs enderezadas de 5 a 20 m |
| 5 | `05_proyeccion_inclinacion.png` | Error nivelado frente a h·tanθ, y el error con y sin actitud en dos vuelos |
| 6 | `06_caras_altura.png` | Acierto offline de 5 detectores, acierto en vivo quieto, en movimiento y con 3 de 5, y coste por ROI |
| 7 | `07_registro_sensibilidad.png` | Pistas y confirmados frente al radio (nivelado frente a actitud), y retraso por la votación |
| 8 | `08_trayectorias_estrategias.png` | Trayectorias de las 6 estrategias con la altura, la cobertura y el patrón teórico |
| 9 | `09_tiempos_descubrimiento.png` | Tiempo por estado, curvas de civiles confirmados y cobertura frente al tiempo |
| 10 | `10_civiles_movidos.png` | Zigzag, Arquímedes y Arquímedes con cobertura en las 3 distribuciones aleatorias |
| 11 | `11_velocidad_frenado.png` | Desvío de la calle, velocidad frente a la distancia con el perfil de frenado, y resultado por consigna |
| 12 | `12_arquimedes.png` | Velocidad frente al radio con el límite √(a·r), ascenso h(r) y paso b(h) |
| 13 | `13_confirmados.png` | Error de las 178 confirmaciones, altura y momento de la confirmación por estrategia |
| 14 | `14_decision.png` | Duración frente a civiles encontrados por configuración |
