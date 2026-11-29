# Guion de diapositivas

**Control PID con anticipación por banda del horizonte para un monoplaza autónomo seguidor de línea: diseño, optimización bayesiana y macroanálisis**

Juan Carlos Rivas Pérez · Máster Universitario en Sistemas Inteligentes · Universitat Jaume I

Preparado para el motor de presentaciones (skill `crear-presentacion`, camino A con el MCP `motor`).

- **Deck:** `sjk001-pid-horizonte` · título del deck: «Control PID con anticipación por banda del horizonte».
- **Estilo propuesto:** `suizo` (por decidir).
- **Duración:** unos 20 minutos, 29 diapositivas (los separadores duran segundos).
- **Datos:** todos salen de `main.pdf`, así que no llevan la marca «Datos de ejemplo». La única cifra calculada aparte (diapositiva 5) indica cómo se obtiene.
- **Figuras:** las diapositivas de tipo `imagen` necesitan exportar la figura del artículo. La ruta `src` está por definir y se enlaza en relativo desde la carpeta del deck.
- Cada diapositiva trae su `spec` para `diapositiva_desde_spec`. El texto de **Decir** va en el campo `notas`.

---

## Sección 1 · Problema

### 1. Portada · 0:30

```json
{"tipo": "portada", "id": "portada", "seccion": "Inicio", "titulo": "Ver la curva antes de llegar",
 "kicker": "SJK001 · Máster en Sistemas Inteligentes · UJI",
 "lead": "Control PID con anticipación por banda del horizonte, optimización bayesiana y macroanálisis"}
```

**Decir:** Voy a contar cómo pasé de un coche que tardaba 43 segundos en dar la vuelta a uno que la da en algo más de 5, con un 97 % de vueltas completas. La idea cabe en una frase: las curvas se ven en el horizonte antes de llegar a ellas, y esa información sirve para girar antes.

### 2. Medir cerca llega tarde · 0:50

```json
{"tipo": "problema", "id": "problema", "seccion": "Problema", "titulo": "Medir cerca llega tarde",
 "problema": {"titulo": "Lo habitual", "texto": "PID sobre el centroide de la línea en la parte baja de la imagen. Cuando aparece el error, el coche ya está dentro de la curva."},
 "solucion": {"titulo": "La propuesta", "texto": "Usar las filas junto al horizonte, que muestran la curva varios fotogramas antes."},
 "claves": ["Follow Line · JdeRobot", "ROS 2 + Gazebo", "Una sola cámara", "Contrarreloj y fiable"]}
```

**Decir:** Es el ejercicio *Follow Line* de JdeRobot: un monoplaza en Gazebo con ROS 2 debe seguir una línea roja con una sola cámara, en el menor tiempo posible y de forma fiable. El PID sobre el centroide cercano funciona despacio, pero al acelerar el error llega tarde.

### 3. La plataforma · 0:40

```json
{"tipo": "cifras", "id": "plataforma", "seccion": "Problema", "titulo": "La plataforma",
 "items": [
  {"valor": 20, "sufijo": " Hz", "etiqueta": "cámara 640×480 (T = 50 ms)"},
  {"valor": 12.7, "sufijo": " m", "decimales": 1, "etiqueta": "alcance de la línea (fila 240)"},
  {"valor": 1.2, "sufijo": " ms", "decimales": 1, "etiqueta": "coste de la percepción"},
  {"valor": 426, "sufijo": " m", "etiqueta": "longitud de la vuelta"}],
 "nota": "Medido en la fase 0 (Tabla I). Sin límites de v ni w y sin penalización por salirse."}
```

**Decir:** Antes de diseñar medí la plataforma. El coche es cinemático: obedece casi al instante y no derrapa. Como no hay límite de velocidad, ganar tiempo equivale a subir la velocidad sin perder la línea.

### 4. Por qué falla el P · 0:50

