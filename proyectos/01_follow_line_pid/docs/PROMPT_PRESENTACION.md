# Prompt común para generar la presentación desde el guion

Mismo prompt para todos los modelos que se comparan. Solo cambia `<NOMBRE>` (p. ej. `demo-opus55-1`, `demo-otro-1`).

---

Genera una presentación con el motor de diapositivas de `~/Proyectos/Motopress/` siguiendo **exactamente** el guion
`/home/jcrex/uji/SJK001/proyectos/01_follow_line_pid/docs/GUION_PRESENTACION.md` (15 diapositivas).

Reglas:

1. Lee primero `~/Proyectos/Motopress/CLAUDE.md` y `AGENTS.md`, y la skill `.claude/skills/crear-presentacion/` (o usa el
   servidor MCP `motor` si lo tienes). Lee el guion entero antes de escribir.
2. El deck se llama **`<NOMBRE>`**: créalo en `~/Proyectos/Motopress/decks/<NOMBRE>/index.html` (donde el guion dice
   `follow-line-pid`, usa `<NOMBRE>`). Copia las imágenes a `decks/<NOMBRE>/img/` y el vídeo a `decks/<NOMBRE>/video/`
   como indica el guion.
3. Trabaja **solo** dentro de `decks/<NOMBRE>/` (y, si de verdad hace falta un efecto nuevo, `fx/<NOMBRE>-*.js`).
   No modifiques `engine/`, `themes/` ni otros decks. **No leas ni copies otros decks `demo-*`**: el resultado debe ser
   independiente.
4. Verifica: `node tools/revisar.mjs <NOMBRE>` y `node tools/verificar.mjs <NOMBRE> suizo,noche --paso=ultimo`; abre
   las capturas, corrige desbordes y errores de consola y repite hasta que estén limpias.
5. Empaqueta: `node tools/bundle.mjs decks/<NOMBRE>/index.html` (queda en `output/<NOMBRE>.html`).
6. Escribe `decks/<NOMBRE>/INFORME.md` con: diapositivas hechas y desviaciones del guion (y por qué), resultado final
   de `revisar` y `verificar` (errores, desbordes), número de iteraciones de corrección, problemas encontrados y
   cualquier parte que no pudiste hacer.

No hagas commits.
