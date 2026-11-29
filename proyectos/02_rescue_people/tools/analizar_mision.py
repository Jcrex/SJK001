"""Análisis de una o varias misiones completas (Fase 4): tiempos, velocidad, inclinación, civiles y aterrizaje.

Usa logs/<prefijo>_mision.csv y _civiles.csv (mision_node) y la verdad del .world (datos/verdad/mundo.json,
solo para evaluar). Con varios prefijos imprime una tabla comparativa.

    uv run --with pandas --with numpy python tools/analizar_mision.py [prefijo ...]

Sin prefijos, analiza todas las misiones de logs/.
"""
import argparse
import json
import math
from pathlib import Path

import numpy as np
import pandas as pd

RAIZ = Path(__file__).resolve().parents[1]


def analizar(pref, logs, cab, verde):
    m = pd.read_csv(logs / f"{pref}_mision.csv")
    civ_f = logs / f"{pref}_civiles.csv"
    civ = pd.read_csv(civ_f) if civ_f.exists() else pd.DataFrame()
    params = {}
    pf = logs / f"{pref}_parametros.txt"
    if pf.exists():
        params = dict(l.split(" ", 1) for l in pf.read_text().splitlines() if " " in l)
    m = m.drop_duplicates("t")  # el ciclo de 20 Hz va por reloj de pared: puede repetir el tiempo simulado
    m["dt"] = m.t.diff().fillna(0)
    m["vh"] = np.hypot(np.gradient(m.e, m.t), np.gradient(m.n, m.t))
    m["tilt"] = np.degrees(np.hypot(m.roll, m.pitch))
    t0 = m[m.estado == "DESPEGUE"].t.min()
    tf = m[m.estado == "FIN"].t.min() if (m.estado == "FIN").any() else m.t.max()
    bus = m[m.estado == "BUSQUEDA"]
    # Desvío de la calle: en búsqueda, distancia transversal a la recta entre el punto de paso anterior y el actual.
    bp = bus[bus.ref_tipo == 1]
    tramo_e = np.abs(bp.ref_e - bp.e) > np.abs(bp.ref_n - bp.n)   # yendo por una calle Este-Oeste
    desvio = np.abs(bp.n - bp.ref_n)[tramo_e]
    r = {
        "mision": pref,
        "estrategia": params.get("estrategia", "zigzag"),
        "cascada": params.get("cascada_registro", "").split("/")[-1].replace("haarcascade_frontalface_", "").replace(".xml", ""),
        "v_busqueda": float(params.get("v_busqueda", "nan")),
        "duracion_s": tf - t0,
        "busqueda_s": bus.dt.sum(),
        "v_media_busq": bus.vh.mean(),
        "tilt_medio_busq": bus.tilt.mean(),
        "tilt_max": m.tilt.max(),
        "desvio_calle_p95": desvio.quantile(.95) if len(desvio) else np.nan,
        "desvio_calle_max": desvio.max() if len(desvio) else np.nan,
        "confirmados": len(civ),
        "aproximacion_s": m[m.estado == "APROXIMACION"].dt.sum(),
        "terminada": bool((m.estado == "FIN").any()),
        "cobertura": m.cobertura.max() if "cobertura" in m else np.nan,
    }
    if len(civ):
        d = np.linalg.norm(civ[["e", "n"]].values[:, None] - cab[None], axis=2)
        r["distintos"] = len(set(d.argmin(1)))
        r["err_medio_m"] = d.min(1).mean()
        r["err_max_m"] = d.min(1).max()
        r["ultimo_confirmado_s"] = civ.t_confirmacion.max() - t0
    fin = m.iloc[-1]
    r["aterrizaje_err_m"] = math.hypot(fin.e - verde[0], fin.n - verde[1])
    r["z_final"] = fin.z
    estados = m.groupby("estado", sort=False).dt.sum().round(1).to_dict()
    return r, estados, civ, t0, cab


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("prefijos", nargs="*")
    ap.add_argument("--csv", help="guardar la tabla en CSV")
    a = ap.parse_args()
    logs = RAIZ / "logs"
    prefs = a.prefijos or sorted(p.name[:-len("_mision.csv")] for p in logs.glob("*_mision.csv"))
    W = json.load(open(RAIZ / "datos" / "verdad" / "mundo.json"))
    cab = np.array([[v["x"] - math.sin(v["yaw"]) * 1.1, v["y"] + math.cos(v["yaw"]) * 1.1] for v in W["civiles"]])
    verde = (W["plataforma"]["x"], W["plataforma"]["y"])
    filas = []
    for p in prefs:
        # Si la misión se hizo con los civiles movidos (tools/mover_civiles.py), su verdad está al lado.
        cab_p = cab
        if (logs / f"{p}_mundo.json").exists():
            Wp = json.load(open(logs / f"{p}_mundo.json"))
            cab_p = np.array([[v["x"] - math.sin(v["yaw"]) * 1.1, v["y"] + math.cos(v["yaw"]) * 1.1]
                              for v in Wp["civiles"]])
        r, estados, civ, t0, _ = analizar(p, logs, cab_p, verde)
        filas.append(r)
        if len(prefs) == 1:
            print(f"misión {p}")
            print("  tiempo por estado (s):", estados)
            for _, c in civ.iterrows():
                d = np.hypot(cab_p[:, 0] - c.e, cab_p[:, 1] - c.n)  # verdad de esta misión (civiles movidos)
                k = d.argmin()
                print(f"  #{int(c.id)} → civil real {k + 1}: error {d[k]:.2f} m, confirmado a los "
                      f"{c.t_confirmacion - t0:.0f} s a {c.altura_confirmacion:.1f} m, GPS {c.gps}")
    df = pd.DataFrame(filas).set_index("mision")
    if a.csv:
        df.to_csv(a.csv)
    with pd.option_context("display.width", 200, "display.max_columns", 30):
        print(df.round(2).T.to_string())


if __name__ == "__main__":
    main()
