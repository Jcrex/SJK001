# Guion de presentación · Ver la curva antes de llegar

Guion de **20 diapositivas** (unos 17 min) para generar el deck con el MCP `motor` de Motopress, desde la raíz de
este proyecto. Fuente del contenido: **únicamente `main.pdf`** («Control PID con anticipación por banda del
horizonte para un monoplaza autónomo seguidor de línea: diseño, optimización bayesiana y macroanálisis», Juan Carlos
Rivas Pérez, MUSI · UJI). Sin imágenes ni vídeo: todo es texto, tablas y gráficos **generados** por `fx/grafico.js`
con los números de las Tablas I–IX del paper. Todos los números son **reales** (del paper) salvo el gráfico de la
diapositiva 4, que está **calculado** con Z/(v·T) y así debe indicarse en su nota.

Hilo narrativo: **una observación** (el horizonte ve la curva antes) → **un controlador** que la aprovecha →
**un optimizador** que lo ajusta → **un macroanálisis** que explica lo que el optimizador no ve → **veredicto**.

## Instrucciones para el agente que genere el deck

- **Deck:** créalo con `crear_deck`, nombre `claude-solo` (o el que indique la petición; en el resto del guion,
  `<nombre>`). Se crea en `decks/<nombre>/` de **este proyecto**. Título del documento: «Ver la curva antes de llegar».
- **Estilo:** `estilo: suizo`, `estilos: [suizo, noche, termica]`.
- **Revelados:** pon `data-reveal="auto"` en `<html>` (edita solo esa línea de `decks/<nombre>/index.html`).
- **Diapositivas:** una llamada por diapositiva. Usa `diapositiva_desde_spec` con el tipo indicado y **solo** los
  campos que lista `catalogo` con `parte="tipos"`; `escribir_diapositiva` solo para las marcadas como `libre` con
  HTML propio. Portada, separadores y cierre, siempre con `diapositiva_desde_spec`. No crees efectos en `fx/` ni
  toques el motor.
- **Títulos:** una línea, ≤ 28 caracteres (ya vienen contados). Texto mínimo 22 px.
- **Notas del orador:** campo `notas` en cada diapositiva con el texto de «Notas». Termina cada nota con la fuente:
  «Fuente: main.pdf, §… / Tabla …».
- **Fórmulas:** texto plano con `<i>`, `<sub>`, `<sup>` dentro de `<code>`; sin MathJax.
- **Colores:** solo tokens; los estados siempre con palabra al lado.
- **Verificar:** `revisar` tras cada bloque de diapositivas, `capturar` de las que tienen gráfico o tabla, y al final
  `verificar` en `suizo` y `noche` con `--paso=ultimo`. Corrige desbordes antes de empaquetar con `empaquetar`.

## Mapa del deck

| # | `id` | Sección | Título | Tipo | Gráfico |
|---|---|---|---|---|---|
| 1 | `portada` | Inicio | Ver la curva antes de llegar | portada | — |
| 2 | `resultado` | Inicio | 43,4 s → 5,29 s por vuelta | cifra | — |
| 3 | `problema` | Problema | El error llega tarde | problema | — |
| 4 | `anticipacion` | Problema | Cuánto antes ve cada fila | grafico (líneas) | **calculado** |
| 5 | `hipotesis` | Problema | Cinco hipótesis falsables | checklist | — |
| 6 | `sep-metodo` | Método | Diseño y ajuste | separador | — |
| 7 | `ley` | Método | Un PID y cuatro añadidos | libre | — |
| 8 | `terminos` | Método | Por qué existe cada término | tabla | — |
| 9 | `por-que-tpe` | Método | Por qué TPE y no otro | comparacion | — |
| 10 | `extensiones` | Método | Cuatro parches al TPE | proceso | — |
| 11 | `macro` | Método | Macroanálisis de los ensayos | cifras | — |
| 12 | `sep-resultados` | Resultados | Qué salió y por qué | separador | — |
| 13 | `escalones` | Resultados | El tiempo baja en escalones | grafico (columnas) | **sí** |
| 14 | `giro` | Resultados | El techo era el giro máximo | cifras | — |
| 15 | `fiabilidad` | Resultados | Quién decide la fiabilidad | grafico (barras) | **sí** |
| 16 | `khor` | Resultados | Horizonte: ni poco ni filtro | grafico (columnas) | **sí** |
| 17 | `modelo` | Resultados | Lo que predice el modelo | grafico (barras) | **sí** |
| 18 | `eleccion` | Resultados | Elegida por cota de Wilson | tabla | — |
| 19 | `veredicto` | Cierre | Veredicto de las hipótesis | checklist | — |
| 20 | `cierre` | Cierre | El límite ya es el sensor | cierre | — |