```json
{"tipo": "tarjetas", "id": "por-que-falla", "seccion": "Problema", "titulo": "Por qué falla el P",
 "items": [
  {"titulo": "Doble integrador", "texto": "Y(s)/W(s) = v/s²: −180° de fase a cualquier frecuencia.", "etiqueta": "modelo"},
  {"titulo": "Un fotograma tarde", "texto": "Se mide cerca del morro y con 50 ms de retraso.", "etiqueta": "medida"},
  {"titulo": "Ganancia ∝ v", "texto": "La ganancia del lazo crece con la velocidad y el margen de fase es negativo.", "etiqueta": "consecuencia"}]}
```

**Decir:** Para ángulos pequeños, el giro cambia la orientación y la orientación la desviación, con ganancia v. Con medida cercana y un fotograma de retraso, un proporcional no puede estabilizarlo al acelerar. Ese es el problema de fondo.

### 5. El horizonte se adelanta · 1:00

```json
{"tipo": "cifras", "id": "anticipacion", "seccion": "Problema", "titulo": "El horizonte se adelanta",
 "items": [
  {"valor": 2.7, "sufijo": " fotogramas", "decimales": 1, "etiqueta": "anticipación de la fila 240 a 93 m/s"},
  {"valor": 0.05, "prefijo": "< ", "sufijo": " fotogramas", "decimales": 2, "etiqueta": "anticipación de las filas cercanas"}],
 "nota": "Anticipación = Z/(vT), con T = 50 ms. Las filas 240–249 cubren de 2,8 a 12,7 m; las 240 inferiores, menos de 1 m."}
```

**Decir:** La mitad inferior de la imagen cubre menos de un metro, y diez filas junto al horizonte cubren casi diez. A 93 m/s, la fila 240 ve la curva 2,7 fotogramas antes de llegar. Si la información está en la imagen antes que el error, debe poder usarse para girar antes. Es control con previsión.

*Alternativa:* `imagen` con la figura 2 del artículo (`src` por definir).

### 6. Cinco hipótesis · 1:00

```json
{"tipo": "tabla", "id": "hipotesis", "seccion": "Problema", "titulo": "Cinco hipótesis",
 "columnas": ["", "Predicción", "Se rechaza si…"],
 "filas": [
  ["H1 · horizonte", "Un término sobre las filas del horizonte permite ir más rápido", "a igual v no mejora la tasa de vueltas completas"],
  ["H2 · por filas", "Leer de arriba abajo reduce la latencia", "el fotograma llega entero o el coste es despreciable"],
  ["H3 · mirada", "Medir a L = v·t_m hace el lazo independiente de v", "el optimizador necesita ganancia programada (k_v > 0)"],
  ["H4 · optimizador", "TPE supera el ajuste manual y revela el límite estructural", "el tiempo se estanca en el del ajuste manual"],
  ["H5 · calidad", "Sin saturación, la fiabilidad depende de K_p y T_d", "su importancia sigue siendo nula con w_máx alto"]]}
```

**Decir:** Antes de diseñar planteé cinco hipótesis falsables, cada una con la observación que la rechazaría. Al final volveremos a esta tabla con el veredicto.

---

## Sección 2 · Diseño

### 7. Separador · 0:05

```json
{"tipo": "separador", "id": "sep-diseno", "seccion": "Diseño", "titulo": "Diseño del controlador",
 "lead": "Un PID del temario y cuatro términos de anticipación"}
```

### 8. El lazo de control · 1:00

```json
{"tipo": "imagen", "id": "lazo", "seccion": "Diseño", "titulo": "El lazo de control",
 "src": "POR DEFINIR (figura 1 del artículo)",
 "alt": "Diagrama del lazo: cámara, percepción, perfil de velocidad, mirada adelantada, banda del horizonte, prealimentación, PID, suma, saturación y coche",
 "pie": "Un paso por fotograma (T = 50 ms). Un vigilante devuelve el coche a la salida si pierde la línea."}
```

**Decir:** La percepción no procesa toda la imagen: analiza 17 filas fijas, proyecta cada píxel al suelo y ajusta una parábola y un círculo, que dan posición, rumbo y curvatura. De ahí salen el perfil de velocidad y los cuatro términos de giro, que se suman y se saturan a ±w_máx.

