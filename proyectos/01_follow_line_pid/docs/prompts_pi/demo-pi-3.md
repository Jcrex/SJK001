Genera una presentación con el motor de diapositivas de `~/Proyectos/Motopress/` siguiendo **exactamente** el guion
`/home/jcrex/uji/SJK001/proyectos/01_follow_line_pid/docs/GUION_PRESENTACION.md` (15 diapositivas).

Reglas:

1. Lee primero `~/Proyectos/Motopress/CLAUDE.md` y `AGENTS.md`, y la skill `.claude/skills/crear-presentacion/` (o usa el
   servidor MCP `motor` si lo tienes). Lee el guion entero antes de escribir.
2. El deck se llama **`demo-pi-3`**: créalo en `~/Proyectos/Motopress/decks/demo-pi-3/index.html` (donde el guion
   dice `follow-line-pid`, usa `demo-pi-3`). Copia las imágenes a `decks/demo-pi-3/img/` y el vídeo a
   `decks/demo-pi-3/video/` como indica el guion.
3. Trabaja **solo** dentro de `decks/demo-pi-3/` (y, si de verdad hace falta un efecto nuevo, `fx/demo-pi-3-*.js`).
   No modifiques `engine/`, `themes/` ni otros decks. **No leas ni copies otros decks `demo-*`**: el resultado debe
   ser independiente. Puede haber otros agentes trabajando en paralelo en decks `demo-*` distintos: no los toques.
4. Verifica: `node tools/revisar.mjs demo-pi-3` y `node tools/verificar.mjs demo-pi-3 suizo,noche --paso=ultimo`;
   abre las capturas, corrige desbordes y errores de consola y repite hasta que estén limpias.
5. Empaqueta: `node tools/bundle.mjs decks/demo-pi-3/index.html` (queda en `output/demo-pi-3.html`).
6. Escribe `decks/demo-pi-3/INFORME.md` con: diapositivas hechas y desviaciones del guion (y por qué), resultado
   final de `revisar` y `verificar` (errores, desbordes), número de iteraciones de corrección, problemas encontrados
   y cualquier parte que no pudiste hacer.

No hagas commits. Al terminar, resume en pocas líneas: ruta del deck, ruta del HTML empaquetado, estado de
revisar/verificar y desviaciones del guion.
