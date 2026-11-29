# Guion de presentación · PID con anticipación por banda del horizonte

Guion de **15 diapositivas** para generar el deck con el MCP `motor` de Motopress, desde la raíz de este proyecto.
No hace falta leer el código ni la documentación del motor: las herramientas del MCP bastan. Fuente del contenido: el paper `main.pdf` y el
macroanálisis `docs/ESTUDIO_PID.md` (§18 y §19). **Todos los datos son reales** (no marcar como «sintéticos»), salvo
el gráfico de la diapositiva 4, que está **calculado** con la fórmula del paper (indicarlo en su nota).

## Instrucciones para el agente que genere el deck

- **Deck:** créalo con `crear_deck`. Se crea en `decks/<nombre>/` de **este proyecto**. El nombre es el que indique
  la petición; si no indica ninguno, `follow-line-pid`. En el resto del guion, `<nombre>` es ese nombre. Título del
  documento: «PID con anticipación por horizonte».
- **Estilo:** en `crear_deck`, `estilo: suizo` y `estilos: [suizo, nube, noche]` (suizo = editorial de datos; las
  figuras matplotlib tienen fondo blanco y se leen mejor en modo claro).
- **Revelados:** `data-reveal="auto"` en `<html>`: edita solo esa línea de `decks/<nombre>/index.html`. Cada
  «Escena» de este guion es un paso (`data-step`); la escena 1 es lo que se ve al entrar (sin `data-step`).
- **Diapositivas:** una llamada por diapositiva, `diapositiva_desde_spec` cuando el tipo exista (campos con
  `catalogo` y `parte="tipos"`) y `escribir_diapositiva` para lo demás. Usa solo piezas y efectos que ya existen:
  no crees archivos en `fx/` ni toques el motor.
- **Títulos:** una línea, ≤ 28 caracteres (ya vienen ajustados abajo). Texto mínimo 22 px.
- **Notas del orador:** cada diapositiva lleva su `<aside class="notes">` con el texto de «Notas» (~1 min por
  diapositiva, unos 15 min en total).
- **Imágenes:** después de `crear_deck`, cópialas a `decks/<nombre>/img/` desde la raíz de este proyecto:

  ```bash
  D=decks/<nombre>/img; mkdir -p "$D"
  S=docs/img
  cp $S/lazo_control.svg $S/estudio/{01_evolucion,07_telemetria,09_barridos,10_decision,11_pesos,04_interacciones_w14,12_tandas}.png "$D"/
  ```

  En el HTML se enlazan como `img/<archivo>`.

  Las PNG tienen fondo blanco: ponerlas dentro de un `.panel` con fondo claro (o `background: white; border-radius`)
  para que no queden como un parche en modo oscuro. `lazo_control.svg` usa colores fijos: mismo tratamiento.
- **Vídeo (opcional, diapositiva 2):** `2026-11-09 18-30-39.mp4`, en la raíz de este proyecto (96 MB). Para usarlo,
  cópialo como `decks/<nombre>/video/vuelta.mp4`. `empaquetar` no lo mete en línea: si se entrega un único HTML, el
  vídeo debe ir al lado o quitarse (la diapositiva tiene alternativa sin vídeo).
- **Fórmulas:** texto con `<i>`, `<sub>` y `<sup>` en fuente mono (`.readout` o `<code>`); no hace falta MathJax.
- **Verificar** con las herramientas del MCP: `revisar`, `capturar` en cada diapositiva y, al final, `verificar` en
  `suizo` y `noche` con el último paso revelado. Revisa las capturas: las diapositivas 3, 7 y 13 son las más densas
  y las que más se desbordan. Empaqueta con `empaquetar`: queda en `output/<nombre>.html` de este proyecto.

## Mapa del deck