### 9. Cuatro términos de giro · 1:15

```json
{"tipo": "tarjetas", "id": "terminos", "seccion": "Diseño", "titulo": "Cuatro términos de giro", "pasos": true,
 "items": [
  {"titulo": "PID del temario", "texto": "Dos grados de libertad, D filtrada y anti-windup. Sin integral: la planta ya es de tipo 2.", "etiqueta": "corrige"},
  {"titulo": "Mirada adelantada", "texto": "Error a L = v·t_m: añade un cero y la v desaparece del lazo.", "etiqueta": "fase"},
  {"titulo": "Prealimentación", "texto": "k_ff·v·κ: el giro que pide la curva. Anula el error permanente.", "etiqueta": "curva"},
  {"titulo": "Banda del horizonte", "texto": "−k_hor·e_hor: columna media de la línea en las filas 240–249.", "etiqueta": "anticipa"}]}
```

**Decir:** Cada término resuelve un problema observado. La mirada adelantada da adelanto de fase sin derivar ruido y hace innecesaria la ganancia programada: el optimizador llevó k_v solo a casi cero. La prealimentación anula el error en curva. Y el horizonte es la idea central.

### 10. El horizonte tiene dos caras · 1:00

```json
{"tipo": "comparacion", "id": "dos-caras", "seccion": "Diseño", "titulo": "El horizonte tiene dos caras", "destacar": 1,
 "columnas": [
  {"titulo": "Prealimentación", "etiqueta": "curva por venir", "puntos": ["Ve la curva 2,7 fotogramas antes", "Término κ·Z̄/2 de (11)", "Junto con FF cubre el 99 % de v·κ"]},
  {"titulo": "Realimentación", "etiqueta": "posición y rumbo", "puntos": ["Términos y⟨1/Z⟩ y ψ de (11)", "Está dentro del lazo", "Tiene un valor crítico de k_hor", "Filtrarlo lo desestabiliza", "Su óptimo baja con v"]}]}
```

**Decir:** Para un punto a distancia Z, la columna de la línea mezcla posición, rumbo y curvatura. Por eso el horizonte es a la vez prealimentación de la curva que viene y realimentación del rumbo y la posición. Esa doble naturaleza explica dos resultados que veremos: tiene un valor crítico y no se puede filtrar.

---

## Sección 3 · Optimización

### 11. Separador · 0:05

```json
{"tipo": "separador", "id": "sep-optimizacion", "seccion": "Optimización", "titulo": "Ajuste de 13 parámetros",
 "lead": "Optimización bayesiana sobre vueltas reales"}
```

### 12. Una vuelta por ensayo · 0:50

```json
{"tipo": "problema", "id": "objetivo", "seccion": "Optimización", "titulo": "Una vuelta por ensayo",
 "problema": {"titulo": "Un objetivo difícil", "texto": "Cada evaluación es una vuelta de 5 a 45 s. J salta de 10 a 60–120 en la frontera y es ruidoso: a 45–56 m/s solo se completa el 44–48 % de las veces."},
 "solucion": {"titulo": "TPE en Optuna", "texto": "Escala a miles de ensayos y, al usar solo el orden de J, los saltos no deforman su modelo."},
 "claves": ["13 parámetros", "5531 ensayos", "J = t + α·e_rms/100 + β·n±w"]}
```

**Decir:** Se minimiza el tiempo de vuelta con pequeñas penalizaciones por error y oscilación; una vuelta fallida cuesta entre 60 y 120. Con este presupuesto y estos saltos, el método tiene que ser robusto al ruido.

### 13. Por qué TPE · 0:50

