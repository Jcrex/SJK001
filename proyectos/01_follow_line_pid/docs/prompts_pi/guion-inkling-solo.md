# Guion de presentación · PID con anticipación por banda del horizonte

Guion de **16 diapositivas** para generar el deck con el MCP `motor` de Motopress, desde la raíz de este proyecto.
Fuente del contenido: **únicamente `main.pdf`** (el paper de Juan Carlos Rivas Pérez: «Control PID con anticipación
por banda del horizonte para un monoplaza autónomo seguidor de línea»). No se usa `docs/ESTUDIO_PID.md`, ni imágenes
del repositorio ni vídeo: todo el contenido se escribe en el guion y los gráficos son **generados** por `fx/grafico.js`
a partir de datos de la Tabla IV–VIII del paper. Los números citados son **reales** (del paper), excepto el gráfico de
la diapositiva 5, que está **calculado** con la fórmula Z/(v·T) del Apéndice (indicar «calculado» en su nota).

## Instrucciones para el agente que genere el deck

- **Deck:** créalo con `crear_deck`. Se crea en `decks/<nombre>/` de **este proyecto**. El nombre es `inkling-solo`
  (o el que indique la petición). En el resto del guion, `<nombre>` es ese nombre. Título del documento:
  «PID que mira al horizonte».
- **Estilo:** en `crear_deck`, `estilo: suizo` y `estilos: [suizo, nube, noche]` (suizo = editorial de datos).
- **Revelados:** `data-reveal="auto"` en `<html>`: edita solo esa línea de `decks/<nombre>/index.html`. Cada
  «Escena» de este guion es un paso (`data-step`); la escena 1 es lo que se ve al entrar (sin `data-step`).
- **Diapositivas:** una llamada por diapositiva, `diapositiva_desde_spec` cuando el tipo exista (campos con
  `catalogo` y `parte="tipos"`) y `escribir_diapositiva` para lo demás. Usa solo piezas y efectos que ya existen:
  no crees archivos en `fx/` ni toques el motor.
- **Títulos:** una línea, ≤ 28 caracteres (ya vienen ajustados abajo). Texto mínimo 22 px.
- **Notas del orador:** cada diapositiva lleva su `<aside class="notes">` con el texto de «Notas» (~1 min por
  diapositiva, unos 16 min en total).
- **Imágenes y vídeo:** **ninguna**. No copiar nada, no referenciar `docs/img/` ni el vídeo `.mp4`. Todo lo visual
  es texto, fórmulas en mono (`<code>`) o gráficos generados con `fx/grafico.js`.
- **Fórmulas:** texto con `<i>`, `<sub>` y `<sup>` en fuente mono (`.readout` o `<code>`); no hace falta MathJax.
- **Verificar** con las herramientas del MCP: `revisar`, `capturar` en cada diapositiva y, al final, `verificar` en
  `suizo` y `noche` con el último paso revelado. Corrige desbordes y solapes antes de empaquetar. Empaqueta con
  `empaquetar`: queda en `output/<nombre>.html` de este proyecto.

## Mapa del deck

| # | `id` | Sección (`data-section`) | Título | Tipo Motopress | ¿Gráfico? |
|---|---|---|---|---|---|
| 1 | `portada` | Inicio | PID que mira al horizonte | portada | No (fondo animado) |
| 2 | `resultado` | Inicio | 43,4 s → 5,29 s | libre (cifras + chips) | No |
| 3 | `problema` | Problema | Por qué falla el PID clásico | problema | No |
| 4 | `plataforma` | Problema | Plataforma y geometría | tabla | No (tabla) |
| 5 | `idea` | Problema | El horizonte ve la curva antes | gráfico de líneas | **Sí** (líneas, generado) |
| 6 | `hipotesis` | Problema | Cinco hipótesis falsables | checklist | No |
| 7 | `ley-control` | Método | Ley de control: 4 términos | libre (ecuación + 4 bloques) | No |
| 8 | `terminos` | Método | Origen de cada término | tabla | No (tabla) |
| 9 | `optimizador` | Método | TPE + 4 extensiones | libre (fórmula + extensiones) | No |
| 10 | `macroanalisis` | Método | Macroanálisis | proceso + cifras | No |
| 11 | `evolucion` | Resultados | Cada salto, un cambio de estructura | gráfico de columnas | **Sí** (columnas, generado) |
| 12 | `limite-giro` | Resultados | El límite era el giro máximo | libre (cifras + tabla) | No |
| 13 | `pesos` | Resultados | Qué decide cada métrica | gráfico de columnas agrupadas | **Sí** (agrupadas, generado) |
| 14 | `horizonte` | Resultados | Horizonte: ni poco ni filtrado | tabla | No (tablas) |
| 15 | `decision` | Resultados | Elección por cota de Wilson | tabla | No (tabla) |
| 16 | `cierre` | Cierre | Veredicto y conclusiones | libre (checklist + conclusiones) | No |