| # | `id` | Sección (`data-section`) | Título | Tipo Motopress | ¿Gráfico? |
|---|---|---|---|---|---|
| 1 | `portada` | Inicio | PID que mira al horizonte | portada | No (fondo animado) |
| 2 | `resultado` | Inicio | De 43,4 s a 5,29 s | libre (cifras + vídeo) | No (cifras; vídeo opcional) |
| 3 | `planteamiento` | Problema | Por qué falla el PID clásico | libre (bento) | No |
| 4 | `idea` | Problema | El horizonte ve la curva antes | gráfico de líneas | **Sí** (líneas, generado) |
| 5 | `hipotesis` | Problema | Cinco hipótesis falsables | checklist | No |
| 6 | `controlador` | Método | Cuatro términos sobre un PID | imagen + lateral | **Sí** (diagrama SVG) |
| 7 | `terminos` | Método | Origen de cada término | tabla | No |
| 8 | `optimizador` | Método | TPE con cuatro extensiones | comparación + fórmula | No |
| 9 | `macro-metodo` | Método | Cómo se hizo el macroanálisis | proceso + cifras | No |
| 10 | `evolucion` | Resultados | Cada salto, un cambio de estructura | gráfico de columnas | **Sí** (columnas, generado) |
| 11 | `limite-giro` | Resultados | El límite era el giro máximo | imagen + lateral | **Sí** (PNG barridos) |
| 12 | `pesos` | Resultados | Qué decide cada métrica | gráfico de columnas | **Sí** (columnas agrupadas, generado) |
| 13 | `horizonte` | Resultados | Horizonte: ni poco ni filtrado | tabla + cifras | No (tablas) |
| 14 | `decision` | Resultados | Elección por cota de Wilson | imagen + tabla | **Sí** (PNG decisión) |
| 15 | `cierre` | Cierre | Veredicto y conclusiones | libre (checklist + conclusiones) | No |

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
- **Notas:** «Voy a presentar cómo pasé un seguidor de línea de 43 segundos por vuelta a 5,3, y sobre todo qué
  aprendí al analizar todos los ensayos del optimizador: qué parámetro decide qué y por qué.»

## 2 · De 43,4 s a 5,29 s

- **Tipo:** `libre`, composición `.cols` (cuerpo + lateral de 500 px).
- **Kicker:** «resultado · circuito simple · Gazebo + ROS 2»
- **Escena 1 (izquierda, rejilla 2×2 de `.cifra`):**
  - `43.4` → `5.29` con sufijo « s» (dos cifras: «control P a 10 m/s» y «final, mediana») y
    `<span class="cifra-delta baja"><b>▼ baja</b> −88 %</span>`.
  - `97` sufijo « %» · etiqueta «vueltas completas (63/65) · cota Wilson 89 %».
  - `93` sufijo « m/s» · etiqueta «velocidad máxima elegida».
- **Escena 2 (`data-step`, fila de `.chip` bajo las cifras):** «5531 ensayos» · «15 barridos (1346 vueltas)» ·
  «7872 vueltas con telemetría» · «13 parámetros».
- **Lateral derecho:** `.win` con barra «Gazebo · vuelta a 93 m/s» y dentro
  `<video src="video/vuelta.mp4" muted loop autoplay playsinline>`. **Si no se copia el vídeo**, en su lugar un
  `.panel` con `.readout`: «vuelta lanzada más rápida: 4,80 s (≈ 5,15 s con reinicio)».
- **Gráfico:** no (cifras animadas; vídeo opcional).
- **Notas:** «Este es el resultado: casi ocho veces más rápido y fiable, 63 de 65 vueltas. Detrás hay más de cinco
  mil ensayos y la telemetría de casi ocho mil vueltas, que es lo que permite explicar el resultado y no solo
  enseñarlo.»

## 3 · Por qué falla el PID clásico

- **Tipo:** `libre` con `<div class="bento">` (6 celdas `.panel`).
- **Kicker:** «planteamiento · plataforma medida en la fase 0»
- **Escena 1 — celdas de datos (sin paso):**
  - `w2`: «Cámara 640×480 BGR a **20 Hz** → T = 50 ms · campo de visión 90° (F = 320 px)».
  - «Alcance de la línea **Z<sub>máx</sub> ≈ 12,7 m** (fila 240, horizonte en 237,5)».
  - «Coche **cinemático**: el giro real sigue al mandado al 98,6 % con 1 fotograma de retraso; no derrapa».
  - «Vuelta ≈ **426 m** · sin límites de v y w · sin penalización por salirse».
- **Escena 2 (`data-step`, celda `w2` con `class="chispa"`):** la planta, en mono grande:
  «ψ̇ = w, ẏ ≈ v·ψ ⇒ Y(s)/W(s) = v/s²» y debajo: «Doble integrador: −180° de fase. Medido cerca del morro y con un
  fotograma de retraso, la ganancia crece con v y el margen de fase es negativo.»