```json
{"tipo": "tabla", "id": "por-que-tpe", "seccion": "Optimización", "titulo": "Por qué TPE",
 "columnas": ["Método", "En contra en este problema"],
 "filas": [
  ["Ajuste manual / Z–N", "Llevar el lazo a oscilación es un choque; se estancó en 20,2 s"],
  ["Rejilla", "Con 10 parámetros y 5 niveles, unos 10⁷ vueltas"],
  ["Búsqueda aleatoria", "Ineficiente con zona buena estrecha"],
  ["BO con proceso gaussiano", "Coste O(n³) y supone una función suave"],
  ["CMA-ES", "Se degrada con fallos binarios y mesetas"],
  ["Genético / PSO", "Muchas evaluaciones por generación, sin modelo del ruido"],
  ["TPE (Optuna)", "Supone independencia y no modela el ruido: se corrige con extensiones"]],
 "resaltar": [6]}
```

**Decir:** Resumen de la Tabla III. TPE no es perfecto, pero sus defectos se pueden corregir desde fuera.

### 14. Cuatro extensiones a TPE · 1:00

```json
{"tipo": "tarjetas", "id": "extensiones", "seccion": "Optimización", "titulo": "Cuatro extensiones a TPE", "pasos": true,
 "items": [
  {"titulo": "Ventana móvil", "texto": "Si los mejores rozan un borde, el rango se desplaza. v_máx pasó de 16–40 a 93–102 m/s."},
  {"titulo": "Ensayos en caliente", "texto": "Combinaciones propuestas a mano desde el panel; el modelo aprende de ellas."},
  {"titulo": "Clasificar por repeticiones", "texto": "Un candidato confirmado 24 veces solo completó 2. Ahora manda la J media."},
  {"titulo": "Repetición inmediata", "texto": "Si completa, se repite hasta 5 veces; se abandona al primer fallo."}]}
```

**Decir:** Cada extensión responde a un problema observado. La tercera es la más importante: al principio ganaba la vuelta con suerte, no los buenos parámetros.

### 15. Miles de vueltas sin manos · 0:45

```json
{"tipo": "proceso", "id": "banco", "seccion": "Optimización", "titulo": "Miles de vueltas sin manos",
 "pasos_proceso": [
  {"titulo": "Vuelta", "detalle": "telemetría de cada fotograma en CSV"},
  {"titulo": "Vigilante", "detalle": "sin línea 0,8 s o atasco → salida"},
  {"titulo": "Optimizador", "detalle": "TPE con extensiones"},
  {"titulo": "Macroanálisis", "detalle": "bosque aleatorio e importancia por permutación"},
  {"titulo": "Selección", "detalle": "cota inferior de Wilson al 95 %"}]}
```

**Decir:** Para el análisis se separan tres regímenes de giro máximo: 6, 12 y 14 rad/s. La cota de Wilson penaliza las rachas cortas: 10 de 10 da 0,72 y 20 de 20, 0,84.

---

## Sección 4 · Resultados

### 16. Separador · 0:05

```json
{"tipo": "separador", "id": "sep-resultados", "seccion": "Resultados", "titulo": "Resultados",
 "lead": "5531 ensayos y 7872 vueltas de telemetría"}
```

### 17. De 43,4 s a 5,29 s · 1:00

```json
{"tipo": "grafico", "id": "evolucion", "seccion": "Resultados", "titulo": "De 43,4 s a 5,29 s",
 "grafico": {"tipo": "columnas", "unidad": "s", "dec": 2, "valores": true, "resalta": ["Final"],
  "datos": [["Control P", 43.4], ["PID a mano", 20.2], ["+ horizonte", 15.1], ["Ventana móvil", 8.95], ["w_máx = 12", 6.4], ["Barridos", 5.76], ["Final", 5.29]]},
 "texto": "Cada escalón coincide con un cambio de estructura.",
 "nota": "Tabla IV. Circuito simple, tiempos con 0,35 s de reinicio."}
```

**Decir:** El tiempo baja en escalones: la banda del horizonte, liberar el giro máximo y subir la velocidad. Entre escalones, la tasa de vueltas completas cae al 50–60 %, lo esperable en un optimizador que empuja hacia el borde de estabilidad.

### 18. H1: el horizonte acelera · 0:50

