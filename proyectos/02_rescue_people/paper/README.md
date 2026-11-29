# Artículo · Rescue People

Artículo en formato IEEEtran (conferencia, A4, español), con el mismo estilo que el del proyecto 1 (`../../01_follow_line_pid/main.pdf`). Las cifras salen de [`../docs/ESTUDIO_RESCATE.md`](../docs/ESTUDIO_RESCATE.md), y las figuras de `tools/macro_analisis.py` y de la Fase 0.

## Compilar

- **Overleaf:** subir `rescue_people_latex.zip` (Nuevo proyecto → Subir proyecto). El compilador es pdfLaTeX y el documento principal, `main.tex`.
- **En local**, con TeX Live (hacen falta `IEEEtran`, `babel-spanish` y `pgf/tikz`):

  ```bash
  pdflatex main.tex && pdflatex main.tex    # dos pasadas para las referencias cruzadas
  ```

La bibliografía va dentro de `main.tex` (`thebibliography`), así que no hace falta BibTeX.

## Contenido

| Fichero | Qué es |
|---|---|
| `main.tex` | Artículo: introducción, trabajos relacionados, planteamiento, 5 hipótesis falsables, métodos (segmentación HSV, enderezado afín, detectores, proyección con actitud, registro, control con perfil de frenado, 5 estrategias de búsqueda), resultados, discusión y conclusiones. |
| `figs/` | 10 figuras: 9 del macroanálisis y la vista de la cámara ventral de la Fase 0. El diagrama de arquitectura está dibujado en TikZ dentro de `main.tex`. |