- **Escena 3 (`data-step`, celda final `w3`):** «Objetivo: minimizar el tiempo t(θ) con una probabilidad de
  completar P<sub>c</sub>(θ) alta → se decide por la **cota inferior de Wilson al 95 %** de P<sub>c</sub>.» Con un
  `.chip`: «línea base: P limpio hasta 10 m/s (43,5 s); oscila desde 14; pierde la línea desde 20».
- **Gráfico:** no.
- **Notas:** «El coche es un doble integrador y el error se mide justo delante del morro, con un fotograma de retraso.
  Al acelerar, el P se queda sin margen. Como ir más rápido sin derrapar equivale a subir la velocidad media, el
  problema es subir v sin perder la línea, y la fiabilidad se mide con una cota estadística, no con la mejor vuelta.»

## 4 · El horizonte ve la curva antes

- **Tipo:** `grafico` (o `libre` con `<figure class="grafico" data-tipo="lineas">`), con lateral `.cols`.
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

  Nota bajo el gráfico: «Calculado con Z/(vT) a partir de la geometría calibrada (Fig. 2b del paper).»
- **Lateral (escena 1):** `.panel` con «Z = F·H / (y − c<sub>y</sub>)» y la frase «Las 10 filas 240–249 cubren de
  2,8 a 12,7 m; las 240 filas inferiores, menos de 1 m.»
- **Escena 2 (`data-step`, lateral):** `.panel.chispa` con el dato de pista: «Entrada de curva: error cercano
  **+8 px**, horizonte **−174 px**: la banda ya ve la curva.» y la ecuación
  «e<sub>hor</sub> ≈ −F (y·⟨1/Z⟩ + ψ + κ·Z̄/2)» con tres etiquetas bajo los sumandos: posición · rumbo · curva por venir.
- **Gráfico:** **sí**, líneas generadas con `fx/grafico.js`.
- **Notas:** «Con cabeceo nulo, la parte alta de la imagen ve 13 metros por delante. A 93 m/s eso son 2,7 fotogramas
  de aviso; las filas de abajo dan una vigésima. Ojo a la ecuación: el horizonte no solo ve la curva, también contiene
  rumbo y posición. Eso lo convierte en realimentación, y lo veremos en los resultados.»

## 5 · Cinco hipótesis falsables

- **Tipo:** `checklist` con `pasos: true` (los cinco ítems en estado «pendiente»; el veredicto llega en la 15).
- **Kicker:** «método científico · cada hipótesis con su criterio de rechazo»
- **Escenas 1–5 (un `data-step` por ítem):**
  1. «**H1 Horizonte** · un término sobre la banda permite ir más rápido. *Se rechaza si k<sub>hor</sub> > 0 no
     mejora la tasa de vueltas completas.*»
  2. «**H2 Lectura por filas** · leer de arriba abajo reduce la latencia. *Se rechaza si el fotograma llega entero o
     el cálculo es despreciable.*»
  3. «**H3 Mirada adelantada** · L = v·t<sub>m</sub> hace el lazo invariante con v. *Se rechaza si el optimizador
     necesita ganancia programada k<sub>v</sub> > 0.*»
  4. «**H4 Optimizador** · el bayesiano mejora el ajuste manual y el macroanálisis revela el límite. *Se rechaza si se
     estanca en 20,2 s.*»
  5. «**H5 Calidad del lazo** · con giro de sobra, la fiabilidad pasa a depender de K<sub>p</sub> y T<sub>d</sub>.
     *Se rechaza si su importancia sigue siendo nula con w<sub>máx</sub> alto.*»
- **Gráfico:** no.
- **Notas:** «Antes de tocar nada planteé cinco hipótesis con su forma de rechazarlas. Al final volveré a ellas con
  el veredicto.»

## 6 · Cuatro términos sobre un PID

- **Tipo:** `imagen` en `.cols` (imagen grande + lateral de 500 px).
- **Kicker:** «ley de control · un paso por fotograma»
- **Escena 1 — imagen:** `img/lazo_control.svg` (1080×610, cabe a ~1100 px de ancho) dentro de `.panel` claro.
  Pie: «Fig. 1 · percepción → perfil de velocidad, mirada adelantada + PID, banda del horizonte y prealimentación;
  suma y saturación a ±w<sub>máx</sub>.»