---

## 1 · Portada

- **Tipo:** `portada` (`class="slide is-plain cover"`, `data-fx="backdrop"`, `data-painter="topo"`,
  `data-title-fx="auto"`).
- **Kicker:** «SJK001 · Máster Universitario en Sistemas Inteligentes · UJI»
- **Título (h1 xl):** «PID que mira al horizonte»
- **Lead:** «Control con anticipación para un monoplaza seguidor de línea: diseño, optimización bayesiana y
  macroanálisis de 5531 ensayos.»
- **Pie pequeño:** «Juan Carlos Rivas Pérez · noviembre 2026»
- **Gráfico:** no. **Pasos:** ninguno.
- **Notas:** «Voy a presentar cómo pasé un seguidor de línea de 43 segundos por vuelta a 5,3 s, y sobre todo qué
  aprendí al analizar todos los ensayos del optimizador: qué parámetro decide qué y por qué.»

## 2 · De 43,4 s a 5,29 s

- **Tipo:** `libre`, composición `.cols` (cuerpo + lateral de 500 px).
- **Kicker:** «resultado · circuito simple · Gazebo + ROS 2»
- **Escena 1 (izquierda, rejilla 2×2 de `.cifra`):**
  - `43.4` → `5.29` con sufijo « s» (dos cifras: «control P a 10 m/s» y «final, mediana, w14_v93_v6») y
    `<span class="cifra-delta baja"><b>▼ baja</b> −88 %</span>`.
  - `97` sufijo « %» · etiqueta «vueltas completas (63/65) · cota Wilson 89 %».
  - `93` sufijo « m/s» · etiqueta «velocidad máxima elegida (v_max)».
- **Escena 2 (`data-step`, fila de `.chip` bajo las cifras):** «5531 ensayos» · «15 barridos (1346 vueltas)» ·
  «7872 vueltas con telemetría» · «4599 combinaciones exactas» · «13 parámetros».
- **Lateral (escena 1):** `.panel.chispa` con la frase «El tiempo baja en escalones y cada escalón coincide con un
  cambio de estructura: la banda del horizonte, liberar el giro máximo y subir v_max.»
- **Gráfico:** no.
- **Notas:** «Este es el resultado: casi ocho veces más rápido y fiable, 63 de 65 vueltas. Detrás hay más de cinco mil
  ensayos y la telemetría de casi ocho mil vueltas, que es lo que permite explicar el resultado y no solo enseñarlo.»

## 3 · Por qué falla el PID clásico

- **Tipo:** `problema` (`class="slide is-plain"`).
- **Kicker:** «planteamiento · la planta y el error»
- **Problema:** titulo «Doble integrador + fotograma de retraso» · texto «El coche es cinemático: ψ̇ = w y ẏ ≈ v·ψ,
  Y(s)/W(s) = v/s². El error se mide cerca del morro (fila ~470, Z ≈ 0,14–0,2 m) y el giro llega con 1 fotograma de
  retraso: la ganancia del lazo crece con v y el margen de fase es negativo.»
- **Solución:** titulo «Medir más lejos y anticipar» · texto «Proyectar la línea al suelo (Z = F·H/(y − c_y)) y mirar
  la banda de filas cercanas al horizonte, que ve la curva 2,7 fotogramas antes que las filas de abajo.»
- **Claves:** «P limpio hasta 10 m/s (43,5 s)» · «oscila desde 14 m/s (3,2–3,8 cambios de signo de w por segundo)» ·
  «pierde la línea desde 20 m/s» · «línea base: PID manual 20,2 s a 22 m/s».