```json
{"tipo": "cifras", "id": "h1", "seccion": "Resultados", "titulo": "H1: el horizonte acelera",
 "items": [
  {"valor": 15.1, "sufijo": " s", "decimales": 1, "etiqueta": "vuelta con horizonte (antes 20,2 s)"},
  {"valor": 99, "sufijo": " %", "etiqueta": "vueltas completas (antes 85 %)"},
  {"valor": 65, "prefijo": "57–", "sufijo": " %", "etiqueta": "completas en régimen rápido (16 % sin él)"}],
 "nota": "Estudio simple_v2 y simple_v3 (v_máx ≥ 54)."}
```

**Decir:** Introducir el horizonte fue el primer gran salto. En el régimen rápido, sin horizonte se completaba el 16 % de las vueltas; con él, el 57–65 %.

### 19. Barrido de k_hor a 84 m/s · 0:50

```json
{"tipo": "tabla", "id": "barrido-khor", "seccion": "Resultados", "titulo": "Barrido de k_hor a 84 m/s",
 "columnas": ["k_hor", "Completas", "Mediana", "J media", "n±w (1/s)"],
 "filas": [["0,03", "6/20", "5,97 s", 54.6, 1.92], ["0,04", "20/20", "5,92 s", 7.3, 2.00], ["0,05", "19/20", "5,87 s", 10.5, 2.34], ["0,064", "15/20", "5,90 s", 26.1, 3.74]],
 "resaltar": [1],
 "nota": "Tabla V (w_máx = 12). Con cualquier filtro sobre e_hor: 0 de 20."}
```

**Decir:** Poco horizonte no anticipa; mucho hace zigzag. Su óptimo baja con la velocidad, porque la línea salta más en el horizonte entre fotogramas. Y filtrarlo es desastroso: 0 de 20 con cualquier filtro, frente a 15 de 20 sin él. El horizonte está dentro del lazo y retrasarlo lo desestabiliza.

### 20. Un control de anticipación · 0:40

```json
{"tipo": "cifra", "id": "anticipacion-giro", "seccion": "Resultados", "titulo": "Un control de anticipación",
 "valor": 92, "prefijo": "hasta ", "sufijo": " %",
 "etiqueta": "del giro lo ponen la prealimentación y el horizonte",
 "texto": "De 35 a 90 m/s, P y D aportan solo el 8–20 % del giro.",
 "nota": "Figura 4: telemetría de 7872 vueltas."}
```

**Decir:** El controlador acabó siendo de anticipación, con un PID de corrección fina.

### 21. H4: el límite era el giro · 1:00

```json
{"tipo": "problema", "id": "h4", "seccion": "Resultados", "titulo": "H4: el límite era el giro",
 "problema": {"titulo": "Estancado en 8,95 s", "texto": "Con w_máx = 6, 450 ensayos sin mejorar. El 91 % de los fallos, en las dos chicanes con el giro saturado: a 37 m/s el radio mínimo es de 6 m."},
 "solucion": {"titulo": "Subir el giro máximo", "texto": "Con w_máx ≥ 7, 140 de 140 vueltas. Con 12 rad/s, de 8,95 a 6,4 s; con 14, la final."},
 "claves": ["El optimizador explora", "pero no explica"]}
```

**Decir:** El límite no estaba en ningún parámetro del rango, sino en la estructura. Lo encontró el macroanálisis, no el optimizador. De paso, H2 se rechaza: el fotograma llega entero por un único mensaje de ROS 2, y la percepción tarda 1,2 ms frente a 50.

### 22. Quién decide la fiabilidad · 1:00

