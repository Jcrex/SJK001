"""Análisis de un vuelo con el nodo de segmentación: qué civiles se vieron, con qué error y a qué coste.

Usa logs/<prefijo>_seg_{fotogramas,manchas}.csv y la verdad del .world (datos/verdad/mundo.json,
solo para evaluar). Dibuja el mapa de detecciones en docs/img/ (o --figura).

    uv run --with pandas --with numpy --with matplotlib python tools/analizar_vuelo.py [prefijo] [--figura RUTA]

Sin prefijo, usa el vuelo más reciente de logs/.
Además escribe logs/<prefijo>_civiles_estimados.json: los civiles que ha encontrado la PERCEPCIÓN
(agrupando sus detecciones enteras, sin usar la verdad), para volver a ellos en el siguiente vuelo.
"""
import argparse
import json
from pathlib import Path

import matplotlib
import numpy as np
import pandas as pd

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

RAIZ = Path(__file__).resolve().parents[1]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("prefijo", nargs="?")
    ap.add_argument("--figura")
    a = ap.parse_args()
    logs = RAIZ / "logs"
    pref = a.prefijo or sorted(p.name[:-len("_seg_fotogramas.csv")] for p in logs.glob("*_seg_fotogramas.csv"))[-1]
    f = pd.read_csv(logs / f"{pref}_seg_fotogramas.csv").sort_values("t")
    m = pd.read_csv(logs / f"{pref}_seg_manchas.csv")
    W = json.load(open(RAIZ / "datos" / "verdad" / "mundo.json"))
    P = np.array([[c["x"], c["y"]] for c in W["civiles"]])

    dur = f.t.iloc[-1] - f.t.iloc[0]
    print(f"vuelo {pref}: {len(f)} fotogramas en {dur:.0f} s de simulación ({len(f) / dur:.1f} Hz)")
    print(f"ms por fotograma: media {f.ms_total.mean():.2f}, p99 {f.ms_total.quantile(.99):.2f}, máx {f.ms_total.max():.2f}")
    if "desfase_pose_ms" in f:
        print(f"desfase pose − imagen: mediana {f.desfase_pose_ms.median():.0f} ms (corregido interpolando la pose)")

    c = m[(m.clase == "civil") & (m.toca_borde == 0)].copy()
    d = np.linalg.norm(c[["e_est", "n_est"]].values[:, None, :] - P[None], axis=2)
    c["id"], c["dist"] = d.argmin(1) + 1, d.min(1)
    lejos = c[c.dist > 2]
    print(f"manchas de civil enteras: {len(c)}; a más de 2 m de un civil real: {len(lejos)}")
    print("civil  fotogramas  err medio  p95   ΔE medio  ΔN medio  (m)")
    for i, g in c[c.dist <= 2].groupby("id"):
        de = g.e_est - P[i - 1, 0]
        dn = g.n_est - P[i - 1, 1]
        print(f"  {i}     {len(g):5d}      {g.dist.mean():.2f}    {g.dist.quantile(.95):.2f}   {de.mean():+.2f}     {dn.mean():+.2f}")
    vistos = sorted(c[c.dist <= 2].id.unique())
    print(f"civiles vistos: {len(vistos)} de {len(P)} {list(map(int, vistos))}")

    # Desfase residual: error en la dirección de vuelo frente a la velocidad.
    f["ve"] = np.gradient(f.e, f.t)
    cv = c[c.dist <= 2].merge(f[["t", "ve"]], on="t")
    mov = cv[np.abs(cv.ve) > 0.5]
    if len(mov) > 20:
        k, b = np.polyfit(mov.ve, mov.e_est - P[mov.id - 1, 0], 1)
        print(f"ΔE = {b:+.3f} + {k:.3f}·vE → desfase efectivo {k * 1000:.0f} ms")

    # Civiles estimados solo con la percepción: agrupar detecciones enteras a < 2 m (voraz por densidad).
    pts = c[["e_est", "n_est"]].values
    libres = np.ones(len(pts), bool)
    grupos = []
    while libres.any():
        idx = np.flatnonzero(libres)
        vec = [(np.linalg.norm(pts[idx] - pts[i], axis=1) < 2.0).sum() for i in idx]
        semilla = idx[int(np.argmax(vec))]
        miembros = idx[np.linalg.norm(pts[idx] - pts[semilla], axis=1) < 2.0]
        libres[miembros] = False
        if len(miembros) >= 30:
            e, n = np.median(pts[miembros], axis=0)
            grupos.append({"id": len(grupos) + 1, "e": round(float(e), 2), "n": round(float(n), 2),
                           "fotogramas": int(len(miembros))})
    json.dump(grupos, open(logs / f"{pref}_civiles_estimados.json", "w"), indent=1)
    print(f"civiles estimados por la percepción: {len(grupos)} → logs/{pref}_civiles_estimados.json")
    for g in grupos:
        dv = np.hypot(P[:, 0] - g["e"], P[:, 1] - g["n"]).min()
        print(f"  #{g['id']}: E {g['e']:6.2f}  N {g['n']:6.2f}  ({g['fotogramas']} fotogramas; a {dv:.2f} m del real)")

    fig, ax = plt.subplots(1, 2, figsize=(12, 5.2), gridspec_kw={"width_ratios": [1.25, 1]})
    ax[0].plot(f.e, f.n, color="0.55", lw=1, label="trayectoria del dron")
    ax[0].scatter(c.e_est, c.n_est, s=3, color="#d62728", alpha=.25, label=f"detecciones de civil ({len(c)})")
    ax[0].scatter(P[:, 0], P[:, 1], marker="x", s=70, color="k", label="civiles reales (.world)")
    for i, (x, y) in enumerate(P, 1):
        ax[0].annotate(str(i), (x, y), xytext=(5, 5), textcoords="offset points")
    ax[0].scatter([0], [0], marker="s", s=60, color="#2ca02c", label="plataforma (barco)")
    ax[0].scatter([40.6], [-29.9], marker="*", s=120, color="#1f77b4", label="pista GPS")
    ax[0].set(aspect="equal", xlabel="Este (m)", ylabel="Norte (m)", title="Detecciones proyectadas")
    ax[0].legend(fontsize=8, loc="upper right")
    ax[0].grid(alpha=.3)
    for i in vistos:
        s = c[(c.id == i) & (c.dist <= 2)]
        ax[1].scatter(s.e_est - P[i - 1, 0], s.n_est - P[i - 1, 1], s=4, alpha=.35,
                      label=f"civil {i}: {s.dist.mean():.2f} m")
    ax[1].add_patch(plt.Circle((0, 0), 0.5, fill=False, ls="--", color="0.4"))
    ax[1].set(aspect="equal", xlim=(-0.8, 0.8), ylim=(-0.8, 0.8), xlabel="ΔEste (m)", ylabel="ΔNorte (m)",
              title="Error de posición por civil (círculo 0.5 m)")
    ax[1].grid(alpha=.3)
    ax[1].legend(fontsize=8)
    plt.tight_layout()
    salida = Path(a.figura) if a.figura else RAIZ / "docs" / "img" / f"mapa_{pref}.png"
    plt.savefig(salida, dpi=110)
    print("figura:", salida.relative_to(RAIZ) if salida.is_relative_to(RAIZ) else salida)


if __name__ == "__main__":
    main()