---

## 1 · Portada

- **Tipo:** `portada`. `fondo: "isolineas"`.
- **Kicker:** «SJK001 · Máster Universitario en Sistemas Inteligentes · UJI»
- **Título:** «Ver la curva antes de llegar»
- **Lead:** «PID con anticipación por banda del horizonte para un monoplaza seguidor de línea · optimización
  bayesiana y macroanálisis de 5531 ensayos · Juan Carlos Rivas Pérez»
- **Notas:** «Un coche simulado en Gazebo con ROS 2 sigue una línea roja con una sola cámara. El objetivo: la vuelta
  más rápida posible, y que además termine. Fuente: main.pdf, título y §I.»

## 2 · 43,4 s → 5,29 s por vuelta

- **Tipo:** `cifra`.
- **Kicker:** «resultado · circuito simple · tiempos con 0,35 s de reinicio»
- **Campos:** `valor: 5.29`, `decimales: 2`, `sufijo: " s"`, `etiqueta: "mediana por vuelta de la combinación final
  (w14_v93_v6)"`, `delta: {texto: "−88 % frente al control P (43,4 s)", sentido: "baja"}`,
  `texto: "63 de 65 vueltas completas (97 %) · cota inferior de Wilson 89 % · v_máx = 93 m/s"`,
  `nota: "5531 ensayos · 15 barridos (1346 vueltas) · telemetría de 7872 vueltas"`.
- **Notas:** «Ocho veces más rápido y casi siempre termina. Pero lo interesante no es el número, sino poder explicar
  qué parámetro lo produjo: para eso están los 5531 ensayos. Fuente: main.pdf, Resumen y Tabla IV.»

## 3 · El error llega tarde

- **Tipo:** `problema`, `pasos: true`.
- **Kicker:** «planteamiento · por qué el PID clásico no basta»
- **problema:** titulo «Doble integrador con un fotograma de retraso» · texto «Modelo cinemático: ψ̇ = w, ẏ ≈ v·ψ,
  así que Y(s)/W(s) = v/s² (−180° de fase siempre). El centroide se mide cerca del morro y el giro llega un
  fotograma tarde: la ganancia del lazo crece con v y el margen de fase es negativo.»
- **solucion:** titulo «Leer la pista donde todavía no ha llegado el coche» · texto «Con cabeceo nulo, las filas
  junto al horizonte muestran la pista hasta 12,7 m por delante. Proyectar cada píxel al suelo con
  Z = F·H/(y − c_y) y convertir esa información en giro anticipado.»
- **claves:** «P limpio hasta 10 m/s (43,5 s)» · «oscila desde 14 m/s» · «pierde la línea desde 20 m/s» ·
  «PID manual: 20,2 s a 22 m/s, y ahí se estanca».
- **Notas:** «Cuando el error aparece abajo en la imagen, el coche ya está dentro de la curva. La observación de
  partida: esa curva estaba en la imagen varios fotogramas antes, arriba. Fuente: main.pdf, §I, §III-B, §VI-A.»

## 4 · Cuánto antes ve cada fila

- **Tipo:** `grafico`.
- **Kicker:** «hipótesis central · fotogramas de anticipación Z/(v·T), T = 50 ms»
- **grafico:** `tipo: "lineas"`, `ejeX: "velocidad v (m/s)"`, `ejeY: "fotogramas de anticipación"`, `dec: 1`,
  `resalta: ["fila 240 (Z = 12,7 m)"]`,
  ```json
  {"etiquetas": ["20","30","40","50","60","70","80","93","100"],
   "series": [
     {"nombre": "fila 240 (Z = 12,7 m)",        "valores": [12.7, 8.47, 6.35, 5.08, 4.23, 3.63, 3.18, 2.73, 2.54]},
     {"nombre": "media de la banda (Z = 4,6 m)", "valores": [4.6, 3.07, 2.3, 1.84, 1.53, 1.31, 1.15, 0.99, 0.92]},
     {"nombre": "filas cercanas (Z = 0,2 m)",   "valores": [0.2, 0.13, 0.1, 0.08, 0.07, 0.06, 0.05, 0.04, 0.04]}
   ]}
  ```