- **Gráfico:** no.
- **Notas:** «Como la planta es un doble integrador y el error llega tarde, el PID clásico se queda sin margen al
  acelerar. La idea central es leer la línea más lejos: las filas altas de la imagen muestran la pista a 10–13 m,
  por delante del coche.»

## 4 · Plataforma y geometría

- **Tipo:** `tabla`, con lateral `.note` en el mismo slide si cabe.
- **Kicker:** «plataforma · datos medidos en la fase 0»
- **Columnas:** «Dato» · «Valor»
- **Filas (8):**
  - [«Imagen y frecuencia», «640 × 480 BGR, 20 Hz»]
  - [«Periodo de muestreo», «T = 50 ms»]
  - [«Campo de visión horizontal», «90° (F = 320 px)»]
  - [«Fila del horizonte», «≈ 237,5 (cabeceo 0°)»]
  - [«Alcance de la línea», «Z máx ≈ 12,7 m (fila 240)»]
  - [«Coste de la percepción», «≈ 1,2 ms por fotograma»]
  - [«Longitud de la vuelta», «≈ 426 m»]
  - [«Límites HAL», «ninguno en v ni en w»]
- **Nota bajo la tabla:** «Geometría calibrada: cabeceo nulo, altura efectiva H = 0,1015 m, punto principal (320, 237,45).
  El coche mide el giro real con el 98,6 % de seguidor al mandado y un fotograma de retraso, hasta unos 16,5 rad/s.»
- **Gráfico:** no.
- **Notas:** «La cámara ve 12,7 m por delante de la línea roja. La captación cuesta 1,2 ms por fotograma, despreciable
  frente a los 50 ms entre fotogramas. No hay límites de velocidad ni de giro en el control de alto nivel: todo lo que
  vaya a hacer el coche, lo harán los términos del controlador.»

## 5 · El horizonte ve la curva antes

- **Tipo:** `grafico` (tipo «lineas») + lateral `.cols`.
- **Kicker:** «hipótesis central · proyección píxel → suelo»
- **Escena 1 — gráfico de líneas (generado):** fotogramas de anticipación Z/(v·T), T = 0,05 s.
  `data-eje-x="velocidad v (m/s)"`, `data-eje-y="fotogramas de anticipación"`, `data-dec="1"`,
  `data-resalta="fila 240 (Z = 12,7 m)"`. Datos:

  ```json
  {"etiquetas": ["20","30","40","50","60","70","80","93","100"],
   "series": [
     {"nombre": "fila 240 (Z = 12,7 m)",       "valores": [12.7, 8.47, 6.35, 5.08, 4.23, 3.63, 3.18, 2.73, 2.54]},
     {"nombre": "media de la banda (Z = 4,6 m)","valores": [4.6, 3.07, 2.3, 1.84, 1.53, 1.31, 1.15, 0.99, 0.92]},
     {"nombre": "filas cercanas (Z = 0,2 m)",  "valores": [0.2, 0.13, 0.1, 0.08, 0.07, 0.06, 0.05, 0.04, 0.04]}
   ]}
  ```

  Nota bajo el gráfico: «Calculado con Z/(vT) a partir de la geometría calibrada del paper (Fig. 2b).»
- **Lateral (escena 1):** `.panel` con la fórmula «Z = F·H / (y − c_y)» y la frase «Las 10 filas 240–249 cubren de
  2,8 a 12,7 m; las 240 filas inferiores, menos de 1 m.»
- **Escena 2 (`data-step`, lateral):** `.panel.chispa` con el dato de pista: «Entrada de curva: error cercano
  **+8 px**, horizonte **−174 px**: la banda ya ve la curva.» y la ecuación
  «e_hor ≈ −F ( y·⟨1/Z⟩ + ψ + κ·Z̃/2 )» con tres etiquetas bajo los sumandos: posición · rumbo · curva por venir.
- **Gráfico:** **sí**, líneas generadas con `fx/grafico.js`.
- **Notas:** «Con cabeceo nulo, la parte alta de la imagen ve 13 metros por delante. A 93 m/s eso son 2,7 fotogramas
  de aviso; las filas de abajo dan una vigésima. Ojo a la ecuación: el horizonte no solo ve la curva, también contiene
  rumbo y posición. Eso lo convierte en realimentación, y lo veremos en los resultados.»

## 6 · Cinco hipótesis falsables

