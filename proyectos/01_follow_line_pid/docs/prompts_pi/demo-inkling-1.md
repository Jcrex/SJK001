Genera una presentación con el MCP `motor` siguiendo exactamente el guion docs/GUION_PRESENTACION.md (15 diapositivas). Léelo entero antes de empezar.

1. El deck se llama demo-inkling-1: créalo con `crear_deck` (estilo suizo; estilos suizo, nube y noche). Se crea en decks/demo-inkling-1/ de este proyecto. Donde el guion dice follow-line-pid o ~/Proyectos/Motopress/decks/…, usa decks/demo-inkling-1/ de esta carpeta.
2. Antes de las diapositivas, copia las imágenes: mkdir -p decks/demo-inkling-1/img && cp docs/img/lazo_control.svg docs/img/estudio/{01_evolucion,07_telemetria,09_barridos,10_decision,11_pesos,04_interacciones_w14,12_tandas}.png decks/demo-inkling-1/img/. El vídeo no lo copies: usa la alternativa sin vídeo de la diapositiva 2.
3. Para los campos de cada tipo, usa `catalogo` con parte="tipos". Una llamada por diapositiva: `diapositiva_desde_spec` cuando el tipo exista y `escribir_diapositiva` para lo demás. Usa solo las piezas y efectos que ya existen; no crees archivos en fx/. Si necesitas data-reveal="auto" en <html>, edita solo esa línea de decks/demo-inkling-1/index.html.
4. Verifica solo con las herramientas del MCP: `revisar` y `capturar` en cada diapositiva, y al final `verificar` en suizo y noche. Corrige desbordes y errores; las diapositivas 3, 7 y 13 son las más densas.
5. Empaqueta con `empaquetar`: queda en output/demo-inkling-1.html de este proyecto.
6. Escribe decks/demo-inkling-1/INFORME.md con las diapositivas hechas, las desviaciones del guion y por qué, el resultado final de revisar y verificar, el número de iteraciones de corrección y lo que no pudiste hacer.

No leas otros decks ni el código del motor. No hagas commits. Al terminar, resume en pocas líneas las rutas del deck y del HTML, el estado de revisar/verificar y las desviaciones.
