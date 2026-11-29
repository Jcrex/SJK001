"""Resumen por configuración de las tandas de misiones (Fase 5), a partir de la tabla de analizar_mision.py.

    uv run --with pandas --with numpy python tools/analizar_mision.py <prefijos…> --csv logs/tandas_resumen.csv
    uv run --with pandas python tools/resumen_tandas.py logs/tandas_resumen.csv
"""
import sys

import pandas as pd

d = pd.read_csv(sys.argv[1] if len(sys.argv) > 1 else "logs/tandas_resumen.csv")
d["config"] = d.mision.str.replace(r"^\d+-\d+_t_", "", regex=True).str.replace(r"_\d+$", "", regex=True)
g = d.groupby("config")
r = pd.DataFrame({
    "n": g.size(),
    "6/6": g.apply(lambda x: int((x.distintos == 6).sum())),
    "civiles_medios": g.distintos.mean(),
    "duracion_media_s": g.duracion_s.mean(),
    "dur_min": g.duracion_s.min(),
    "dur_max": g.duracion_s.max(),
    "busqueda_s": g.busqueda_s.mean(),
    "aprox_s": g.aproximacion_s.mean(),
    "ultimo_conf_s": g.ultimo_confirmado_s.mean(),
    "err_medio_m": g.err_medio_m.mean(),
    "err_max_m": g.err_max_m.max(),
    "aterrizaje_max_m": g.aterrizaje_err_m.max(),
    "cobertura": g.cobertura.mean() if "cobertura" in d else float("nan"),
}).round(2).sort_values("duracion_media_s")
pd.set_option("display.width", 250)
print(r.to_string())