- **Tipo:** `checklist` con `pasos: true` (los cinco ítems en estado «pendiente»; el veredicto llega en la 16).
- **Kicker:** «método científico · cada hipótesis con su criterio de rechazo»
- **Escenas 1–5 (un `data-step` por ítem):**
  1. «**H1 Horizonte** · un término sobre la banda permite ir más rápido. *Se rechaza si k_hor > 0 no mejora la tasa
     de vueltas completas.*»
  2. «**H2 Lectura por filas** · leer de arriba abajo reduce la latencia. *Se rechaza si el fotograma llega entero o
     el cálculo es despreciable.*»
  3. «**H3 Mirada adelantada** · L = v·t_m hace el lazo invariante con v. *Se rechaza si el optimizador necesita
     ganancia programada k_v > 0.*»
  4. «**H4 Optimizador** · el bayesiano mejora el ajuste manual y el macroanálisis revela el límite. *Se rechaza si se
     estanca en 20,2 s.*»
  5. «**H5 Calidad del lazo** · con giro de sobra, la fiabilidad pasa a depender de K_p y T_d. *Se rechaza si su
     importancia sigue siendo nula con w_máx alto.*»
- **Gráfico:** no.
- **Notas:** «Antes de tocar nada planteé cinco hipótesis con su forma de rechazarlas. Al final volveré a ellas con
  el veredicto.»

## 7 · Ley de control: 4 términos

- **Tipo:** `libre` (`.cols`, cuerpo + lateral). Sin SVG, todo texto y mono.
- **Kicker:** «ley de control · un paso por fotograma»
- **Escena 1 (izquierda):** la ecuación (6) en mono, partida en tres líneas con su etiqueta:
  - «w = sat_±w_máx[ −K′_p·e − K′_p·T_d·Δē/T » → `.chip` «PID (I = 0)»
  - « + k_ff·v·κ » → `.chip` «prealimentación»
  - « − k_hor·e_hor ]» → `.chip` «horizonte»
- **Lateral (escena 1):** e medido en L = v·t_m (mirada) · K′_p = K_p/(1 + k_v·v) · v = v_máx/(1 + k_vc·|κ_lejos|)
  con rampa. `.chip` «13 parámetros · percepción 1,2 ms por fotograma».
- **Escena 2 (`data-step`, lateral):** el perfil de velocidad: «v = v_máx/(1 + k_vc·|κ_lejos|), recortado a
  [v_min, v_máx], con aceleración/frenado limitadas» y «e = −F·Y(L)/L».
- **Gráfico:** no.
- **Notas:** «Parto del PID de dos grados de libertad del temario, con derivada filtrada y anti-windup, y le añado
  cuatro cosas: mirar más lejos cuanto más rápido voy, girar lo que pide la curva, el término del horizonte y un
  perfil de velocidad que frena según la curva lejana.»

## 8 · Origen de cada término

- **Tipo:** `tabla` (7 filas, columnas «Término · Por qué apareció · Qué hace (matemática) · Valor final»).
- **Kicker:** «cada parámetro resuelve un problema observado»
- **Filas:**

  | Término | Por qué apareció | Qué hace | Valor final |
  |---|---|---|---|
  | Mirada t_m | zigzag a 22 m/s: la D aportaba más que la P | cero en −1/t_m; **v desaparece del lazo** | 0,116 s (techo: Z_máx/v = 0,137) |
  | Ganancia programada k_v | ganancia creciente con v | redundante con la mirada | 0,016 → **0,0005** s/m |
  | Prealimentación k_ff | error permanente en curva (1 − k_ff)vκ/K′_p | da el giro vκ que pide el arco | 0,643 |
  | Horizonte k_hor | la observación de partida | prealimentación **y** realimentación | 0,0357 |
  | Derivada T_d, N | amortiguar el zigzag | τ_d = 8,5 ms: casi no filtra | 0,0632 s · 7,42 |
  | Integral T_i | — | planta ya de tipo 2; restaría 90° | 0 (desactivada) |
  | Saturación w_máx | radio mínimo R = v/w_máx | límite estructural | 14 rad/s |

- **Escena 2 (`data-step`, `.note` bajo la tabla):** «Reparto de la anticipación: r_a = k_ff + k_hor·F·Z̄/(2v) =
  0,643 + 0,351 = **0,99** ≈ 1 → la anticipación cubre el giro teórico de la curva (antes: 1,57 → 1,38 → 1,08).»