- **texto:** «Las 10 filas 240–249 cubren de 2,8 a 12,7 m; la mitad inferior de la imagen, menos de 1 m. En una entrada
  de curva real: error cercano +8 px, horizonte −174 px.»
- **nota:** «Calculado con Z/(v·T) a partir de la geometría calibrada del paper (H = 0,1015 m, c_y = 237,45); no son
  medidas.»
- **Notas:** «A 93 m/s la fila 240 avisa 2,7 fotogramas antes; las filas cercanas, una vigésima de fotograma. Esa
  diferencia es todo el trabajo. Fuente: main.pdf, §V-A, Fig. 2.»

## 5 · Cinco hipótesis falsables

- **Tipo:** `checklist`, `pasos: true`, todos los ítems con `estado: "pendiente"` (el veredicto llega en la 19).
- **Kicker:** «método científico · cada hipótesis con su criterio de rechazo»
- **items:**
  1. «H1 · Horizonte: un término sobre la banda permite ir más rápido. Se rechaza si k_hor > 0 no mejora la tasa de
     vueltas completas.»
  2. «H2 · Lectura por filas: leer de arriba abajo reduce la latencia. Se rechaza si el fotograma llega entero.»
  3. «H3 · Mirada adelantada: L = v·t_m hace el lazo independiente de v. Se rechaza si hace falta ganancia
     programada k_v > 0.»
  4. «H4 · Optimizador: el bayesiano mejora el ajuste manual y el macroanálisis revela el límite. Se rechaza si se
     estanca en 20,2 s.»
  5. «H5 · Calidad del lazo: con giro de sobra, la fiabilidad depende de K_p y T_d. Se rechaza si su importancia
     sigue siendo nula.»
- **Notas:** «Las planteé antes de diseñar nada, cada una con la predicción que la tumbaría. Volveremos a ellas al
  final. Fuente: main.pdf, §IV.»

## 6 · Separador · Método

- **Tipo:** `separador`, `fondo: "hilos"`.
- **Título:** «Diseño y ajuste» · **Lead:** «Un controlador con 13 parámetros, un optimizador que los ajusta y un
  análisis que los explica.»
- **Notas:** «Paso al método: primero la ley de control, luego cómo se ajustó. Fuente: main.pdf, §V.»

## 7 · Un PID y cuatro añadidos

- **Tipo:** `libre` (`escribir_diapositiva`), composición `.cols` (cuerpo + lateral).
- **Kicker:** «ley de control · un paso por fotograma (T = 50 ms)»
- **Cuerpo:** la ecuación (6) en `<code>`, partida en cuatro líneas, cada una con un `.chip` a la derecha:
  - `w = sat±w_máx[ −K′p·e − K′p·Td·Δē/T` → chip «PID del temario (I = 0)»
  - `+ k_ff·v·κ` → chip «prealimentación por curvatura»
  - `− k_hor·e_hor ]` → chip «banda del horizonte»
  - `L = v·t_m · K′p = Kp/(1 + k_v·v)` → chip «mirada adelantada»
- **Lateral (`data-step`):** `.panel` «Perfil de velocidad: v = v_máx/(1 + k_vc·|κ_lejos|), recortado a
  [v_mín, v_máx] y con rampa de aceleración y frenado.» y debajo `.chip` «13 parámetros».
- **Notas:** «Parto del PID de dos grados de libertad del tema 3, con derivada filtrada y anti-windup condicional, y
  le añado cuatro cosas: mirar más lejos cuanto más rápido, girar lo que pide la curva, el término del horizonte y
  frenar según la curva lejana. Fuente: main.pdf, §V-B, ecs. (4)–(9), Fig. 1.»

## 8 · Por qué existe cada término