- **Lateral, escena 1:** la ecuación (6) en mono, partida en tres líneas con su etiqueta:
  - «w = sat<sub>±wmáx</sub>[ −K′<sub>p</sub>·e − K′<sub>p</sub>T<sub>d</sub>·Δē/T » → `.chip` «PID (I = 0)»
  - « + k<sub>ff</sub>·v·κ » → `.chip` «prealimentación»
  - « − k<sub>hor</sub>·e<sub>hor</sub> ]» → `.chip` «horizonte»
- **Escena 2 (`data-step`, lateral):** «e medido en L = v·t<sub>m</sub> (mirada) · K′<sub>p</sub> = K<sub>p</sub>/(1 +
  k<sub>v</sub>v) · v = v<sub>máx</sub>/(1 + k<sub>vc</sub>|κ<sub>lejos</sub>|) con rampa» y el `.chip`
  «13 parámetros · percepción 1,2 ms por fotograma».
- **Gráfico:** **sí**, diagrama de bloques (SVG existente).
- **Notas:** «Parto del PID de dos grados de libertad del tema 3, con derivada filtrada y anti-windup, y le añado
  cuatro cosas: mirar más lejos cuanto más rápido voy, girar lo que pide la curva, el término del horizonte y un
  perfil de velocidad que frena según la curva lejana.»

## 7 · Origen de cada término

- **Tipo:** `tabla` (6 filas, columnas «Término · Por qué apareció · Qué hace (matemática) · Valor final»),
  con `resaltar: [2]` (la fila del horizonte).
- **Kicker:** «cada parámetro resuelve un problema observado»
- **Filas:**

  | Término | Por qué apareció | Qué hace | Valor final |
  |---|---|---|---|
  | Mirada t<sub>m</sub> | zigzag a 22 m/s: la D aportaba más que la P | cero en −1/t<sub>m</sub>; **v desaparece del lazo** | 0,116 s (techo: Z<sub>máx</sub>/v = 0,137) |
  | Ganancia programada k<sub>v</sub> | ganancia creciente con v | redundante con la mirada | 0,016 → **0,0005** s/m |
  | Prealimentación k<sub>ff</sub> | error permanente en curva (1 − k<sub>ff</sub>)vκ/K′<sub>p</sub> | da el giro vκ que pide el arco | 0,643 |
  | Horizonte k<sub>hor</sub> | la observación de partida | prealimentación **y** realimentación | 0,0357 |
  | Derivada T<sub>d</sub>, N | amortiguar el zigzag | τ<sub>d</sub> = 8,5 ms: casi no filtra | 0,0632 s · 7,42 |
  | Integral T<sub>i</sub> | — | planta ya de tipo 2; restaría 90° | 0 (desactivada) |

- **Escena 2 (`data-step`, `.note` bajo la tabla):** «Reparto de la anticipación: r<sub>a</sub> = k<sub>ff</sub> +
  k<sub>hor</sub>F·Z̄/(2v) = 0,643 + 0,351 = **0,99** ≈ 1 → la anticipación cubre el giro teórico de la curva
  (antes: 1,57 → 1,38 → 1,08).»
- **Gráfico:** no.
- **Notas:** «Ningún término está por estética. Lo más bonito: con la mirada adelantada la velocidad se cancela de la
  función de transferencia, y el optimizador lo confirmó por su cuenta llevando la ganancia programada a casi cero. Y
  la suma de prealimentación y horizonte acabó dando prácticamente el giro exacto que pide cada curva.»

## 8 · TPE con cuatro extensiones

- **Tipo:** `libre`, `.cols.even`.
- **Kicker:** «optimización bayesiana · Optuna, TPE multivariante»
- **Escena 1 (izquierda):** `.panel` con la función objetivo en mono:
  «J = t<sub>vuelta</sub> + α·e<sub>rms</sub>/100 + β·n<sub>±w</sub> · J<sub>fallo</sub> = 60·(2 − f)» y debajo «una
  vuelta buena ≈ 5–11 · una fallida 60–120». Debajo, cinco `.chip` con los rasgos del problema: «miles de ensayos,
  no millones» · «J con saltos» · «ruidoso: 44–48 % de repetición en el borde» · «10–11 dimensiones» · «el espacio
  cambia durante el estudio».