- **Gráfico:** no.
- **Notas:** «Ningún término está por estética. Con la mirada adelantada la velocidad se cancela de la función de
  transferencia, y el optimizador lo confirmó por su cuenta llevando la ganancia programada a casi cero. Y la suma de
  prealimentación y horizonte acabó dando prácticamente el giro exacto que pide cada curva.»

## 9 · TPE + cuatro extensiones

- **Tipo:** `libre`, `.cols` (cuerpo + lateral).
- **Kicker:** «optimización bayesiana · Optuna, TPE multivariante»
- **Escena 1 (izquierda, `.panel` con fórmula en mono):**
  «J = t_vuelta + α·e_rms/100 + β·n_±w · J_fallo = 60·(2 − f)» con «una vuelta buena ≈ 5–11 · una fallida 60–120»
  (α = 0,5, β = 0,1; en el último estudio: α = 2,0, β = 0,3).
- **Escena 2 (`data-step`, chips bajo la fórmula):** «miles de ensayos, no millones» · «J con saltos: 10 → 60–120» ·
  «ruidoso: 44–48 % de repetición en el borde» · «10–11 dimensiones» · «el espacio cambia durante el estudio».
- **Escena 3 (`data-step`, derecha, `<ol class="etapas v">`, una fase por paso):**
  1. «**Ventana móvil** · si los mejores rozan el borde, se desplaza un 25 % → v_máx de 16–40 a 93–102 m/s»
  2. «**Ensayos en caliente** · combinaciones a mano desde el panel»
  3. «**Clasificación por repeticiones** · el #595 se confirmó 24 veces y completó 2»
  4. «**Repetición inmediata** · hasta 5 veces; se abandona al primer fallo»
- **Escena 4 (`data-step`, `.note` bajo la lista):** «Por qué TPE: coste O(n log n), solo usa el orden de J (los
  saltos no deforman el modelo), admite cola, importación y persistencia. Descartados: GP (O(n³), supone suavidad),
  CMA-ES, genéticos, rejilla (≈ 10⁷ vueltas).»
- **Gráfico:** no.
- **Notas:** «Cada evaluación es una vuelta en tiempo real, así que el presupuesto son miles. TPE encaja, pero tiene
  defectos que aparecieron en la práctica: premiaba vueltas con suerte y se quedaba en los bordes. Las cuatro
  extensiones corrigen eso. Lo que no puede corregir es un límite de estructura: para eso está el macroanálisis.»

## 10 · Macroanálisis

- **Tipo:** `proceso` (horizontal, 5 fases con `pasos: true`) + fila de `.cifra` encima.
- **Kicker:** «macroanálisis · `tools/optimizador/macro_analisis.py`»
- **Escena 1 — cifras (fila de 4):** `5531` «ensayos (simple_v1–v7)» · `1346` «vueltas en 15 barridos» · `7872`
  «vueltas con telemetría por fotograma» · `4599` «combinaciones exactas».
- **Escenas 2–6 — `<ol class="etapas">`, una fase por paso:**
  1. «**Separar métricas** · completar, tiempo de las completas y oscilación (J mezcla escalas)»
  2. «**Bosque aleatorio** · importancia por permutación, suma 1, validación cruzada 5 particiones»
  3. «**Solo si predice** · AUC para completar, R² para continuas; si R² ≤ 0,10 no se interpreta»
  4. «**Tres regímenes** · w_máx = 6 (v1–v3), 12 (v4–v5), 14 (v6–v7)»
  5. «**Confirmar** · barridos de un parámetro barajados, 20–40 vueltas por valor; Kruskal–Wallis y Fisher; elección
     por cota de Wilson»
- **Gráfico:** no.
- **Notas:** «El optimizador explora, pero no explica. Junté todos los ensayos, separé las métricas porque J mezcla
  tiempos de 5 con fallos de 100, y medí la importancia solo donde el modelo predice fuera de muestra. Y lo hice por
  régimen de giro máximo, porque, como vamos a ver, quién manda cambia con él.»

## 11 · Cada salto, un cambio de estructura