- **Tipo:** `tabla`, `resaltar: [4]` (la fila del horizonte).
- **Kicker:** «cada parámetro responde a un problema observado»
- **columnas:** «Término» · «Problema que lo trajo» · «Efecto» · «Valor final»
- **filas:**
  - [«Mirada t_m», «zigzag a 22 m/s: la D aportaba más que la P», «cero en −1/t_m; v desaparece del lazo», «0,116 s»]
  - [«Ganancia programada k_v», «ganancia del lazo creciente con v», «redundante con la mirada», «0,016 → 0,00054 s/m»]
  - [«Prealimentación k_ff», «error permanente en curva (1 − k_ff)vκ/K′p», «da el giro vκ del arco», «0,643»]
  - [«Horizonte k_hor», «la observación de partida», «prealimentación y realimentación», «0,0357»]
  - [«Derivada T_d, N», «amortiguar el zigzag», «τ_d = 8,5 ms: casi no filtra», «0,0632 s · 7,42»]
  - [«Integral T_i», «—», «planta ya de tipo 2; restaría 90°», «desactivada»]
  - [«Saturación w_máx», «radio mínimo R = v/w_máx», «límite estructural», «14 rad/s»]
- **nota:** «Anticipación total r_a = k_ff + k_hor·F·Z̄/(2v) = 0,643 + 0,351 = 0,99: cubre casi exactamente el giro vκ
  de cada curva.»
- **Notas:** «Ningún término es decorativo. El optimizador confirmó la teoría por su cuenta: llevó k_v casi a cero,
  porque la mirada adelantada ya hace el lazo invariante con la velocidad. Fuente: main.pdf, §V-C, Tabla II.»

## 9 · Por qué TPE y no otro

- **Tipo:** `comparacion`, `destacar: 3`, `pasos: true`.
- **Kicker:** «optimización bayesiana · cada evaluación es una vuelta en tiempo real (5–45 s)»
- **columnas:**
  1. titulo «Proceso gaussiano» · etiqueta «descartado» · puntos: «eficiente con pocos ensayos» · «coste O(n³) con
     miles» · «supone J suave; aquí salta de 10 a 60–120»
  2. titulo «CMA-ES, genéticos, rejilla» · etiqueta «descartados» · puntos: «robustos o exhaustivos» · «fallos
     binarios y mesetas» · «rejilla: ≈ 10⁷ vueltas» · «difícil inyectar ensayos a mano»
  3. titulo «TPE (Optuna)» · etiqueta «elegido» · puntos: «coste O(n log n)» · «solo usa el orden de J: los saltos
     no deforman el modelo» · «cola, importación y persistencia» · «trae fANOVA»
- **Notas:** «Cinco rasgos decidían: presupuesto de miles, J discontinua, resultado ruidoso (con los mismos
  parámetros se repetía solo el 44–48 % de las veces), 10–11 dimensiones y un espacio que cambia durante el estudio.
  Fuente: main.pdf, §V-F, Tabla III.»

## 10 · Cuatro parches al TPE

- **Tipo:** `proceso`, `vertical: true`, `pasos: true`.
- **Kicker:** «extensiones propias · cada una corrige un defecto observado»
- **pasos_proceso:**
  1. titulo «Ventana móvil» · detalle «si los mejores rozan un borde, el rango se desplaza un 25 %: v_máx pasó de
     16–40 a 93–102 m/s»
  2. titulo «Ensayos en caliente» · detalle «combinaciones propuestas a mano desde el panel en vivo»
  3. titulo «Clasificación por repeticiones» · detalle «el #595 se confirmó 24 veces y completó 2: se ordena por la J
     media, choques incluidos»
  4. titulo «Repetición inmediata» · detalle «hasta 5 repeticiones; se abandona al primer fallo»
- **texto:** «Objetivo por vuelta: J = t_vuelta + α·e_rms/100 + β·n±w; si falla, J = 60·(2 − f).»
- **Notas:** «TPE tenía tres defectos en la práctica: premiaba vueltas con suerte, se quedaba en los bordes y no podía
  cambiar la estructura. Los dos primeros se arreglan dentro del optimizador; el tercero, no. Fuente: main.pdf,
  §V-F, ec. (13).»

## 11 · Macroanálisis de los ensayos