- **Escena 2 (`data-step`, izquierda):** una línea «Por qué TPE: coste O(n log n), solo usa el orden de J (los saltos
  no lo deforman), admite cola, importación y persistencia. Descartados: GP (O(n³), supone suavidad), CMA-ES, genéticos,
  rejilla (≈ 10⁷ vueltas).»
- **Escena 3 (derecha, `<ol class="etapas v">` con un `data-step` por fase):**
  1. «**Ventana móvil** · si los mejores rozan el borde, se desplaza un 25 % → v<sub>máx</sub> de 16–40 a 93–102 m/s»
  2. «**Ensayos en caliente** · combinaciones a mano desde el panel»
  3. «**Clasificación por repeticiones** · el #595 se confirmó 24 veces y completó 2»
  4. «**Repetición inmediata** · hasta 5 veces; se abandona al primer fallo»
- **Gráfico:** no.
- **Notas:** «Cada evaluación es una vuelta en tiempo real, así que el presupuesto son miles. TPE encaja, pero tiene
  defectos que aparecieron en la práctica: premiaba vueltas con suerte y se quedaba en los bordes. Las cuatro
  extensiones corrigen eso. Lo que no puede corregir es un límite de estructura: para eso está el macroanálisis.»

## 9 · Cómo se hizo el macroanálisis

- **Tipo:** `proceso` (horizontal, 5 fases con `pasos: true`) + fila de `.cifra` encima.
- **Kicker:** «macroanálisis · `tools/optimizador/macro_analisis.py`»
- **Escena 1 — cifras (fila de 4):** `5531` «ensayos (simple_v1–v7)» · `1346` «vueltas en 15 barridos» · `7872`
  «vueltas con telemetría por fotograma» · `4599` «combinaciones exactas».
- **Escenas 2–6 — `<ol class="etapas">`, una fase por paso:**
  1. «**Separar métricas** · completar, tiempo de las completas y oscilación (J mezcla escalas)»
  2. «**Bosque aleatorio** · importancia por permutación, suma 1, validación cruzada 5 particiones»
  3. «**Solo si predice** · AUC para completar, R² para continuas; si R² ≤ 0,10 no se interpreta»
  4. «**Tres regímenes** · w<sub>máx</sub> = 6 (v1–v3), 12 (v4–v5), 14 (v6–v7)»
  5. «**Confirmar** · barridos de un parámetro barajados, 20–40 vueltas por valor; Kruskal–Wallis y Fisher; elección
     por cota de Wilson»
- **Gráfico:** no.
- **Notas:** «El optimizador explora, pero no explica. Junté todos los ensayos, separé las métricas porque J mezcla
  tiempos de 5 con fallos de 100, y medí la importancia solo donde el modelo predice fuera de muestra. Y lo hice por
  régimen de giro máximo, porque, como vamos a ver, quién manda cambia con él.»

## 10 · Cada salto, un cambio de estructura

- **Tipo:** `grafico` con `data-tipo="columnas"`, `data-unidad=" s"`, `data-dec="2"`, `data-cero`,
  `data-resalta="Final"`. Lateral `.cols` con 3 notas.
- **Kicker:** «evolución · tiempo por vuelta con 0,35 s de reinicio»
- **Escena 1 — gráfico de columnas (generado, datos de la Tabla IV):**

  ```json
  {"datos": [["P, 10 m/s", 43.4], ["PID manual", 20.2], ["+ horizonte", 15.1], ["ventana, w6", 8.95],
             ["w12", 6.4], ["barridos", 5.76], ["v5, 95 m/s", 5.25], ["w14, 99 m/s", 5.0], ["Final", 5.29]]}
  ```

- **Escenas 2–4 (lateral, un `.panel` por paso, cada uno apunta a su escalón):**
  1. «**Horizonte** (v2): 20,2 → 15,1 s y completas del 85 al **99 %**»
  2. «**Liberar el giro** (w<sub>máx</sub> 6 → 12 → 14): 8,95 → 6,4 s»
  3. «**Subir v<sub>máx</sub>** con el PID reajustado; «w14, 99 m/s» es rápido pero solo 60–76 % fiable → el final
     es 5,29 s al 97 %»