```json
{"tipo": "grafico", "id": "importancia", "seccion": "Resultados", "titulo": "Quién decide la fiabilidad",
 "grafico": {"tipo": "columnas", "dec": 2, "ejeY": "importancia por permutación",
  "etiquetas": ["v_máx", "k_vc", "k_hor", "T_d", "K_p", "k_ff", "t_m"],
  "series": [
   {"nombre": "w_máx = 6", "valores": [0.11, 0.69, 0.14, 0.00, 0.00, 0.01, 0.03]},
   {"nombre": "w_máx = 12", "valores": [0.45, 0.18, 0.05, 0.04, 0.04, 0.05, 0.04]},
   {"nombre": "w_máx = 14", "valores": [0.04, 0.06, 0.14, 0.31, 0.11, 0.06, 0.07]}]},
 "texto": "La fiabilidad cambia de dueño con el giro máximo.",
 "nota": "Tabla VI. AUC fuera de muestra: 0,96 / 0,71 / 0,72. El tiempo es v_máx en los tres regímenes (88–98 %)."}
```

**Decir:** Con 6 rad/s la fiabilidad la decide cuánto frenar en curva; con 12, la velocidad; con 14, cómo gira el PID: T_d 31 %, horizonte 14 % y K_p 11 %. Es la primera vez que pesan las ganancias clásicas: H5 se acepta.

### 23. El modelo lo reproduce · 0:50

```json
{"tipo": "checklist", "id": "modelo", "seccion": "Resultados", "titulo": "El modelo lo reproduce",
 "items": [
  {"texto": "El P cercano se vuelve inestable al acelerar (ρ = 1,197 a 20 m/s)", "estado": "hecho"},
  {"texto": "Con mirada adelantada, ρ casi constante de 15 a 100 m/s", "estado": "hecho"},
  {"texto": "La D mejora el amortiguamiento (ρ de 0,758 a 0,681)", "estado": "hecho"},
  {"texto": "k_hor tiene un valor crítico (≈ 0,093)", "estado": "hecho"},
  {"texto": "Filtrar e_hor lleva ρ a 0,90–0,98", "estado": "hecho"},
  {"texto": "No captura que el óptimo de k_hor baje con v", "estado": "revisar"}],
 "texto": "Modelo discreto linealizado, T = 50 ms (Tabla VII)."}
```

**Decir:** El modelo solo sirve para comparar tendencias, pero reproduce cinco hechos observados. No explica que el óptimo de k_hor baje con la velocidad, porque es un efecto de señal grande.

### 24. La combinación elegida · 0:50

```json
{"tipo": "tabla", "id": "seleccion", "seccion": "Resultados", "titulo": "La combinación elegida",
 "columnas": ["Combinación", "Vueltas", "Completas", "p₋ (Wilson)", "Mediana"],
 "filas": [
  ["w14_v93_v6", 65, "63 (97 %)", 0.89, "5,29 s"],
  ["la misma a 92 m/s", 40, "37 (92 %)", 0.80, "5,34 s"],
  ["la misma a 98 m/s", 20, "19 (95 %)", 0.76, "5,07 s"],
  ["w14_v95_kvc18", 41, "35 (85 %)", 0.72, "5,19 s"],
  ["w12_v86_kh045", 20, "20 (100 %)", 0.84, "5,76 s"],
  ["mejor de simple_v7", 10, "10 (100 %)", 0.72, "5,30 s"]],
 "resaltar": [0],
 "nota": "Tabla VIII. 56 combinaciones con 20 vueltas o más."}
```

**Decir:** La elegida tiene la mayor cota de Wilson y está en la frontera: ninguna es a la vez más rápida y más fiable. A 98 m/s dio 5,07 s, pero a 97, 99 y 99,7 m/s solo completó el 65–75 %: aquella tanda fue suerte.

---

## Sección 5 · Discusión y cierre

### 25. Veredicto de las hipótesis · 0:50

```json
{"tipo": "checklist", "id": "veredicto", "seccion": "Discusión", "titulo": "Veredicto de las hipótesis",
 "items": [
  {"texto": "H1 horizonte: aceptada, con matices (no admite filtro)", "estado": "hecho"},
  {"texto": "H2 lectura por filas: rechazada (el fotograma llega entero)", "estado": "fallo"},
  {"texto": "H3 mirada adelantada: aceptada (k_v → 0,0005)", "estado": "hecho"},
  {"texto": "H4 optimizador: aceptada, con matices (hizo falta el macroanálisis)", "estado": "hecho"},
  {"texto": "H5 calidad del lazo: aceptada, efecto moderado (T_d 31 %)", "estado": "hecho"}]}
```