- **Tipo:** `cifras`, `pasos: true`.
- **Kicker:** «el optimizador explora; el macroanálisis explica»
- **items:** `{valor: 5531, etiqueta: "ensayos del optimizador (simple_v1–v7)"}` ·
  `{valor: 1346, etiqueta: "vueltas en 15 barridos de un parámetro"}` ·
  `{valor: 7872, etiqueta: "vueltas con telemetría por fotograma"}` ·
  `{valor: 4599, etiqueta: "combinaciones exactas de parámetros"}`
- **nota:** «Bosque aleatorio por métrica (completar, tiempo, oscilación) e importancia por permutación; solo se
  interpreta si predice fuera de muestra (AUC, R² > 0,10). Por separado para w_máx = 6, 12 y 14. Confirmación con
  barridos barajados, Kruskal–Wallis y Fisher.»
- **Notas:** «J mezcla tiempos de 5 con fallos de 100, así que separé las métricas. Y analicé por régimen de giro
  máximo, porque quién manda cambia con él. Fuente: main.pdf, §V-G.»

## 12 · Separador · Resultados

- **Tipo:** `separador`, `fondo: "radar"`.
- **Título:** «Qué salió y por qué» · **Lead:** «Escalones, un techo escondido y un horizonte que también
  realimenta.»
- **Notas:** «Ahora, los resultados. Fuente: main.pdf, §VI.»

## 13 · El tiempo baja en escalones

- **Tipo:** `grafico`.
- **Kicker:** «evolución · circuito simple, tiempos con 0,35 s de reinicio»
- **grafico:** `tipo: "columnas"`, `unidad: " s"`, `dec: 2`, `cero: true`, `valores: true`, `resalta: ["Final"]`,
  ```json
  {"datos": [["P, 10 m/s", 43.4], ["PID manual", 20.2], ["+ horizonte", 15.1], ["ventana, w6", 8.95],
             ["w_máx 12", 6.4], ["barridos", 5.76], ["v5, 95 m/s", 5.25], ["w14, 99 m/s", 5.0], ["Final", 5.29]]}
  ```
- **texto:** «Cada escalón coincide con un cambio de estructura: horizonte (20,2 → 15,1 s, completas del 85 al 99 %),
  liberar el giro (8,95 → 6,4 s) y subir v_máx con el PID reajustado.»
- **nota:** «w14 a 99 m/s rondaba 5,0 s pero con solo 60–76 % de completas; el final es más lento y más fiable.»
- **Notas:** «No es una rampa: son escalones. Entre ellos, la tasa de completas cae al 50–60 %, porque el optimizador
  empuja siempre al borde de estabilidad. Fuente: main.pdf, §VI-A, Tabla IV, Fig. 3.»

## 14 · El techo era el giro máximo

- **Tipo:** `cifras`, `pasos: true`.
- **Kicker:** «H4 · el optimizador se estancó en 8,95 s; el macroanálisis encontró por qué»
- **items:** `{valor: 91, sufijo: " %", etiqueta: "de los fallos, en las dos chicanes (w_máx = 6)"}` ·
  `{valor: 60, sufijo: " %", etiqueta: "del tiempo con el giro saturado en la chicane norte en los choques"}` ·
  `{valor: 6, sufijo: " m", etiqueta: "radio mínimo a 37 m/s y 6 rad/s"}` ·
  `{valor: 140, etiqueta: "de 140 vueltas completas con w_máx ≥ 7 (antes 19/20)"}`
- **nota:** «Con w_máx = 12 el tiempo bajó de 8,95 a 6,4 s (94 % completas). Se fijó 14 como compromiso: con 16 o más
  el coche se pasa en la primera curva.»
- **Notas:** «Ésta es la lección metodológica: TPE ajustaba dentro de una estructura con techo. Con 6 rad/s el coche
  físicamente no podía trazar la chicane. Lo vio el macroanálisis y lo confirmó un barrido. Fuente: main.pdf, §VI-D,
  Fig. 5.»

## 15 · Quién decide la fiabilidad