- **Imagen de apoyo (opcional, en lugar del lateral si cabe peor):** `img/01_evolucion.png` (1210×1210, cuadrada)
  como miniatura de 420 px con pie «5531 ensayos en orden cronológico».
- **Gráfico:** **sí**, columnas generadas.
- **Notas:** «El tiempo no baja en rampa, baja en escalones, y cada escalón coincide con un cambio de estructura, no
  con un ajuste fino. Entre escalones la tasa cae al 50–60 %: el optimizador vive en el borde de estabilidad.»

## 11 · El límite era el giro máximo

- **Tipo:** `imagen` en `.cols` (imagen a la izquierda, lateral a la derecha).
- **Kicker:** «H4 · el optimizador se estanca; el macroanálisis encuentra por qué»
- **Escena 1 — imagen:** `img/09_barridos.png` (2860×1980, proporción 1,44; a ~900×625 px) en `.panel` claro. Pie:
  «Fig. 5 · 15 barridos de un parámetro: barras = % de completas; líneas = tiempo mediano y mínimo.»
- **Lateral, escena 1:** `.cifra` `0.25` sufijo « s» etiqueta «de mejora en 450 ensayos (9,2 → 8,95 s)» y `.note`
  «simple_v3 estancado con w<sub>máx</sub> = 6».
- **Escena 2 (`data-step`):** `.panel.rayo` «**91 %** de los fallos en las dos chicanes · en la norte, giro saturado
  el **41 %** del tiempo en las que pasan y el **60 %** en las que chocan · R<sub>mín</sub> = v/w<sub>máx</sub> = 6 m
  a 37 m/s».
- **Escena 3 (`data-step`):** «Barrido de w<sub>máx</sub>: **140/140** con ≥ 7 frente a 19/20 con 6 · luego
  k<sub>vc</sub> 7,6 → 1,9 (deja de frenar en curva) · 14 como compromiso: con ≥ 16 se pasa en la primera curva.»
- **Gráfico:** **sí**, PNG de barridos.
- **Notas:** «Aquí está la lección metodológica. TPE ajustaba parámetros dentro de una estructura que tenía un techo:
  el giro máximo. Con 6 rad/s el coche físicamente no podía trazar la chicane a esa velocidad. Lo vio el macroanálisis,
  no el optimizador, y lo confirmó un barrido.»

## 12 · Qué decide cada métrica

- **Tipo:** `grafico` con `data-tipo="columnas"` agrupadas (3 series = 3 regímenes, en orden cat-1…cat-3),
  `data-dec="2"`, `data-eje-y="importancia (suma 1)"`. Lateral con 3 conclusiones. **Es la diapositiva central del
  macroanálisis.**
- **Kicker:** «importancia por permutación · fiabilidad por régimen de w<sub>máx</sub>»
- **Escena 1 — gráfico (generado, Tabla VI, fiabilidad):**

  ```json
  {"etiquetas": ["v_max", "k_v_curva", "k_hor", "td", "kp", "k_ff", "t_mirar"],
   "series": [
     {"nombre": "w_max = 6 (AUC 0,96)",  "valores": [0.11, 0.69, 0.14, 0.00, 0.00, 0.01, 0.03]},
     {"nombre": "w_max = 12 (AUC 0,71)", "valores": [0.45, 0.18, 0.05, 0.04, 0.04, 0.04, 0.04]},
     {"nombre": "w_max = 14 (AUC 0,72)", "valores": [0.04, 0.06, 0.14, 0.31, 0.11, 0.06, 0.07]}
   ]}
  ```

- **Escenas 2–4 (lateral, `.mazo` o tres `.panel` con `data-step`):**
  1. «**El tiempo es v<sub>máx</sub>** en los tres regímenes: 88–98 % (R² 0,90–0,99).»
  2. «**La fiabilidad cambia de dueño:** w6 → cuánto frenar (k<sub>vc</sub> 69 %) · w12 → la velocidad
     (v<sub>máx</sub> 45 %) · w14 → **cómo gira el PID**: T<sub>d</sub> 31 %, k<sub>hor</sub> 14 %, K<sub>p</sub>
     11 %.»
  3. «**La oscilación es k<sub>hor</sub>** (92 % con w6). En los rápidos el modelo no predice (R² ≤ 0,10) · a
     v<sub>máx</sub> ≥ 97: AUC 0,46, puro azar.»
