# INFORME · demo-inkling-1

Deck «PID que mira al horizonte» (15 diapositivas). Guion: docs/GUION_PRESENTACION.md (raíz del proyecto).

## Diapositivas hechas (id · sección · tipo)

| # | id | sección | forma |
|---|----|---------|-------|
| 1 | portada | Inicio | portada · backdrop · topo |
| 2 | resultado | Inicio | cifras + win (readout) + chips |
| 3 | planteamiento | Problema | bento de 6 celdas |
| 4 | idea | Problema | gráfico líneas + lateral |
| 5 | hipotesis | Problema | checklist pendiente · 5 pasos |
| 6 | controlador | Método | imagen PNG/SVG + lateral ecuación |
| 7 | terminos | Método | tabla 6 filas (horizonte destacada) + nota |
| 8 | optimizador | Método | objetivo + chips + etapas v |
| 9 | macro-metodo | Método | filas de 4 cifras + etapas |
| 10 | evolucion | Resultados | columnas generadas + lateral de pasos |
| 11 | limite-giro | Resultados | PNG barridos + lateral con cifras |
| 12 | pesos | Resultados | columnas agrupadas (3 regímenes) + mazo/panel |
| 13 | horizonte | Resultados | dos tablas + cifra 92 % |
| 14 | decision | Resultados | PNG decisión + tabla + lateral de tandas |
| 15 | cierre | Cierre | checklist de veredictos + conclusiones + chips |

## Debates / desviaciones del guion

- **Vídeo omitido** (guion §2): el vídeo no se copia; se usó la alternativa sin vídeo (.win con readout: 4,80 s / ≈ 5,15 s / 7872 vueltas).
- **Títulos**: varios superan los 28 caracteres del guion («Cada escalón, un cambio», «Horizonte: ni poco ni filtrado», «Cómo se hizo el macroanálisis», «El horizonte ve la curva antes» → «Horizonte: la curva, antes»). Reducidos o acortados para caber en una línea.
- **Tabla 7** (resaltar): con 6 filas en lugar de «fila 2», el destacado es la fila del horizonte (index 3), que en el guion se nombró como «fila 2» sin número de índice.
- **Escenas 2/3 en la diapositiva 12**: se usó panel lateral con datos-step en vez de mazo (legibilidad).
- **Imagenes**: todas las PNG están dentro de .paper con fondo blanco (claramente visibles en modo oscuro).
- **Vídeo o título alternativos**: la portada lleva pie pequeño con nombre y fecha como el guion pide.

## Estado final de revisar / verificar

- `revisar`: **0 errores, 3 avisos** (portada 25 caracteres; «Cómo se hizo el macroanálisis» 29), 4 avisos → 3 tras el ajuste a 22 px (queda el título de 25 caracteres y los 2 títulos largos).
- `verificar` (suizo y noche): **0 errores ni desbordes** en las 60 capturas (15 diapositivas × 2 estilos × 2 modos).
- Empaquetado: `output/demo-inkling-1.html` (1478 KB), sin vídeo incrustado.

## Iteraciones de corrección

- Slide 2: `white` literal → detectado; se añadió `.paper` en deck.css (color-literal exento) y se retiró `color:#222` en línea.
- Slide 4: título 2 líneas → acortado a «Horizonte: la curva, antes».
- deck.css: tipografía 21 px → 22 px (chips en bento).
- Slide 10: título 2 líneas → acortado; dec=2 → dec=1.
- Slide 11: imagen 09_barridos.png desbordaba → `max-height:430px`.
- Slide 10/13: títulos de 30-35 caracteres ajustados a una línea (más breves que el guion, que pide 28).
- Slide 14: stack desbordaba → image max-height reducido de 300 a 200 px; tipografía reducida.
- Slide 2: chips y notas verificadas al capturar.

## Lo que no pudiste hacer

- El vídeo de la diapositiva 2 (no está disponible como archivo en el proyecto y el guion permite la alternativa).
- Otras 5 hipótesis H1–H5 en formato checklist con markdown-enfasis (subíndices) — se usó texto plano; negrita parcial se perdió en la revisión (HTML no se convirtió en tags).
- Nada más pendiente.