- **Tipo:** `grafico`.
- **Kicker:** «importancia por permutación sobre completar la vuelta · suma 1 por régimen»
- **grafico:** `tipo: "barras"`, `dec: 2`, `ejeX: "importancia"`,
  ```json
  {"etiquetas": ["v_máx", "k_v_curva", "k_hor", "T_d", "K_p", "k_ff", "t_m"],
   "series": [
     {"nombre": "w_máx = 6 (AUC 0,96)",  "valores": [0.11, 0.69, 0.14, 0.00, 0.00, 0.01, 0.03]},
     {"nombre": "w_máx = 12 (AUC 0,71)", "valores": [0.45, 0.18, 0.05, 0.04, 0.04, 0.04, 0.04]},
     {"nombre": "w_máx = 14 (AUC 0,72)", "valores": [0.04, 0.06, 0.14, 0.31, 0.11, 0.06, 0.07]}
   ]}
  ```
- **texto:** «La fiabilidad cambia de dueño: con 6 rad/s, cuánto frenar; con 12, la velocidad; con 14, cómo gira el PID
  (T_d 31 %, k_hor 14 %, K_p 11 %). El tiempo, en cambio, es siempre v_máx (88–98 %).»
- **nota:** «Con T_d ≥ 0,069 y K_p ≥ 0,011 se completa ≈ 68 %; con ambos bajos, menos del 50 %. A v_máx ≥ 97 nada
  predice (AUC 0,46).»
- **Notas:** «Durante casi todo el estudio K_p y T_d tuvieron importancia nula: el PID estaba en una meseta. Cuando
  el giro dejó de saturar, volvieron a decidir. Fuente: main.pdf, §VI-E, Tabla VI, Figs. 6–7.»

## 16 · Horizonte: ni poco ni filtro

- **Tipo:** `grafico`.
- **Kicker:** «H1 · barrido a 84 m/s (w_máx = 12), 20 vueltas por valor»
- **grafico:** `tipo: "columnas"`, `unidad: "/20"`, `dec: 0`, `cero: true`, `valores: true`,
  `ejeY: "vueltas completas de 20"`, `resalta: ["k_hor 0,04"]`,
  ```json
  {"datos": [["k_hor 0,03", 6], ["k_hor 0,04", 20], ["k_hor 0,05", 19], ["k_hor 0,064", 15],
             ["filtro τ 0,05 s", 0], ["filtro τ 0,10 s", 0], ["filtro τ 0,15 s", 0]]}
  ```
- **texto:** «Poco horizonte no anticipa; mucho hace zigzag. Y filtrarlo, aunque sea un fotograma, destruye el lazo
  (0/20 frente a 15/20 sin filtro, a 88 m/s).»
- **nota:** «El óptimo baja con la velocidad: 0,064 a 75 m/s → 0,036 a 93 m/s. Con k_hor < 0,02 solo se completó el
  16 % de las vueltas, frente al 57–65 % entre 0,02 y 0,05.»
- **Notas:** «e_hor ≈ −F(y⟨1/Z⟩ + ψ + κZ̄/2): además de la curva que viene, contiene rumbo y posición. Es
  realimentación, y por eso retrasarla la desestabiliza. Fuente: main.pdf, §VI-B, Tabla V, ec. (11).»

## 17 · Lo que predice el modelo

- **Tipo:** `grafico`.
- **Kicker:** «modelo discreto linealizado · radio espectral ρ (inestable si ρ ≥ 1)»
- **grafico:** `tipo: "barras"`, `dec: 3`, `ejeX: "radio espectral ρ"`, `resalta: ["Final, 93 m/s"]`,
  ```json
  {"datos": [["P cercano, 10 m/s", 1.016], ["P cercano, 20 m/s", 1.197], ["P + mirada, 93 m/s", 0.926],
             ["P + D + mirada, 93", 0.887], ["Final, 93 m/s", 0.681], ["Final sin D", 0.758],
             ["k_hor = 0,064", 0.489], ["k_hor = 0,10", 1.182], ["filtro 0,05 s", 0.895], ["filtro 0,10 s", 0.984]]}
  ```
- **texto:** «Reproduce cinco hechos: el P cercano se vuelve inestable al acelerar; con mirada, ρ casi no depende de
  v; la D amortigua; k_hor tiene un crítico ≈ 0,093; filtrar lleva ρ a ~1.»