- **Escena 5 (`data-step`, `.note` inferior):** «Interacción K<sub>p</sub> × T<sub>d</sub> (w14): con T<sub>d</sub>
  ≥ 0,069 y K<sub>p</sub> ≥ 0,011 se completa el ~68 %; con ambos bajos, < 50 %.»
- **Alternativa si el gráfico agrupado no se lee bien:** `img/11_pesos.png` (1760×715) a todo el ancho.
- **Gráfico:** **sí**, columnas agrupadas generadas.
- **Notas:** «Este es el corazón del macroanálisis. Con poco giro, la fiabilidad la decide cuánto frenas. Con giro de
  sobra, por primera vez pesan las ganancias clásicas del PID: la derivada, sobre todo. Y cuanto más rápido, más azar:
  por encima de 97 m/s ningún parámetro predice si la vuelta termina.»

## 13 · Horizonte: ni poco ni filtrado

- **Tipo:** `libre`, `.cols.even` (tabla a la izquierda, modelo a la derecha).
- **Kicker:** «H1 · el horizonte es realimentación, no solo prealimentación»
- **Escena 1 (izquierda) — tabla del barrido de k<sub>hor</sub> a 84 m/s (Tabla V, 20 vueltas por valor), fila 0,04
  resaltada:**

  | k<sub>hor</sub> | Completas | Mediana | J media | n<sub>±w</sub> |
  |---|---|---|---|---|
  | 0,03 | 6/20 | 5,97 s | 54,6 | 1,92 |
  | **0,04** | **20/20** | **5,92 s** | **7,3** | **2,00** |
  | 0,05 | 19/20 | 5,87 s | 10,5 | 2,34 |
  | 0,064 | 15/20 | 5,90 s | 26,1 | 3,74 |

  Debajo: «poco horizonte no anticipa; mucho hace zigzag · óptimo que baja con v: 0,064 (75) → 0,036 (93 m/s)».
- **Escena 2 (`data-step`, izquierda):** `.panel.rayo` «Filtro paso bajo en e<sub>hor</sub> (τ = 0,05–0,15 s):
  **0/20** frente a 15/20 sin filtro.»
- **Escena 3 (`data-step`, derecha) — modelo discreto linealizado (Tabla VII reducida):**

  | Configuración | ρ | MG | Observado |
  |---|---|---|---|
  | P cercano, 20 m/s | 1,197 | 0 dB | oscila |
  | P + mirada, 93 m/s | 0,926 | 20,8 dB | — |
  | **Final, 93 m/s** | **0,681** | **5,2 dB** | **63/65** |
  | k<sub>hor</sub> = 0,064 | 0,489 | 2,3 dB | zigzag |
  | k<sub>hor</sub> = 0,10 | 1,182 | 0 dB | más fallos |
  | Filtro 0,10 s, 88 m/s | 0,984 | 8,8 dB | 0/20 |

  Pie: «k<sub>hor</sub> crítico ≈ 0,093 · filtrar sube el margen pero lleva ρ a ~1: apenas amortigua.»
- **Escena 4 (`data-step`, franja inferior):** `.cifra` `92` sufijo « %» con etiqueta «del giro lo ponen FF + HOR a
  más de 35 m/s (P + D: 8–27 %)». Imagen opcional pequeña: `img/07_telemetria.png` (1870×605) si cabe.
- **Gráfico:** no (dos tablas y una cifra).
- **Notas:** «La intuición era buena, pero con un matiz que no había previsto: el horizonte también realimenta
  rumbo y posición. Por eso filtrarlo, aunque sea un fotograma, destruye el lazo, y por eso su ganancia tiene que bajar
  con la velocidad. El modelo discreto reproduce las dos cosas. Y al final el controlador es de anticipación: el PID
  solo corrige el resto.»

## 14 · Elección por cota de Wilson

- **Tipo:** `libre`, `.cols` (imagen + tabla a la izquierda, lateral de tandas a la derecha).
- **Kicker:** «selección final · 56 combinaciones con ≥ 20 vueltas»
- **Escena 1 — imagen:** `img/10_decision.png` (1100×660) en `.panel` claro, ~760 px de ancho. Pie: «Fig. 10 ·
  fiabilidad frente a tiempo; barras hasta la cota de Wilson al 95 %; círculo rojo = elegida, en la frontera.»