- **Tipo:** `grafico` tipo «columnas», `data-unidad=" s"`, `data-dec="2"`, `data-cero`,
  `data-resalta="Final"`. Lateral `.cols` con 3 notas.
- **Kicker:** «evolución · tiempo por vuelta con 0,35 s de reinicio»
- **Escena 1 — gráfico de columnas (generado, Tabla IV):**

  ```json
  {"datos": [["P, 10 m/s", 43.4], ["PID manual", 20.2], ["+ horizonte", 15.1], ["ventana, w6", 8.95],
             ["w12", 6.4], ["barridos", 5.76], ["v5, 95 m/s", 5.25], ["w14, 99 m/s", 5.0], ["Final", 5.29]]}
  ```

- **Escenas 2–4 (lateral, un `.panel` por paso, cada uno apunta a su escalón):**
  1. «**Horizonte** (v2): 20,2 → 15,1 s y completas del 85 al **99 %**»
  2. «**Liberar el giro** (w_máx 6 → 12 → 14): 8,95 → 6,4 s · w14 a 99 m/s da ≈ 5,0 s con 60–76 % de completas»
  3. «**v_máx alto** con el PID reajustado: el final es 5,29 s al 97 % (w14_v93_v6)»
- **Gráfico:** **sí**, columnas generadas.
- **Notas:** «El tiempo no baja en rampa, baja en escalones, y cada escalón coincide con un cambio de estructura, no
  con un ajuste fino. Entre escalones la tasa de vueltas completas cae al 50–60 %: el optimizador vive en el borde de
  estabilidad.»

## 12 · El límite era el giro máximo

- **Tipo:** `libre`, `.cols` (cifras + tabla compacta).
- **Kicker:** «H4 · el optimizador se estanca; el macroanálisis encuentra por qué»
- **Escena 1 (izquierda) — `.cifra`s:** `91` sufijo « %» · etiqueta «de los fallos en las chicanes (simple_v3)» ·
  `41–60` sufijo « %» · etiqueta «giro saturado en la chicane norte (41 % pasadas, 60 % choques)».
- **Escena 2 (`data-step`, tabla compacta, columnas «régimen · completas · tiempo»):**

  | w_máx | Completas | Mediana |
  |---|---|---|
  | 6 (simple_v3) | 19/20 | 9,2 → 8,95 s (450 ensayos) |
  | ≥ 7 (barrido) | 140/140 | el tiempo no cambia (perfil igual) |
  | 12 (simple_v4) | 94 % | 8,95 → 6,4 s · k_vc 7,6 → 1,9 |
  | 14 (final, v6) | 63/65 (97 %) | 5,29 s · 93 m/s |

- **Escena 3 (`data-step`, `.note` final):** «Con w_máx = 6 el radio mínimo a 37 m/s es 6 m: el coche no podía trazar
  la chicane. 14 como compromiso: con ≥ 16 se pasa en la primera curva.»
- **Gráfico:** no.
- **Notas:** «Aquí está la lección metodológica. TPE ajustaba parámetros dentro de una estructura que tenía un techo:
  el giro máximo. Con 6 rad/s el coche físicamente no podía trazar la chicane a esa velocidad. Lo vio el macroanálisis,
  no el optimizador, y lo confirmó un barrido de un parámetro.»

## 13 · Qué decide cada métrica

- **Tipo:** `grafico` con `data-tipo="columnas"` agrupadas (3 series = 3 regímenes, orden cat-1…cat-3),
  `data-dec="2"`, `data-eje-y="importancia (suma 1)"`. Lateral con 3 conclusiones.
- **Kicker:** «importancia por permutación · fiabilidad por régimen de w_máx»
- **Escena 1 — gráfico (generado, Tabla VI):**

  ```json
  {"etiquetas": ["v_max", "k_v_curva", "k_hor", "td", "kp", "k_ff", "t_mirar"],
   "series": [
     {"nombre": "w_máx = 6 (AUC 0,96)",  "valores": [0.11, 0.69, 0.14, 0.00, 0.00, 0.01, 0.03]},
     {"nombre": "w_máx = 12 (AUC 0,71)", "valores": [0.45, 0.18, 0.05, 0.04, 0.04, 0.04, 0.04]},
     {"nombre": "w_máx = 14 (AUC 0,72)", "valores": [0.04, 0.06, 0.14, 0.31, 0.11, 0.06, 0.07]}
   ]}
  ```