**Decir:** Tabla IX. Las matizadas lo son por la misma razón: el horizonte es también realimentación, y el optimizador no ve los límites de su propia estructura.

### 26. Amenazas a la validez · 0:45

```json
{"tipo": "tarjetas", "id": "amenazas", "seccion": "Discusión", "titulo": "Amenazas a la validez",
 "items": [
  {"titulo": "Un solo circuito", "texto": "k_vc y k_hor dependen de la geometría de sus chicanes.", "etiqueta": "externa"},
  {"titulo": "Simulación", "texto": "Coche cinemático sin derrape ni retardo de dirección.", "etiqueta": "modelo"},
  {"titulo": "Sesgo de muestreo", "texto": "TPE concentra los ensayos; las importancias valen dentro de su ventana.", "etiqueta": "análisis"},
  {"titulo": "Ruido", "texto": "A 93–100 m/s, con 20 vueltas, ±10–15 puntos no son significativos.", "etiqueta": "medida"}]}
```

**Decir:** Por el ruido, la decisión final se tomó con la cota de Wilson y 65 vueltas, no con la media de una tanda corta.

### 27. Resultado final · 0:50

```json
{"tipo": "cifras", "id": "conclusiones", "seccion": "Cierre", "titulo": "Resultado final",
 "items": [
  {"valor": 5.29, "sufijo": " s", "decimales": 2, "etiqueta": "por vuelta (antes 43,4 s)"},
  {"valor": 97, "sufijo": " %", "etiqueta": "vueltas completas (63 de 65)"},
  {"valor": 2.7, "sufijo": " fotogramas", "decimales": 1, "etiqueta": "límite actual: el sensor a 93 m/s"}],
 "nota": "El límite ya no está en el controlador sino en el sensor: 20 Hz y 12,7 m de alcance."}
```

**Decir:** El horizonte fue el primer gran salto, el controlador acabó siendo de anticipación y el análisis matemático explica cada término. TPE funcionó, pero solo con repeticiones, ventana móvil y macroanálisis.

### 28. Trabajo futuro · 0:40

```json
{"tipo": "checklist", "id": "futuro", "seccion": "Cierre", "titulo": "Trabajo futuro",
 "items": [
  {"texto": "Separar en e_hor la curva de la realimentación de rumbo", "estado": "pendiente"},
  {"texto": "Programar k_hor con la velocidad", "estado": "pendiente"},
  {"texto": "Validar en los otros cinco circuitos", "estado": "pendiente"},
  {"texto": "Comparar con asignación de polos y control predictivo", "estado": "pendiente"},
  {"texto": "Optimizar directamente la cota de Wilson", "estado": "pendiente"}]}
```

### 29. Cierre · 0:15

```json
{"tipo": "cierre", "id": "cierre", "seccion": "Cierre", "titulo": "Gracias",
 "lead": "Código, panel, optimizador y macroanálisis: github.com/Jcrex/SJK001"}
```

**Decir:** Gracias. Quedo a su disposición para preguntas.

---

## Preguntas previsibles (no van en diapositivas)

- **¿Por qué no MPC desde el principio?** Es trabajo futuro: el objetivo era ver hasta dónde llega un PID del temario con anticipación, y el límite actual está en el sensor.
- **¿Por qué no hay integral?** La planta ya es de tipo 2 y no hay perturbaciones constantes; la I solo restaría 90° de fase. Sigue en el código, con anti-windup.
- **¿Por qué TPE y no un proceso gaussiano?** Coste O(n³) con miles de ensayos, supone una función suave y no modela el ruido heterocedástico.
- **¿Generaliza a un coche real?** No directamente: la dinámica lateral, el retardo de la dirección y el coste de un choque exigirían un optimizador con restricciones de seguridad.
- **¿Por qué la cota de Wilson y no la media?** Con 20 vueltas, ±10–15 puntos no son significativos; la cota penaliza las rachas cortas.
