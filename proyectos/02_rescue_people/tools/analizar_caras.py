"""Análisis de la Fase 2: acierto del reconocimiento facial según la altura, el giro y la cascada.

Usa logs/<prefijo>_seg_caras.csv (segmentacion_node) y la verdad del .world (datos/verdad/mundo.json,
solo para evaluar: posición de la cabeza de cada civil). Una cara cuenta como acierto si su (E, N)
cae a menos de 0.5 m de una cabeza real; si cae más lejos, es un falso positivo.

    uv run --with pandas --with numpy --with matplotlib python tools/analizar_caras.py [prefijo] [--figura RUTA]
"""
import argparse
import json
import math
from pathlib import Path

import matplotlib
import numpy as np
import pandas as pd

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

RAIZ = Path(__file__).resolve().parents[1]
CABEZA_M = 1.1
TRAMOS = [3, 4, 5, 6, 8, 10, 12, 15, 20]


F, CX, CY = 283.0, 160.0, 120.0


def proyectar(u, v, e, n, z, ro, pi, ya):
    """Píxel → (E, N) con la actitud completa (igual que proyeccion.hpp)."""
    x, y, zz = -(v - CY) / F, -(u - CX) / F, -np.ones_like(u)
    cr, sr, cp, sp, cy, sy = np.cos(ro), np.sin(ro), np.cos(pi), np.sin(pi), np.cos(ya), np.sin(ya)
    y, zz = y * cr - zz * sr, y * sr + zz * cr
    x, zz = x * cp + zz * sp, -x * sp + zz * cp
    x, y = x * cy - y * sy, x * sy + y * cy
    t = z / (-zz)
    return e + x * t, n + y * t


def tramo(h):
    for t in TRAMOS:
        if h < t + 0.75:
            return t
    return 25


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("prefijo", nargs="?")
    ap.add_argument("--figura")
    a = ap.parse_args()
    logs = RAIZ / "logs"
    pref = a.prefijo or sorted(p.name[:-len("_seg_caras.csv")] for p in logs.glob("*_seg_caras.csv"))[-1]
    c = pd.read_csv(logs / f"{pref}_seg_caras.csv")
    f = pd.read_csv(logs / f"{pref}_seg_fotogramas.csv")
    # Reproyectar con la actitud de cada fotograma (los vuelos anteriores a la Fase 2 la suponían nivelada).
    c = c.merge(f[["t", "e", "n", "roll", "pitch"]], on="t", suffixes=("", "_dron"))
    c["e_est"], c["n_est"] = proyectar(c.u.values, c.v.values, c.e.values, c.n.values, c.z.values,
                                       c.roll.values, c.pitch.values, c.yaw.values)
    W = json.load(open(RAIZ / "datos" / "verdad" / "mundo.json"))
    cab = np.array([[v["x"] - math.sin(v["yaw"]) * CABEZA_M, v["y"] + math.cos(v["yaw"]) * CABEZA_M]
                    for v in W["civiles"]])

    c["tramo"] = c.z.apply(tramo)
    enc = c.encontrada == 1
    d = np.full(len(c), np.nan)
    if enc.any():
        pe = c.loc[enc, ["e_est", "n_est"]].values
        d[enc.values] = np.linalg.norm(pe[:, None, :] - cab[None], axis=2).min(1)
    c["dist"] = d
    c["acierto"] = enc & (c.dist < 0.5)
    c["falso"] = enc & (c.dist >= 0.5)
    print(f"vuelo {pref}: {c.t.nunique()} fotogramas con civiles enteros evaluados, {len(c)} pruebas de cara")

    for nc, g in c.groupby("cascada"):
        print(f"\n{nc}  ({g.ms.mean():.2f} ms por ROI, p99 {g.ms.quantile(.99):.2f})")
        print("  h(m)   pruebas  acierto  falsos  err cara (m)  cara px")
        for t, gt in g.groupby("tramo"):
            print(f"  {t:3d}    {len(gt):5d}   {100 * gt.acierto.mean():5.1f}%  {gt.falso.sum():5d}   "
                  f"{gt.dist[gt.acierto].mean():6.2f}       {gt.cara_px.mean():5.1f}")
        giro = g[g.tramo == 6].copy()
        if len(giro):
            giro["yaw_deg"] = (np.degrees(giro.yaw).round(-1) % 360).astype(int)
            print("  a 6 m según el yaw del dron:",
                  ", ".join(f"{y}°: {100 * gy.acierto.mean():.0f}% ({len(gy)})" for y, gy in giro.groupby("yaw_deg")))

    fig, ax = plt.subplots(figsize=(7, 4))
    for nc, g in c.groupby("cascada"):
        s = g.groupby("tramo").acierto.mean() * 100
        ax.plot(s.index, s.values, marker="o", label=nc.replace("haarcascade_", ""))
    ax.set(xlabel="altura sobre el agua (m)", ylabel="caras confirmadas (%)", ylim=(-5, 105),
           title="Fase 2: reconocimiento facial en la ROI enderezada")
    ax.grid(alpha=.3)
    ax.legend()
    plt.tight_layout()
    salida = Path(a.figura) if a.figura else RAIZ / "docs" / "img" / f"caras_{pref}.png"
    plt.savefig(salida, dpi=110)
    print("\nfigura:", salida)


if __name__ == "__main__":
    main()