- **Escenas 2–4 (lateral, un `.panel` por paso, cada uno apunta a su conclusión):**
  1. «**El tiempo es v_máx** en los tres regímenes: 88–98 % (R² 0,90–0,99).»
  2. «**La fiabilidad cambia de dueño:** w6 → cuánto frenar (k_v_curva 69 %) · w12 → la velocidad (v_máx 45 %) ·
     w14 → **cómo gira el PID**: T_d 31 %, k_hor 14 %, K_p 11 %.»
  3. «**La oscilación es k_hor** (92 % con w6). En los rápidos el modelo no predice (R² ≤ 0,10).»
- **Escena 5 (`data-step`, `.note` inferior):** «Interacción K_p × T_d (w14): con T_d ≥ 0,069 y K_p ≥ 0,011 se
  completa el ≈ 68 %; con ambos bajos, menos del 50 %.»
- **Gráfico:** **sí**, columnas agrupadas generadas.
- **Notas:** «Este es el corazón del macroanálisis. Con poco giro, la fiabilidad la decide cuánto frenas. Con giro de
  sobra, por primera vez pesan las ganancias clásicas del PID: la derivada, sobre todo. Y cuanto más rápido, más azar:
  por encima de 97 m/s ningún parámetro predice si la vuelta termina.»

## 14 · Horizonte: ni poco ni filtrado

- **Tipo:** `libre`, `.cols.even` (tabla khor a la izquierda, modelo discreto a la derecha).
- **Kicker:** «H1 · el horizonte es realimentación, no solo prealimentación»
- **Escena 1 (izquierda) — tabla del barrido de k_hor a 84 m/s (Tabla V, 20 vueltas por valor):**

  | k_hor | Completas | Mediana | J media | n_±w |
  |---|---|---|---|---|
  | 0,03 | 6/20 | 5,97 s | 54,6 | 1,92 |
  | **0,04** | **20/20** | **5,92 s** | **7,3** | **2,00** |
  | 0,05 | 19/20 | 5,87 s | 10,5 | 2,34 |
  | 0,064 | 15/20 | 5,90 s | 26,1 | 3,74 |

  Debajo: «poco horizonte no anticipa; mucho hace zigzag · óptimo que baja con v: 0,064 (75) → 0,036 (93 m/s)».
- **Escena 2 (`data-step`, izquierda):** `.panel.rayo` «Filtro paso bajo en e_hor (τ = 0,05–0,15 s): **0/20** frente
  a 15/20 sin filtro.»
- **Escena 3 (`data-step`, derecha) — modelo discreto linealizado (Tabla VII, reducida):**

  | Configuración | ρ | MG (dB) | Observado |
  |---|---|---|---|
  | P cercano, 20 m/s | 1,197 | 0 | oscila |
  | P + mirada, 93 m/s | 0,926 | 20,8 | — |
  | **Final, 93 m/s** | **0,681** | **5,2** | **63/65** |
  | k_hor = 0,064 | 0,489 | 2,3 | zigzag |
  | k_hor = 0,10 | 1,182 | 0 | más fallos |
  | Filtro 0,10 s, 88 m/s | 0,984 | 8,8 | 0/20 |

  Pie: «k_hor crítico ≈ 0,093 · filtrar sube el margen pero lleva ρ a ~1: apenas amortigua.»
- **Escena 4 (`data-step`, franja inferior):** `.cifra` `92` sufijo « %» con etiqueta «del giro lo ponen FF + HOR a
  más de 35 m/s (P + D: 8–27 %)».
- **Gráfico:** no.
- **Notas:** «La intuición era buena, pero con un matiz: el horizonte también realimenta rumbo y posición. Por eso
  filtrarlo, aunque sea un fotograma, destruye el lazo, y por eso su ganancia tiene que bajar con la velocidad. El
  modelo discreto reproduce las dos cosas. Y al final el controlador es de anticipación: el PID solo corrige el
  resto.»

## 15 · Elección por cota de Wilson