- **Escena 2 (`data-step`) — tabla compacta (Tabla VIII), fila 1 resaltada:**

  | Combinación | Vueltas | Completas | Cota 95 % | Mediana |
  |---|---|---|---|---|
  | **w14_v93_v6** | **65** | **63 (97 %)** | **0,89** | **5,29 s** |
  | misma a 98 m/s | 20 | 19 (95 %) | 0,76 | 5,07 s |
  | w14_v95_kvc18 | 41 | 35 (85 %) | 0,72 | 5,19 s |
  | w12_v86_kh045 | 20 | 20 (100 %) | 0,84 | 5,76 s |

  `.note`: «10/10 da cota 0,72 y 20/20, 0,84: la cota castiga las rachas cortas. A 97–99,7 m/s la misma combinación
  dio 65–75 %: los 19/20 a 98 fueron suerte.»
- **Escena 3 (`data-step`, lateral):** `.panel` «Tandas de 5 vueltas seguidas (simple_v9, 576 tandas)» con:
  `.cifra` `4.97` sufijo « s» «por vuelta lanzada» · «92 % por vuelta y 68 % de tandas 5/5 en la mejor zona (#271,
  `w14_v92_v9`)» · «fallos lanzados en la chicane sur, 70–80 m (47 %)». Miniatura opcional `img/12_tandas.png`.
- **Gráfico:** **sí**, PNG de decisión (y miniatura opcional de tandas).
- **Notas:** «No elegí la vuelta más rápida, sino la combinación con mayor fiabilidad demostrada: 63 de 65, cota del
  89 %. Encadenando vueltas sin reiniciar se baja a 4,97 s, pero la fiabilidad por vuelta cae al 92 %: es otro
  problema, con el coche llegando a la chicane con el estado de la vuelta anterior.»

## 15 · Veredicto y conclusiones

- **Tipo:** `libre`, `.cols.even`; fondo liso. Cierra el deck (no hay diapositiva de «gracias» aparte; si se quiere,
  añadir un pie «Código: github.com/Jcrex/SJK001 · ¿Preguntas?»).
- **Kicker:** «discusión · contraste de hipótesis»
- **Escena 1 (izquierda) — `<ul class="checklist">`, un `data-step` por ítem con `data-end`:**
  - `ok` «**H1** aceptada con matices · 16 % de completas con k<sub>hor</sub> < 0,02 frente a 57–65 %; su óptimo baja
    con v y no admite filtro»
  - `err` «**H2** rechazada · el fotograma llega entero; 1,2 ms frente a 50 ms»
  - `ok` «**H3** aceptada · k<sub>v</sub> → 0,0005; invariancia con v en el modelo»
  - `warn` «**H4** aceptada con matices · TPE llegó a 8,95 s; el salto a 5,29 s necesitó el macroanálisis»
  - `ok` «**H5** aceptada (efecto moderado) · T<sub>d</sub> 31 %, K<sub>p</sub> 11 % con w14; AUC 0,72»
- **Escena 2 (`data-step`, derecha) — tres `.panel` de conclusión:**
  1. «**El optimizador explora, pero no explica.** Los barridos barajados y el macroanálisis encontraron el límite
     estructural.»
  2. «**La anticipación decide hasta dónde se llega; la calidad del PID, con qué fiabilidad.**»
  3. «**El límite ya es el sensor:** 20 Hz y 12,7 m → a 93 m/s la curva se ve solo 2,7 fotogramas antes.»
- **Escena 3 (`data-step`, franja inferior, fila de `.chip`):** trabajo futuro: «separar curva y rumbo en
  e<sub>hor</sub>» · «programar k<sub>hor</sub> con v» · «otros 5 circuitos» · «comparar con MPC / asignación de
  polos» · «optimizar la cota de Wilson directamente».
- **Gráfico:** no.
- **Notas:** «Cuatro de cinco hipótesis se sostienen, una con matices. La lectura por filas no aporta nada en
  simulación porque la imagen llega entera. Me quedo con dos ideas: el optimizador explora pero no explica, y hoy el
  límite no está en el controlador sino en lo que la cámara puede ver.»