- **nota:** «El final conserva 5,2 dB de margen de ganancia; con k_hor = 0,064 quedan 2,3 dB.»
- **Notas:** «Es un modelo de recta, sin saturación: sirve para tendencias, no para números exactos. Aun así explica
  por qué k_hor no se puede subir ni filtrar. Fuente: main.pdf, §V-D, §VI-G, Tabla VII, Fig. 9.»

## 18 · Elegida por cota de Wilson

- **Tipo:** `tabla`, `resaltar: [0]`.
- **Kicker:** «selección final · 56 combinaciones con ≥ 20 vueltas»
- **columnas:** «Combinación» · «Vueltas» · «Completas» · «Cota 95 %» · «Mediana»
- **filas:**
  - [«w14_v93_v6», 65, «63 (97 %)», «0,89», «5,29 s»]
  - [«la misma a 92 m/s», 40, «37 (92 %)», «0,80», «5,34 s»]
  - [«la misma a 98 m/s», 20, «19 (95 %)», «0,76», «5,07 s»]
  - [«w14_v95_kvc18», 41, «35 (85 %)», «0,72», «5,19 s»]
  - [«w12_v86_kh045», 20, «20 (100 %)», «0,84», «5,76 s»]
  - [«mejor de simple_v7», 10, «10 (100 %)», «0,72», «5,30 s»]
- **nota:** «La cota castiga las rachas cortas: 10/10 da 0,72 y 20/20, 0,84. A 97, 99 y 99,7 m/s la misma combinación
  dio 65–75 %: aquella tanda de 19/20 fue suerte.»
- **Notas:** «No elegí la vuelta más rápida, sino la fiabilidad mejor demostrada. Fuente: main.pdf, §V-G, §VI-H,
  Tabla VIII, ec. (14).»

## 19 · Veredicto de las hipótesis

- **Tipo:** `checklist`, `pasos: true`. El estado lleva siempre la palabra en el texto.
- **Kicker:** «discusión · contraste de hipótesis»
- **items:**
  1. `estado: "revisar"` · «H1 aceptada con matices · 20,2 → 15,1 s; su óptimo baja con v y no admite filtro»
  2. `estado: "fallo"` · «H2 rechazada · el fotograma llega entero; percepción 1,2 ms frente a 50 ms»
  3. `estado: "hecho"` · «H3 aceptada · k_v → 0,0005 y lazo invariante con v en el modelo»
  4. `estado: "revisar"` · «H4 aceptada con matices · TPE llegó a 8,95 s; el salto a 5,29 s necesitó el
     macroanálisis»
  5. `estado: "hecho"` · «H5 aceptada (efecto moderado) · con w_máx = 14: T_d 31 %, K_p 11 %; AUC 0,72»
- **texto:** «Amenazas: un solo circuito, coche cinemático sin derrape y ruido de ±10–15 puntos con 20 vueltas.»
- **Notas:** «Cuatro con apoyo, una rechazada. La lectura por filas no aporta nada en simulación porque la imagen
  llega de una vez. Fuente: main.pdf, §VII, Tabla IX.»

## 20 · El límite ya es el sensor

- **Tipo:** `cierre`, `fondo: "topo"`.
- **Título:** «El límite ya es el sensor»
- **Lead:** «El optimizador explora, pero no explica. La anticipación decide hasta dónde se llega; la calidad del PID,
  con qué fiabilidad. A 20 Hz y 12,7 m de alcance, a 93 m/s la primera curva se ve solo 2,7 fotogramas antes.»
- **Notas:** «Trabajo futuro: separar curva y rumbo en e_hor, programar k_hor con la velocidad, validar en los otros
  cinco circuitos, comparar con MPC o asignación de polos y optimizar directamente la cota de Wilson. Gracias.
  Fuente: main.pdf, §VIII.»

---

## Reglas de contenido

- Solo el gráfico de la diapositiva 4 está calculado (y lo dice su nota); el resto de números sale de `main.pdf`.
  No añadas datos que no aparezcan en este guion.
- Series categóricas en orden fijo (`cat-1…cat-3` = w_máx 6, 12, 14 en la diapositiva 15).
- El texto de los gráficos usa `fg`, `fg-2` o `fg-3`, nunca el color de la serie.
- No toques `engine/`, `themes/` ni `fx/` del motor.