- **Tipo:** `libre`, `.cols` (tabla a la izquierda, lateral a la derecha).
- **Kicker:** «selección final · 56 combinaciones con ≥ 20 vueltas»
- **Escena 1 — tabla (Tabla VIII, fila 1 resaltada):**

  | Combinación | Vueltas | Completas | Cota 95 % | Mediana |
  |---|---|---|---|---|
  | **w14_v93_v6** | **65** | **63 (97 %)** | **0,89** | **5,29 s** |
  | misma a 92 m/s | 40 | 37 (92 %) | 0,80 | 5,34 s |
  | misma a 98 m/s | 20 | 19 (95 %) | 0,76 | 5,07 s |
  | w14_v95_kvc18 | 41 | 35 (85 %) | 0,72 | 5,19 s |
  | w12_v86_kh045 | 20 | 20 (100 %) | 0,84 | 5,76 s |
  | mejor de simple_v7 | 10 | 10 (100 %) | 0,72 | 5,30 s |

- **Escena 2 (`data-step`) — lateral:** `.panel` «10/10 da cota 0,72 y 20/20, 0,84: la cota castiga las rachas
  cortas.» y «A 97, 99 y 99,7 m/s la misma combinación dio 65–75 %: esa tanda fue suerte.»
- **Escena 3 (`data-step`, `.note` final):** «Elegida: la combinación con mayor cota inferior de Wilson al 95 % de
  la probabilidad de completa. No la vuelta más rápida, sino la más fiable demostrada.»
- **Gráfico:** no.
- **Notas:** «No elegí la vuelta más rápida, sino la combinación con mayor fiabilidad demostrada: 63 de 65, cota del
  89 %. A 98 m/s la misma combinación dio 19/20 a 5,07 s, pero a 97, 99 y 99,7 m/s el mismo tanda dio 65–75 %: la
  elección se apoya en la cota, no en una sola tanda.»

## 16 · Veredicto y conclusiones

- **Tipo:** `libre`, `.cols.even`; fondo liso. Cierra el deck.
- **Kicker:** «discusión · contraste de hipótesis»
- **Escena 1 (izquierda) — `<ul class="checklist">`, un `data-step` por ítem con `data-end`:**
  - `ok` «**H1** aceptada con matices · 16 % de completas con k_hor < 0,02 frente a 57–65 %; su óptimo baja con v y no
    admite filtro»
  - `err` «**H2** rechazada · el fotograma llega entero; percepción 1,2 ms frente a 50 ms»
  - `ok` «**H3** aceptada · k_v → 0,0005; invariancia con v en el modelo»
  - `warn` «**H4** aceptada con matices · TPE llegó a 8,95 s; el salto a 5,29 s necesitó el macroanálisis»
  - `ok` «**H5** aceptada (efecto moderado) · T_d 31 %, K_p 11 % con w14; AUC 0,72»
- **Escena 2 (`data-step`, derecha) — tres `.panel` de conclusión:**
  1. «**El optimizador explora, pero no explica.** Los barridos barajados y el macroanálisis encontraron el límite
     estructural.»
  2. «**La anticipación decide hasta dónde se llega; la calidad del PID, con qué fiabilidad.**»
  3. «**El límite ya es el sensor:** 20 Hz y 12,7 m → a 93 m/s la primera curva se ve solo 2,7 fotogramas antes.**»
- **Escena 3 (`data-step`, franja inferior, fila de `.chip`):** trabajo futuro: «separar curva y rumbo en e_hor» ·
  «programar k_hor con v» · «otros 5 circuitos» · «comparar con MPC / asignación de polos» · «optimizar la cota de
  Wilson directamente».
- **Gráfico:** no.
- **Notas:** «Cinco de cinco hipótesis evaluadas: cuatro con apoyo y una con matices. La lectura por filas no aporta
  nada en simulación porque la imagen llega entera. Me quedo con dos ideas: el optimizador explora pero no explica, y
  hoy el límite está en el sensor.»

---

## Reglas de contenido y verificación

- Los datos que no vengan del usuario o del proyecto llevan «Datos de ejemplo» en una nota **o** se calculan y se
  marcan como calculados. En este guion, solo el gráfico de la diapositiva 5 está calculado; todo lo demás es del paper.
- Un color de estado va siempre con una palabra («correcto», «vigilar», «fallo»).
- Cita la ruta del archivo que respalda lo que afirma en la `notas` de cada diapositiva: «Fuente: `main.pdf` (§…),
  Tabla I–IX».
- No toques `engine/`, `themes/` ni `fx/` del motor.
