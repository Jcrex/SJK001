"""Macroanálisis del proyecto Rescue People: geometría, percepción, registro, estrategias y control.

Lee solo telemetría ya registrada (logs/ y datos/): no lanza la simulación ni ningún vuelo.
La verdad del .world (datos/verdad/mundo.json y logs/*_mundo.json) se usa SOLO para evaluar.

    cd proyectos/02_rescue_people
    uv run --with pandas --with numpy --with matplotlib --with scipy python tools/macro_analisis.py

Escribe las figuras en docs/img/estudio/ (NN_descripcion.png) y todas las tablas por la salida estándar.
El texto que las explica está en docs/ESTUDIO_RESCATE.md.
"""
import json
import math
import re
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.colors as mcolors  # noqa: E402
import matplotlib.pyplot as plt  # noqa: E402
import numpy as np  # noqa: E402
import pandas as pd  # noqa: E402
from scipy.stats import beta  # noqa: E402

RAIZ = Path(__file__).resolve().parents[1]
LOGS = RAIZ / "logs"
DATOS = RAIZ / "datos"
FIG = RAIZ / "docs" / "img" / "estudio"
FIG.mkdir(parents=True, exist_ok=True)

# Cámara ventral (ENTORNO §3) y parámetros del código (segmentacion.hpp, caras.hpp, mision.hpp, patron.hpp)
F, CX, CY, W_PX, H_PX = 283.0, 160.0, 120.0, 320, 240
AREA_CIVIL_M2, AREA_REL = 1.95, (0.35, 2.2)
CARA_M, ESCALA_V, CARA_OBJ, AMPL_MAX = (0.40, 0.81), 0.71, 48.0, 6.0
CABEZA_M = 1.1                      # centro del plano → centro de la cara
PISTA, LADO, SOLAPE, H_BUSQ = (40.6, -29.9), 40.0, 0.2, 12.0
A_FRENADO, A_LATERAL = 0.8, 0.8
LAT0, LON0 = 40 + 16 / 60 + 48.2 / 3600, -(3 + 49 / 60 + 3.5 / 3600)

# Paleta categórica en orden fijo (skill dataviz, modo claro) y tintas de texto
C = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
TXT, TXT2, GRIS = "#191919", "#666666", "#b5b5b5"
plt.rcParams.update({
    "axes.grid": True, "grid.alpha": 0.25, "grid.color": GRIS, "axes.spines.top": False,
    "axes.spines.right": False, "figure.dpi": 110, "axes.edgecolor": TXT2, "axes.labelcolor": TXT,
    "xtick.color": TXT2, "ytick.color": TXT2, "text.color": TXT, "axes.titleweight": "bold",
    "axes.titlesize": 11, "lines.linewidth": 2, "legend.frameon": False, "legend.fontsize": 8.5,
    "savefig.facecolor": "white", "figure.facecolor": "white",
})

ESTRATEGIAS = {  # configuración de la tanda → (etiqueta, color)
    "zigzag_yunet": ("Zigzag", C[0]),
    "arquimedes_yunet": ("Arquímedes", C[1]),
    "espiral_cuadrada_yunet": ("Espiral cuadrada", C[2]),
    "sector_yunet": ("Sector", C[3]),
    "ascenso_yunet": ("Ascenso", C[4]),
    "arquimedes_cob_yunet": ("Arquímedes + cobertura", C[5]),
    "zigzag_alt2": ("Zigzag · alt2", C[6]),
    "zigzag_default": ("Zigzag · default", C[7]),
    "mov_zigzag_yunet": ("Zigzag · movidos", C[0]),
    "mov_arquimedes_yunet": ("Arquímedes · movidos", C[1]),
    "mov_arquimedes_cob_yunet": ("Arquímedes + cob. · movidos", C[5]),
}
ESTADOS = ["DESPEGUE", "TRANSITO", "BUSQUEDA", "APROXIMACION", "REGRESO", "APROX_BARCO", "ATERRIZAJE"]
COL_EST = dict(zip(ESTADOS, [GRIS, C[6], C[0], C[7], C[2], C[3], C[4]]))
RESUMEN = {}   # cifras clave para el informe final


def titulo(t):
    print("\n" + "=" * 90 + f"\n{t}\n" + "=" * 90)


def guardar(fig, nombre):
    fig.savefig(FIG / nombre, dpi=120, bbox_inches="tight")
    plt.close(fig)
    print(f"  figura → docs/img/estudio/{nombre}")


def ic_binomial(k, n, conf=0.95):
    """Intervalo de Clopper-Pearson para k éxitos de n."""
    a = (1 - conf) / 2
    lo = 0.0 if k == 0 else beta.ppf(a, k, n - k + 1)
    hi = 1.0 if k == n else beta.ppf(1 - a, k + 1, n - k)
    return lo, hi


# ------------------------------------------------------------------ geometría (igual que el C++)
def proyectar(u, v, e, n, z, ro, pi, ya, z_obj=0.0):
    """Píxel → (E, N) en el plano z_obj con la actitud completa R = Rz·Ry·Rx (proyeccion.hpp)."""
    x, y, zz = -(v - CY) / F, -(u - CX) / F, -np.ones_like(np.asarray(u, float))
    cr, sr, cp, sp, cy, sy = np.cos(ro), np.sin(ro), np.cos(pi), np.sin(pi), np.cos(ya), np.sin(ya)
    y, zz = y * cr - zz * sr, y * sr + zz * cr
    x, zz = x * cp + zz * sp, -x * sp + zz * cp
    x, y = x * cy - y * sy, x * sy + y * cy
    t = (z - z_obj) / (-zz)
    return e + x * t, n + y * t


def a_pixel(pe, pn, e, n, z, ro, pi, ya, z_obj=0.0):
    """(E, N, z_obj) → píxel (en_a_pixel de proyeccion.hpp)."""
    x, y, zz = pe - e, pn - n, z_obj - z
    cy, sy = np.cos(ya), np.sin(ya)
    x, y = cy * x + sy * y, -sy * x + cy * y
    cp, sp = np.cos(pi), np.sin(pi)
    x, zz = cp * x - sp * zz, sp * x + cp * zz
    cr, sr = np.cos(ro), np.sin(ro)
    y, zz = cr * y + sr * zz, -sr * y + cr * zz
    prof = -zz
    return CX - F * y / prof, CY - F * x / prof


def huella(h):
    return W_PX * h / F, H_PX * h / F   # ancho (u), alto (v)


def cabezas(mundo):
    return np.array([[c["x"] - math.sin(c["yaw"]) * CABEZA_M, c["y"] + math.cos(c["yaw"]) * CABEZA_M]
                     for c in mundo["civiles"]])


def centros(mundo):
    return np.array([[c["x"], c["y"]] for c in mundo["civiles"]])


# ------------------------------------------------------------------ GPS (LocalCartesian de GeographicLib, WGS84)
WGS_A, WGS_F = 6378137.0, 1 / 298.257223563
WGS_E2 = WGS_F * (2 - WGS_F)


def _ecef(lat, lon, h=0.0):
    la, lo = np.radians(lat), np.radians(lon)
    N = WGS_A / np.sqrt(1 - WGS_E2 * np.sin(la) ** 2)
    return np.array([(N + h) * np.cos(la) * np.cos(lo), (N + h) * np.cos(la) * np.sin(lo),
                     (N * (1 - WGS_E2) + h) * np.sin(la)])


def enu_a_gps(e, n, u=0.0):
    la, lo = np.radians(LAT0), np.radians(LON0)
    R = np.array([[-np.sin(lo), np.cos(lo), 0],
                  [-np.sin(la) * np.cos(lo), -np.sin(la) * np.sin(lo), np.cos(la)],
                  [np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la)]])
    X = _ecef(LAT0, LON0)[:, None] + R.T @ np.vstack([np.atleast_1d(e), np.atleast_1d(n),
                                                       np.full(np.size(e), u)])
    x, y, z = X
    lon = np.arctan2(y, x)
    p = np.hypot(x, y)
    lat = np.arctan2(z, p * (1 - WGS_E2))
    for _ in range(6):
        N = WGS_A / np.sqrt(1 - WGS_E2 * np.sin(lat) ** 2)
        h = p / np.cos(lat) - N
        lat = np.arctan2(z, p * (1 - WGS_E2 * N / (N + h)))
    return np.degrees(lat), np.degrees(lon)


def dms(lat, lon):
    def f(x, pos, neg):
        hemi, x = (pos if x >= 0 else neg), abs(x)
        d = int(x)
        m = int((x - d) * 60)
        return f"{d}°{m:02d}'{(x - d - m / 60) * 3600:05.2f}\"{hemi}"
    return f(lat, "N", "S") + " " + f(lon, "E", "W")


# ------------------------------------------------------------------ patrones (patron.hpp en Python)
def zigzag(ce, cn, lado, h, solape=SOLAPE):
    ancho = huella(h)[0]
    paso = ancho * (1 - solape)
    k = max(1, math.ceil((lado - ancho) / paso) + 1)
    n0 = cn - lado / 2 + ancho / 2
    out = []
    for i in range(k):
        ida = i % 2 == 0
        out += [(ce - lado / 2 if ida else ce + lado / 2, n0 + i * paso), (ce + lado / 2 if ida else ce - lado / 2, n0 + i * paso)]
    return np.array(out), paso, k


def espiral_cuadrada(ce, cn, lado, h, solape=SOLAPE):
    s = (1 - solape) * min(huella(h))
    out, e, n, k = [(ce, cn)], ce, cn, 0
    de, dn = [1, 0, -1, 0], [0, 1, 0, -1]
    while True:
        largo = s * (k // 2 + 1)
        e, n = e + de[k % 4] * largo, n + dn[k % 4] * largo
        out.append((e, n))
        if largo / 2 > lado / 2 + s:
            break
        k += 1
    return np.array(out), s


def sector(ce, cn, radio, petalos=6):
    out = [(ce, cn)]
    for i in range(petalos):
        a0, a1 = 2 * math.pi * i / petalos, 2 * math.pi * (i + 1) / petalos
        out += [(ce + radio * math.cos(a0), cn + radio * math.sin(a0)),
                (ce + radio * math.cos(a1), cn + radio * math.sin(a1)), (ce, cn)]
    return np.array(out)


def arquimedes(ce, cn, h_ini, h_max, r_max, solape=SOLAPE, paso_arco=2.0):
    out = [(ce, cn, h_ini, 0.0)]
    r = th = 0.0
    while r < r_max:
        h = h_ini + (h_max - h_ini) * min(1.0, r / r_max)
        s = (1 - solape) * min(huella(h))
        b = s / (2 * math.pi)
        dth = paso_arco / max(0.5, math.hypot(r, b))
        th += dth
        r += b * dth
        out.append((ce + r * math.cos(th), cn + r * math.sin(th), h, th))
    return np.array(out)


def longitud(p):
    return float(np.hypot(*np.diff(p[:, :2], axis=0).T).sum())


# ------------------------------------------------------------------ cobertura (MapaCobertura en Python)
def cobertura(m, lado=LADO, celda=2.0, margen=1.7):
    """Devuelve (t, fracción vista) replicando MapaCobertura::marcar en cada ciclo de control."""
    k = math.ceil(lado / celda)
    g = (np.arange(k) + 0.5) * celda
    ge, gn = np.meshgrid(PISTA[0] - lado / 2 + g, PISTA[1] - lado / 2 + g, indexing="ij")
    ge, gn = ge.ravel(), gn.ravel()
    s = m[m.estado.isin(["TRANSITO", "BUSQUEDA", "APROXIMACION"]) & (m.z >= 3.0)]
    primera = np.full(ge.size, np.inf)
    for i0 in range(0, len(s), 500):
        b = s.iloc[i0:i0 + 500]
        ax = (H_PX * b.z.values / F) / 2 - margen
        ay = (W_PX * b.z.values / F) / 2 - margen
        c, sn = np.cos(b.yaw.values), np.sin(b.yaw.values)
        de = ge[None] - b.e.values[:, None]
        dn = gn[None] - b.n.values[:, None]
        xb = c[:, None] * de + sn[:, None] * dn
        yb = -sn[:, None] * de + c[:, None] * dn
        dentro = (np.abs(xb) <= ax[:, None]) & (np.abs(yb) <= ay[:, None]) & (ax[:, None] > 0)
        tt = np.where(dentro, b.t.values[:, None], np.inf).min(0)
        primera = np.minimum(primera, tt)
    return primera


# ------------------------------------------------------------------ carga de misiones
def cargar_mision(pref):
    m = pd.read_csv(LOGS / f"{pref}_mision.csv").drop_duplicates("t").reset_index(drop=True)
    # dt acotado: el primer ciclo llega con t = 0 antes de que haya reloj de simulación
    m["dt"] = m.t.diff().fillna(0).clip(0, 0.5)
    # velocidad por diferencias centradas en ±2 muestras (el ciclo de 20 Hz va por reloj de pared y a veces
    # repite casi el mismo t simulado, lo que hace estallar np.gradient)
    i0, i1 = np.clip(np.arange(len(m)) - 2, 0, len(m) - 1), np.clip(np.arange(len(m)) + 2, 0, len(m) - 1)
    dtc = (m.t.values[i1] - m.t.values[i0])
    with np.errstate(invalid="ignore", divide="ignore"):
        m["vh"] = np.where(dtc > 0.05, np.hypot(m.e.values[i1] - m.e.values[i0], m.n.values[i1] - m.n.values[i0]) / dtc, np.nan)
    m["tilt"] = np.degrees(np.hypot(m.roll, m.pitch))
    civ_f = LOGS / f"{pref}_civiles.csv"
    civ = pd.read_csv(civ_f) if civ_f.exists() else pd.DataFrame()
    params = {}
    pf = LOGS / f"{pref}_parametros.txt"
    if pf.exists():
        params = dict(line.split(" ", 1) for line in pf.read_text().splitlines() if " " in line)
    mf = LOGS / f"{pref}_mundo.json"
    mundo = json.load(open(mf)) if mf.exists() else MUNDO
    t0 = m[m.estado == "DESPEGUE"].t.min()
    tf = m[m.estado == "FIN"].t.min() if (m.estado == "FIN").any() else m.t.max()
    return dict(pref=pref, m=m, civ=civ, params=params, mundo=mundo, t0=t0, tf=tf,
                movidos=mf.exists())


def metricas(d):
    m, civ, t0 = d["m"], d["civ"], d["t0"]
    cab = cabezas(d["mundo"])
    vuelo = m[(m.t >= t0) & (m.t <= d["tf"])]
    paso = np.hypot(np.diff(vuelo.e), np.diff(vuelo.n))
    bus = m[m.estado == "BUSQUEDA"]
    pb = np.hypot(np.diff(bus.e), np.diff(bus.n))
    pb = pb[np.diff(bus.t) < 0.5]
    r = dict(mision=d["pref"], config=re.sub(r"_\d$", "", re.sub(r"^\d+-\d+_t_", "", d["pref"])) if "_t_" in d["pref"]
             else re.sub(r"^\d+-\d+_", "", d["pref"]),
             estrategia=d["params"].get("estrategia", "zigzag"),
             v_busqueda=float(d["params"].get("v_busqueda", "nan")),
             duracion_s=d["tf"] - t0, distancia_m=paso.sum(), dist_busqueda_m=pb.sum(),
             subida_m=np.clip(np.diff(vuelo.z), 0, None).sum(), z_max=vuelo.z.max(),
             tilt_medio_busq=bus.tilt.mean(), tilt_max=vuelo.tilt.max())
    for est in ESTADOS:
        r[f"t_{est}"] = m.loc[m.estado == est, "dt"].sum()
    r["v_media_busq"] = r["dist_busqueda_m"] / max(r["t_BUSQUEDA"], 1e-6)
    r["confirmados"] = len(civ)
    r["pistas"] = int(m.pistas.max())          # pistas abiertas sin confirmar (máximo durante la misión)
    r["pistas_final"] = int(m.pistas.iloc[-1])
    if len(civ):
        dd = np.linalg.norm(civ[["e", "n"]].values[:, None] - cab[None], axis=2)
        asign = dd.argmin(1)
        r["distintos"] = len(set(asign))
        r["duplicados"] = len(civ) - r["distintos"]
        r["err_medio_m"], r["err_max_m"] = dd.min(1).mean(), dd.min(1).max()
        r["primer_conf_s"] = civ.t_confirmacion.min() - t0
        r["ultimo_conf_s"] = civ.t_confirmacion.max() - t0
        r["h_conf_media"] = civ.altura_confirmacion.mean()
    else:
        r["distintos"] = r["duplicados"] = 0
    r["perdidos"] = len(cab) - r["distintos"]
    fin = m.iloc[-1]
    r["aterrizaje_m"] = math.hypot(fin.e - MUNDO["plataforma"]["x"], fin.n - MUNDO["plataforma"]["y"])
    primera = cobertura(m)
    r["cobertura"] = np.isfinite(primera).mean()
    r["cobertura_registrada"] = m.cobertura.max() if "cobertura" in m else np.nan
    d["primera_vista"] = primera
    return r


MUNDO = json.load(open(DATOS / "verdad" / "mundo.json"))
CAB0, CEN0 = cabezas(MUNDO), centros(MUNDO)


# =================================================================== 1. geometría de la cámara
def geometria():
    titulo("1. GEOMETRÍA DE LA CÁMARA: huella, px/m y área esperada de un civil")
    hs = np.array([3, 4, 5, 8, 10, 12, 15, 20])
    tab = pd.DataFrame({"h_m": hs, "huella_ancho_m": huella(hs)[0], "huella_alto_m": huella(hs)[1],
                        "cm_px": 100 * hs / F, "area_civil_px": AREA_CIVIL_M2 * (F / hs) ** 2,
                        "cara_ancho_px": CARA_M[0] * F / hs,
                        "ampliacion": np.minimum(AMPL_MAX, CARA_OBJ / (CARA_M[0] * F / hs))})
    print(tab.round(2).to_string(index=False))

    # Validación: área de las manchas de civil enteras frente a 1.95·(f/h)² en el vuelo de bajadas (3–12 m)
    f = pd.read_csv(LOGS / "20261129-165756_seg_fotogramas.csv")
    mm = pd.read_csv(LOGS / "20261129-165756_seg_manchas.csv")
    c = mm[(mm.clase == "civil") & (mm.toca_borde == 0)].merge(f[["t", "z"]], on="t")
    c["rel"] = c.area / (AREA_CIVIL_M2 * (F / c.z) ** 2)
    c["hb"] = c.z.round()
    v = c.groupby("hb").rel.describe()[["count", "50%", "25%", "75%"]]
    print("\nÁrea medida / área esperada de las manchas de civil enteras (vuelo 165756):")
    print(v.round(3).to_string())
    print(f"  global: mediana {c.rel.median():.3f}, p5–p95 {c.rel.quantile(.05):.2f}–{c.rel.quantile(.95):.2f}; "
          f"fuera de [0.35, 2.2]: {((c.rel < .35) | (c.rel > 2.2)).mean() * 100:.2f} %")
    # Las manchas que se aceptaron como civil ya pasaron el filtro de área: se miran también las «otro»
    o = mm[(mm.clase == "otro") & (mm.toca_borde == 0) & (mm.frac_cuerpo > 0.35)].merge(f[["t", "z"]], on="t")
    print(f"  manchas «otro» enteras con color de cuerpo (rechazadas por área): {len(o)}")
    RESUMEN["area_rel_mediana"] = c.rel.median()

    fig, ax = plt.subplots(1, 3, figsize=(15, 4.3))
    h = np.linspace(2, 21, 200)
    a = ax[0]
    a.plot(h, huella(h)[0], color=C[0], label="ancho de la huella (eje u)")
    a.plot(h, huella(h)[1], color=C[1], label="alto de la huella (eje v)")
    a.plot(h, 0.8 * huella(h)[0], color=C[0], ls="--", lw=1.3, label="separación de calles 0.8·ancho")
    a.axvline(H_BUSQ, color=GRIS, lw=1)
    a.text(H_BUSQ + .3, 2, "h de búsqueda\n12 m", color=TXT2, fontsize=8)
    a.set(xlabel="altura sobre el agua h (m)", ylabel="metros sobre el agua", title="Huella de la cámara ventral")
    a.legend(loc="upper left")
    a = ax[1]
    a.semilogy(h, AREA_CIVIL_M2 * (F / h) ** 2, color=TXT, label="esperada 1.95·(f/h)²")
    a.fill_between(h, AREA_REL[0] * AREA_CIVIL_M2 * (F / h) ** 2, AREA_REL[1] * AREA_CIVIL_M2 * (F / h) ** 2,
                   color=C[0], alpha=.12, label="banda aceptada ×0.35–×2.2")
    sub = c.sample(min(4000, len(c)), random_state=1)
    a.scatter(sub.z, sub.area, s=4, color=C[1], alpha=.35, label=f"manchas de civil enteras ({len(c)})")
    a.set(xlabel="altura h (m)", ylabel="área (px, escala log)", title="Área de un civil: modelo y vuelo de bajadas")
    a.legend(loc="upper right")
    a = ax[2]
    a.plot(h, CARA_M[0] * F / h, color=C[0], label="ancho de la cara 0.40·f/h")
    a.plot(h, np.minimum(AMPL_MAX, CARA_OBJ / (CARA_M[0] * F / h)) * CARA_M[0] * F / h, color=C[2],
           label="tras ampliar (objetivo 48 px, máx ×6)")
    a.axhline(24, color=C[7], ls="--", lw=1.3, label="ventana de Haar 24 px")
    a.set(xlabel="altura h (m)", ylabel="píxeles", title="Tamaño de la cara en la imagen", ylim=(0, 60))
    a.legend(loc="upper right")
    fig.suptitle("Figura 1 · Geometría de la cámara ventral (f = 283 px, 320 × 240)", fontweight="bold")
    guardar(fig, "01_geometria_camara.png")


# =================================================================== 2. colores HSV
def hsv_capturas():
    titulo("2. SEGMENTACIÓN HSV: dónde caen los píxeles de las capturas reales")
    rangos = {"agua": ((95, 80, 115), (110, 125, 155)), "cuerpo": ((50, 15, 90), (70, 45, 170)),
              "verde": ((45, 120, 50), (75, 255, 255))}
    imgs = ["civiles_h8", "civiles_h10", "face1_h3", "face1_h4", "barco_h3", "barco_h10"]
    pix = []
    for nombre in imgs:
        im = plt.imread(DATOS / "capturas" / f"{nombre}.png")[..., :3]
        hsv = mcolors.rgb_to_hsv(im.reshape(-1, 3))
        hsv = np.c_[hsv[:, 0] * 180, hsv[:, 1] * 255, hsv[:, 2] * 255]   # escala de OpenCV
        pix.append(pd.DataFrame(hsv, columns=["H", "S", "V"]).assign(img=nombre))
    p = pd.concat(pix, ignore_index=True)

    def dentro(df, r):
        lo, hi = r
        return ((df.H >= lo[0]) & (df.H <= hi[0]) & (df.S >= lo[1]) & (df.S <= hi[1]) & (df.V >= lo[2]) & (df.V <= hi[2]))
    p["clase"] = "otro"
    for k, r in rangos.items():
        p.loc[dentro(p, r) & (p.clase == "otro"), "clase"] = k
    piel = (((p.H <= 35) | (p.H >= 170)) & (p.S >= 40) & (p.V >= 30))
    p.loc[piel & (p.clase == "otro"), "clase"] = "piel"
    t = p.groupby("img").clase.value_counts(normalize=True).unstack().fillna(0) * 100
    print("Porcentaje de píxeles de cada captura en cada máscara (prioridad agua > cuerpo > verde > piel):")
    print(t.round(1).to_string())
    print("\nHSV medianos por clase (todas las capturas):")
    print(p.groupby("clase")[["H", "S", "V"]].median().round(0).to_string())

    fig, ax = plt.subplots(1, 2, figsize=(13, 4.6))
    sub = p.sample(120000, random_state=0)
    ax[0].hist2d(sub.H, sub.S, bins=[90, 128], range=[[0, 180], [0, 255]], cmap="Greys",
                 norm=mcolors.LogNorm())
    for (k, r), col in zip(list(rangos.items()) + [("piel", ((0, 40, 30), (35, 255, 255)))], [C[0], C[1], C[5], C[7]]):
        lo, hi = r
        ax[0].add_patch(plt.Rectangle((lo[0], lo[1]), hi[0] - lo[0], hi[1] - lo[1], fill=False, ec=col, lw=2))
        ax[0].text(lo[0] + 1.5, hi[1] - 12 if k != "cuerpo" else hi[1] + 3, k, color=col, fontsize=9, fontweight="bold")
    ax[0].set(xlabel="tono H (OpenCV, 0–180)", ylabel="saturación S (0–255)",
              title="Histograma H–S de 6 capturas reales (escala log)")
    ax[1].hist2d(sub.S, sub.V, bins=[128, 128], range=[[0, 255], [0, 255]], cmap="Greys", norm=mcolors.LogNorm())
    for (k, r), col in zip(rangos.items(), [C[0], C[1], C[5]]):
        lo, hi = r
        ax[1].add_patch(plt.Rectangle((lo[1], lo[2]), hi[1] - lo[1], hi[2] - lo[2], fill=False, ec=col, lw=2))
        ax[1].text(lo[1] + 2, hi[2] - 12 if k == "verde" else hi[2] + 3, k, color=col, fontsize=9, fontweight="bold")
    ax[1].set(xlabel="saturación S", ylabel="brillo V", title="Histograma S–V: el cuerpo se separa del agua por S")
    fig.suptitle("Figura 2 · Rangos HSV del código frente a los píxeles reales", fontweight="bold")
    guardar(fig, "02_hsv_rangos.png")


# =================================================================== 3. segmentación: precisión, exhaustividad, coste
def segmentacion():
    titulo("3. SEGMENTACIÓN EN VIVO: precisión, exhaustividad y coste")
    filas = []
    out = {}
    for pref, nombre in [("20261129-163520", "Fase 1 · barrido 12 m"), ("20261129-165756", "Fase 2 · bajadas 12→3 m"),
                         ("20261129-172250", "Fase 2 · barrido con registro")]:
        f = pd.read_csv(LOGS / f"{pref}_seg_fotogramas.csv")
        mm = pd.read_csv(LOGS / f"{pref}_seg_manchas.csv")
        fv = f[f.z > 2.5].copy()
        # Verdad: cada civil proyectado con la pose del fotograma; «entero» si el disco de 1.68 m cabe en la imagen
        vis = []
        for i, (pe, pn) in enumerate(CEN0):
            u, v = a_pixel(pe, pn, fv.e.values, fv.n.values, fv.z.values, fv.roll.values, fv.pitch.values, fv.yaw.values)
            r = 1.68 * F / fv.z.values
            ent = (u >= r) & (u <= W_PX - r) & (v >= r) & (v <= H_PX - r)
            vis.append(pd.DataFrame({"t": fv.t.values[ent], "civil": i}))
        vis = pd.concat(vis)
        c = mm[(mm.clase == "civil") & (mm.toca_borde == 0)].merge(
            f[["t", "e", "n", "z", "roll", "pitch", "yaw"]], on="t")
        c["ea"], c["na"] = proyectar(c.u.values, c.v.values, c.e.values, c.n.values, c.z.values, c.roll.values,
                                     c.pitch.values, c.yaw.values)
        d = np.linalg.norm(c[["ea", "na"]].values[:, None] - CEN0[None], axis=2)
        c["civil"], c["dist"] = d.argmin(1), d.min(1)
        buenos = c[c.dist < 2]
        hit = vis.merge(buenos[["t", "civil"]].drop_duplicates(), on=["t", "civil"], how="left", indicator=True)
        rec = (hit._merge == "both").mean()
        prec = len(buenos) / max(1, len(c))
        frag = mm[(mm.clase == "civil") & (mm.toca_borde == 1)]
        filas.append(dict(vuelo=nombre, fotogramas=len(f), duracion_s=f.t.max() - f.t.min(),
                          hz=len(f) / (f.t.max() - f.t.min()), ms_medio=f.ms_total.mean(),
                          ms_p99=f.ms_total.quantile(.99), ms_max=f.ms_total.max(),
                          detecciones_enteras=len(c), a_mas_2m=int((c.dist >= 2).sum()), precision=prec,
                          civil_entero_fotogramas=len(vis), exhaustividad=rec,
                          civiles_vistos=buenos.civil.nunique(), fragmentos_borde=len(frag)))
        out[pref] = (f, c, vis, hit)
    tab = pd.DataFrame(filas).set_index("vuelo")
    print(tab.round(3).T.to_string())
    RESUMEN["seg"] = tab

    # Exhaustividad según la altura (vuelo de bajadas) y qué falla
    f, c, vis, hit = out["20261129-165756"]
    hit = hit.merge(f[["t", "z"]], on="t")
    hit["hb"] = hit.z.round()
    rh = hit.groupby("hb").apply(lambda g: pd.Series({"n": len(g), "exhaustividad": (g._merge == "both").mean()}))
    print("\nExhaustividad por altura (165756):")
    print(rh.round(3).to_string())

    # Coste por fotograma frente a la altura y al número de manchas (Fase 1)
    f1 = out["20261129-163520"][0]
    fig, ax = plt.subplots(1, 3, figsize=(15, 4.3))
    a = ax[0]
    a.hist(f1.ms_total, bins=np.linspace(0, 10, 80), color=C[0])
    a.axvline(f1.ms_total.mean(), color=TXT, lw=1.2, ls="--")
    a.text(f1.ms_total.mean() + .15, a.get_ylim()[1] * .8, f"media {f1.ms_total.mean():.2f} ms\np99 "
           f"{f1.ms_total.quantile(.99):.1f} ms", fontsize=8.5)
    a.set(xlabel="ms por fotograma (segmentación completa)", ylabel="fotogramas",
          title=f"Coste por fotograma ({len(f1)} fot., Fase 1)")
    a = ax[1]
    for lbl, sel, col in [("en el barco (z < 3 m)", f1.z < 3, C[1]), ("buscando (z ≥ 3 m)", f1.z >= 3, C[0])]:
        a.scatter(f1.manchas[sel] + np.random.default_rng(0).uniform(-.25, .25, sel.sum()), f1.ms_total[sel], s=4,
                  alpha=.3, color=col, label=lbl)
    a.set(xlabel="manchas en el fotograma", ylabel="ms", title="Coste frente al número de manchas")
    a.legend(loc="upper right")
    a = ax[2]
    f1b = f1[f1.z >= 3].copy()
    f1b["zb"] = pd.cut(f1b.z, [3, 6, 9, 11.5, 13], labels=["3–6", "6–9", "9–11.5", "11.5–13"])
    et = f1b.groupby("zb", observed=True)[["ms_hsv", "ms_mascaras", "ms_componentes", "ms_clasificar"]].mean()
    izq = np.zeros(len(et))
    for k_, (col_, lab_) in enumerate([("ms_hsv", "BGR→HSV"), ("ms_mascaras", "máscaras + apertura"),
                                      ("ms_componentes", "componentes conexas"), ("ms_clasificar", "medir y clasificar")]):
        a.barh(range(len(et)), et[col_], left=izq, color=C[k_], height=.6, label=lab_, edgecolor="white", lw=1.5)
        izq += et[col_].values
    a.set_yticks(range(len(et)), [f"{x} m" for x in et.index])
    a.set(xlabel="ms medios por etapa", title="Coste por etapa según la altura (buscando)")
    a.legend(loc="lower right", fontsize=7.5)
    print("\nms por etapa según la altura (Fase 1, z ≥ 3 m):")
    print(et.round(3).to_string())
    fig.suptitle("Figura 3 · Segmentación en vivo: coste por fotograma y por etapa", fontweight="bold")
    guardar(fig, "03_segmentacion.png")
    return out


# =================================================================== 4. orientación de la cabeza y ROI
def orientacion(out):
    titulo("4. ORIENTACIÓN: dirección de la cabeza (centroide → piel) frente a la verdad")
    errs = []
    for pref in ["20261129-163520", "20261129-165756", "20261129-172250"]:
        f, c, vis, hit = out[pref]
        mm = pd.read_csv(LOGS / f"{pref}_seg_manchas.csv")
        c = c.merge(mm[["t", "id", "tiene_cabeza", "ang_cabeza_deg"]].rename(columns={"id": "mid"}),
                    left_on=["t", "id"], right_on=["t", "mid"], suffixes=("", "_m"))
        c = c[(c.dist < 2) & (c.tiene_cabeza == 1)]
        yc = np.array([MUNDO["civiles"][i]["yaw"] for i in c.civil])
        dx, dy = -np.sin(yc), np.cos(yc)                     # cabeza en el mundo
        xb = np.cos(c.yaw) * dx + np.sin(c.yaw) * dy           # al cuerpo
        yb = -np.sin(c.yaw) * dx + np.cos(c.yaw) * dy
        verdad = np.degrees(np.arctan2(-yb, xb))               # 0 = arriba, + = a la derecha (horario)
        e = (c.ang_cabeza_deg - verdad + 180) % 360 - 180
        errs.append(pd.DataFrame({"vuelo": pref, "err": e.values, "z": c.z.values}))
    e = pd.concat(errs)
    print(f"{len(e)} manchas de civil con cabeza: error medio {e.err.mean():+.2f}°, |error| mediano "
          f"{e.err.abs().median():.2f}°, p95 {e.err.abs().quantile(.95):.2f}°, máx {e.err.abs().max():.1f}°; "
          f"> 20°: {(e.err.abs() > 20).mean() * 100:.2f} %")
    print(e.groupby(e.z.round()).err.apply(lambda s: s.abs().quantile(.95)).round(2).rename("p95 |err| por altura").to_string())
    RESUMEN["cabeza_p95"] = e.err.abs().quantile(.95)

    fig = plt.figure(figsize=(15, 4.6))
    gs = fig.add_gridspec(1, 3, width_ratios=[1, 1.9, 0.01])
    a = fig.add_subplot(gs[0])
    a.hist(e.err, bins=np.linspace(-20, 20, 81), color=C[0])
    a.set(xlabel="error de la dirección de la cabeza (°)", ylabel="manchas",
          title=f"Dirección de la cabeza: p95 = {e.err.abs().quantile(.95):.1f}°")
    # Montaje de ROIs enderezadas de la evaluación offline (YuNet, primera cascada evaluada)
    rois = sorted((LOGS / "eval_caras" / "rois").glob("*.png"))
    sel = [r for r in rois if "f000" not in r.name] + [r for r in rois if "f000" in r.name][:4]
    sel = sel[:10]
    sub = gs[1].subgridspec(2, 5, wspace=.1, hspace=.35)
    for k, r in enumerate(sel):
        a2 = fig.add_subplot(sub[k // 5, k % 5])
        a2.imshow(plt.imread(r), cmap="gray")
        a2.set_xticks([]), a2.set_yticks([])
        a2.grid(False)
        hh = r.name.split("_")[0][1:]
        a2.set_title(f"{float(hh):.0f} m · {'cara' if r.name.endswith('_si.png') else 'sin cara'}", fontsize=8.5,
                     fontweight="normal")
    fig.suptitle("Figura 4 · Orientación de la cabeza y ROIs enderezadas (giro + ×0.71 + ampliación)",
                 fontweight="bold")
    guardar(fig, "04_orientacion_roi.png")


# =================================================================== 5. proyección con inclinación
def proyeccion():
    titulo("5. PROYECCIÓN: error de suponer el dron nivelado frente a la actitud completa")
    filas = []
    fig, ax = plt.subplots(1, 3, figsize=(15, 4.4))
    for k, (pref, nombre) in enumerate([("20261129-163520", "Fase 1 · barrido"), ("20261129-165756", "Fase 2 · bajadas")]):
        f = pd.read_csv(LOGS / f"{pref}_seg_fotogramas.csv").sort_values("t")
        mm = pd.read_csv(LOGS / f"{pref}_seg_manchas.csv")
        c = mm[(mm.clase == "civil") & (mm.toca_borde == 0)].merge(f[["t", "e", "n", "z", "roll", "pitch", "yaw"]], on="t")
        # En estos dos vuelos el nodo proyectaba nivelado: se reproyecta igual en los dos sentidos para comparar.
        c["el"], c["nl"] = proyectar(c.u.values, c.v.values, c.e.values, c.n.values, c.z.values, 0 * c.z.values,
                                     0 * c.z.values, c.yaw.values)
        c["ea"], c["na"] = proyectar(c.u.values, c.v.values, c.e.values, c.n.values, c.z.values, c.roll.values,
                                     c.pitch.values, c.yaw.values)
        dl = np.linalg.norm(c[["el", "nl"]].values[:, None] - CEN0[None], axis=2)
        da = np.linalg.norm(c[["ea", "na"]].values[:, None] - CEN0[None], axis=2)
        c["id"], c["dl"], c["da"] = da.argmin(1), dl.min(1), da.min(1)
        ex, ey = c.el - CEN0[c.id, 0], c.nl - CEN0[c.id, 1]
        xb = np.cos(c.yaw) * ex + np.sin(c.yaw) * ey
        yb = -np.sin(c.yaw) * ex + np.cos(c.yaw) * ey
        xp, xr = c.z * np.tan(c.pitch), c.z * np.tan(c.roll)
        kp, bp = np.polyfit(xp, xb, 1)
        kr, br = np.polyfit(xr, yb, 1)
        rp, rr = np.corrcoef(xp, xb)[0, 1], np.corrcoef(xr, yb)[0, 1]
        # Coeficiente esperado: el error en un píxel fuera del eje es h·tanθ·(1 + tan²α), α el ángulo del píxel
        esperado = (1 + ((c.v - CY) / F) ** 2).mean()
        # Ajuste del «desfase»: error en E frente a la velocidad en E
        f["ve"] = np.gradient(f.e, f.t)
        cv = c.merge(f[["t", "ve"]], on="t")
        mov = cv[np.abs(cv.ve) > 0.5]
        k_v = np.polyfit(mov.ve, mov.el - CEN0[mov.id, 0], 1)[0]
        k_va = np.polyfit(mov.ve, mov.ea - CEN0[mov.id, 0], 1)[0]
        A = np.c_[cv.z * np.tan(cv.pitch), cv.ve, np.ones(len(cv))]
        coef = np.linalg.lstsq(A, cv.el - CEN0[cv.id, 0], rcond=None)[0]
        filas.append(dict(vuelo=nombre, detecciones=len(c), niv_medio=c.dl.mean(), niv_p95=c.dl.quantile(.95),
                          niv_max=c.dl.max(), act_medio=c.da.mean(), act_p95=c.da.quantile(.95), act_max=c.da.max(),
                          k_pitch=kp, r_pitch=rp, k_roll=kr, r_roll=rr, k_esperado=esperado,
                          dE_por_vE_nivelado=k_v, dE_por_vE_actitud=k_va,
                          multi_k_pitch=coef[0], multi_k_v=coef[1]))
        if k == 1:
            s = c.sample(min(6000, len(c)), random_state=0)
            ax[0].scatter(s.z * np.tan(s.pitch), (np.cos(s.yaw) * (s.el - CEN0[s.id, 0]) + np.sin(s.yaw) * (s.nl - CEN0[s.id, 1])),
                          s=4, alpha=.3, color=C[0], label="cabeceo: error delante/detrás")
            ax[0].scatter(s.z * np.tan(s.roll), -(-np.sin(s.yaw) * (s.el - CEN0[s.id, 0]) + np.cos(s.yaw) * (s.nl - CEN0[s.id, 1])),
                          s=4, alpha=.3, color=C[1], label="alabeo: error lateral (signo cambiado)")
            x = np.linspace(-1.5, 1.5, 10)
            ax[0].plot(x, kp * x + bp, color=TXT, lw=1.5, label=f"ajuste {kp:.2f}·h·tanθ (r = {rp:.2f})")
            ax[0].set(xlabel="h·tan(θ) (m)", ylabel="error de la proyección nivelada (m)",
                      title="El error nivelado es ≈ h·tanθ (vuelo de bajadas)")
            ax[0].legend(loc="upper left", markerscale=3)
        a = ax[1 + k]
        bins = np.linspace(0, 1.0, 101)
        a.hist(c.dl.clip(upper=1), bins=bins, histtype="step", color=C[7], lw=2,
               label=f"nivelado: media {c.dl.mean():.2f}, máx {c.dl.max():.2f} m")
        a.hist(c.da.clip(upper=1), bins=bins, histtype="step", color=C[0], lw=2,
               label=f"con actitud: media {c.da.mean():.2f}, máx {c.da.max():.2f} m")
        a.set_yscale("log")
        a.set(xlabel="distancia al centro real del civil (m; ≥ 1 m acumulado)", ylabel="detecciones (log)",
              title=f"{nombre}: error de posición")
        a.legend(loc="upper right")
    fig.suptitle("Figura 5 · Proyección píxel → (E, N): la inclinación explica el error", fontweight="bold")
    guardar(fig, "05_proyeccion_inclinacion.png")
    tab = pd.DataFrame(filas).set_index("vuelo")
    print(tab.round(3).T.to_string())
    RESUMEN["proy"] = tab

    f = pd.read_csv(LOGS / "20261129-165756_seg_fotogramas.csv")
    print(f"\nDesfase pose − imagen registrado (165756): mediana {f.desfase_pose_ms.median():.0f} ms, "
          f"p5–p95 {f.desfase_pose_ms.quantile(.05):.0f}…{f.desfase_pose_ms.quantile(.95):.0f} ms")
    RESUMEN["desfase"] = (f.desfase_pose_ms.median(), f.desfase_pose_ms.quantile(.05), f.desfase_pose_ms.quantile(.95))
    f0 = pd.read_csv(LOGS / "fase0_vuelo_telemetria.csv")
    f0["vh"] = np.hypot(f0.vx, f0.vy)
    t0 = np.degrees(np.hypot(f0.roll, f0.pitch))
    print(f"Fase 0 (HAL de Python): v horizontal máx {f0.vh.max():.2f} m/s; inclinación media {t0.mean():.2f}°, "
          f"máx {t0.max():.2f}°")


# =================================================================== 6. caras: offline
def caras_offline():
    titulo("6. DETECTORES DE CARAS · evaluación offline (logs/eval_caras, ROI enderezada frente a imagen entera)")
    c = pd.read_csv(LOGS / "eval_caras" / "caras.csv")
    r = pd.read_csv(LOGS / "eval_caras" / "referencia.csv")
    c["det"] = c.cascada.str.replace("haarcascade_frontalface_", "Haar ").str.replace(
        "lbpcascade_frontalface_improved", "LBP improved").str.replace("face_detection_yunet_2022mar", "YuNet")
    r["det"] = r.cascada.str.replace("haarcascade_frontalface_", "Haar ").str.replace(
        "lbpcascade_frontalface_improved", "LBP improved").str.replace("face_detection_yunet_2022mar", "YuNet")
    c["hb"] = pd.cut(c.altura, [0, 6, 9, 11, 13, 17, 25], labels=["5", "8", "10", "12", "15", "20"])
    tab = c.pivot_table(index="det", columns="hb", values="encontrada", aggfunc=["sum", "count"], observed=False)
    filas = []
    for det, g in c.groupby("det"):
        agua = g[g.neg_agua >= 0]
        rr = r[r.det == det]
        lo, hi = ic_binomial(int(g.encontrada.sum()), len(g))
        filas.append(dict(detector=det, ROIs=len(g), aciertos=int(g.encontrada.sum()), acierto=g.encontrada.mean(),
                          ic95=f"{lo * 100:.0f}–{hi * 100:.0f} %",
                          neg_piernas=f"{int(g.neg_piernas.sum())}/{len(g)}",
                          neg_agua=f"{int(agua.neg_agua.sum())}/{len(agua)}", ms_roi=g.ms.mean(),
                          entera_aciertos=f"{int(rr.aciertos.sum())}/{int(rr.caras_reales.sum())}",
                          entera_falsos=int(rr.falsos.sum()), err_cara_m=g.err_m[g.encontrada == 1].mean()))
    t = pd.DataFrame(filas).set_index("detector").sort_values("acierto", ascending=False)
    print(t.round(3).to_string())
    print("\nAciertos/ROIs por altura:")
    print((tab["sum"].astype(int).astype(str) + "/" + tab["count"].astype(int).astype(str)).to_string())
    print(f"(capturas de la Fase 0: {(c.conjunto == 'capturas').sum() // c.det.nunique()} ROIs; "
          f"barrido a 12 m: {(c.conjunto == 'capturas_barrido12').sum() // c.det.nunique()} ROIs por detector)")
    RESUMEN["offline"] = t
    return c, t, tab


# =================================================================== 7. caras: en vivo
def caras_vivo(c_off, t_off):
    titulo("7. DETECTORES DE CARAS · en vivo (vuelo de bajadas y giros 165756, verdad = cabezas del .world)")
    c = pd.read_csv(LOGS / "20261129-165756_seg_caras.csv")
    f = pd.read_csv(LOGS / "20261129-165756_seg_fotogramas.csv").sort_values("t")
    f["vh"] = np.hypot(np.gradient(f.e, f.t), np.gradient(f.n, f.t))
    c = c.merge(f[["t", "e", "n", "roll", "pitch", "vh"]], on="t")
    c["ea"], c["na"] = proyectar(c.u.values, c.v.values, c.e.values, c.n.values, c.z.values, c.roll.values,
                                 c.pitch.values, c.yaw.values)
    d = np.linalg.norm(c[["ea", "na"]].values[:, None] - CAB0[None], axis=2)
    c["dist"] = np.where(c.encontrada == 1, d.min(1), np.nan)
    c["ac"] = (c.encontrada == 1) & (c.dist < 0.5)
    c["falso"] = (c.encontrada == 1) & (c.dist >= 0.5)
    tram = [3, 4, 5, 6, 8, 10, 11, 12]
    c["tramo"] = c.z.apply(lambda h: next((t for t in tram if h < t + 0.5), 13))
    c["mov"] = c.vh > 0.3
    c["det"] = c.cascada.str.replace("haarcascade_frontalface_", "")
    # Votación 3 de 5: ventanas de 5 intentos seguidos de la misma mancha (id) y tramo
    def voto(g):
        a = g.sort_values("t").ac.values.astype(int)
        if len(a) < 5:
            return np.nan
        s = np.convolve(a, np.ones(5, int), "valid")
        return (s >= 3).mean()
    tab = c.groupby(["det", "tramo"]).agg(pruebas=("ac", "size"), acierto=("ac", "mean"), falsos=("falso", "sum"))
    q = c[~c.mov].groupby(["det", "tramo"]).ac.mean().rename("quieto")
    mv = c[c.mov].groupby(["det", "tramo"]).ac.agg(["mean", "size"]).rename(columns={"mean": "movimiento", "size": "n_mov"})
    v35 = c.groupby(["det", "tramo", "id"]).apply(voto).groupby(["det", "tramo"]).mean().rename("voto_3de5")
    tab = tab.join(q).join(mv).join(v35)
    print(f"{c.t.nunique()} fotogramas con civiles enteros, {len(c)} pruebas; falsos (> 0.5 m de una cabeza): "
          f"{int(c.falso.sum())}")
    print(tab.round(3).to_string())
    print("\nms por ROI en vivo:", c.groupby("det").ms.agg(["mean", "median", lambda s: s.quantile(.99)]).round(2).to_string())
    giro = c[c.tramo == 6].copy()
    giro["yaw_deg"] = (np.degrees(giro.yaw).round(-1) % 360).astype(int)
    print("A 6 m según el yaw del dron:", giro.groupby(["det", "yaw_deg"]).ac.agg(["mean", "size"]).round(3).to_string())
    RESUMEN["vivo"] = tab

    # Barrido con registro (172250, 12 m): las dos cascadas en movimiento
    c2 = pd.read_csv(LOGS / "20261129-172250_seg_caras.csv")
    d2 = np.linalg.norm(c2[["e_est", "n_est"]].values[:, None] - CAB0[None], axis=2).min(1)
    c2["ac"] = (c2.encontrada == 1) & (d2 < 0.5)
    print("\nBarrido con registro a 12 m (172250):", c2.groupby("cascada").ac.agg(["mean", "size"]).round(3).to_string())

    fig, ax = plt.subplots(1, 3, figsize=(15, 4.4))
    a = ax[0]
    orden = ["YuNet", "Haar alt2", "Haar default", "Haar alt_tree", "LBP improved"]
    off = c_off.groupby(["det", "hb"], observed=True).encontrada.mean().unstack(0) * 100
    hb = off.index.astype(float)
    for k, det in enumerate(orden):
        a.plot(hb, off[det], marker="o", ms=6, color=C[k], label=det)
    a.set(xlabel="altura (m)", ylabel="% de ROIs con la cara", ylim=(-4, 104),
          title="Offline: 33 civiles × 5 detectores (ROI enderezada)")
    a.legend(loc="lower left")
    a = ax[1]
    for k, (det, col) in enumerate([("default", C[2]), ("alt2", C[1])]):
        g = tab.loc[det]
        a.plot(g.index, g.quieto * 100, marker="o", color=col, label=f"{det} · quieto")
        a.plot(g.index, g.movimiento * 100, marker="s", ls="--", color=col, lw=1.4, label=f"{det} · en movimiento")
        a.plot(g.index, g.voto_3de5 * 100, marker="^", ls=":", color=col, lw=1.4, label=f"{det} · ventana 3 de 5")
    a.set(xlabel="altura (m)", ylabel="% de intentos con la cara (< 0.5 m)", ylim=(55, 101),
          title=f"En vivo: {len(c)} pruebas en la ROI (Haar)")
    a.legend(loc="lower left", ncol=2, fontsize=7.5)
    a = ax[2]
    tt = t_off.reindex(orden)
    y = np.arange(len(orden))
    a.barh(y, tt.ms_roi, color=[C[k] for k in range(len(orden))], height=.55)
    for yy, ms, ac in zip(y, tt.ms_roi, tt.acierto):
        a.text(ms + .05, yy, f"{ms:.2f} ms · {ac * 100:.0f} % ROIs", va="center", fontsize=8.5)
    a.set_yticks(y, orden)
    a.invert_yaxis()
    a.set(xlabel="ms por ROI (offline)", title="Coste por ROI y acierto global", xlim=(0, 5.6))
    fig.suptitle("Figura 6 · Reconocimiento facial: acierto según la altura, en movimiento y coste", fontweight="bold")
    guardar(fig, "06_caras_altura.png")


# =================================================================== 8. registro: repetición y sensibilidad
class Registro:
    def __init__(self, radio=1.5, k=3, n=5):
        self.radio, self.k, self.n = radio, k, n
        self.civ = []
        self.conf = 0

    def actualizar(self, obs, t):
        usado = [False] * len(self.civ)
        for (e, n, cara, h) in obs:
            mejor, dmin = None, self.radio
            for i, c in enumerate(self.civ):
                if usado[i]:
                    continue
                dd = math.hypot(c["e"] - e, c["n"] - n)
                if dd < dmin:
                    dmin, mejor = dd, i
            if mejor is None:
                self.civ.append(dict(e=e, n=n, obs=0, caras=0, ult=[], conf=False, t=None, h=None))
                usado.append(False)
                mejor = len(self.civ) - 1
            c = self.civ[mejor]
            usado[mejor] = True
            c["obs"] += 1
            if cara:
                c["caras"] += 1
                c["e"] += (e - c["e"]) / c["caras"]
                c["n"] += (n - c["n"]) / c["caras"]
            elif c["caras"] == 0:
                c["e"] += (e - c["e"]) / c["obs"]
                c["n"] += (n - c["n"]) / c["obs"]
            c["ult"] = (c["ult"] + [cara])[-self.n:]
            if not c["conf"] and sum(c["ult"]) >= self.k:
                c["conf"], c["t"], c["h"] = True, t, h
                self.conf += 1


def registro():
    titulo("8. REGISTRO: repetición del barrido 172250 en Python y sensibilidad a radio y k de N")
    pref = "20261129-172250"
    c = pd.read_csv(LOGS / f"{pref}_seg_caras.csv")
    c = c[c.cascada == "haarcascade_frontalface_default"]
    mm = pd.read_csv(LOGS / f"{pref}_seg_manchas.csv")[["t", "id", "e_cab_est", "n_cab_est"]]
    c = c.merge(mm, on=["t", "id"], how="left")
    c["oe"] = np.where(c.encontrada == 1, c.e_est, c.e_cab_est)
    c["on"] = np.where(c.encontrada == 1, c.n_est, c.n_cab_est)
    grupos = [(t, list(zip(g.oe, g.on, g.encontrada == 1, g.z))) for t, g in c.groupby("t", sort=True)]
    real = pd.read_csv(LOGS / f"{pref}_seg_civiles.csv")

    def correr(radio, k, n, cascada_obs=None):
        R = Registro(radio, k, n)
        for t, obs in (cascada_obs or grupos):
            R.actualizar(obs, t)
        conf = [x for x in R.civ if x["conf"]]
        if not conf:
            return dict(pistas=len(R.civ), confirmados=0, distintos=0, err=np.nan, t_ultimo=np.nan)
        P = np.array([[x["e"], x["n"]] for x in conf])
        dd = np.linalg.norm(P[:, None] - CAB0[None], axis=2)
        return dict(pistas=len(R.civ), confirmados=len(conf), distintos=len(set(dd.argmin(1))),
                    err=dd.min(1).mean(), t_ultimo=max(x["t"] for x in conf), R=R)
    base = correr(1.5, 3, 5)
    R = base.pop("R")
    conf = sorted([x for x in R.civ if x["conf"]], key=lambda x: x["t"])
    print("Repetición (radio 1.5 m, 3 de 5) frente al CSV del nodo:")
    for x, (_, y) in zip(conf, real.iterrows()):
        print(f"  Python E {x['e']:.3f} N {x['n']:.3f} t {x['t']:.2f} obs {x['obs']} caras {x['caras']}  |  nodo E {y.e:.3f} "
              f"N {y.n:.3f} t {y.t_confirmacion:.2f} obs {y.observaciones} caras {y.caras}")
    sens = []
    for radio in [0.5, 1.0, 1.5, 2.0, 3.0, 5.0]:
        for k, n in [(1, 1), (2, 5), (3, 5), (4, 5), (5, 5), (3, 10)]:
            r = correr(radio, k, n)
            r.pop("R", None)
            sens.append(dict(vuelo="172250", proyeccion="actitud", radio=radio, voto=f"{k} de {n}", **r))
    # Prueba de esfuerzo: vuelo de bajadas y giros (165756), con la proyección nivelada (la de entonces) y con actitud
    pref2 = "20261129-165756"
    c2 = pd.read_csv(LOGS / f"{pref2}_seg_caras.csv")
    c2 = c2[c2.cascada == "haarcascade_frontalface_default"]
    f2 = pd.read_csv(LOGS / f"{pref2}_seg_fotogramas.csv")[["t", "e", "n", "roll", "pitch"]]
    m2 = pd.read_csv(LOGS / f"{pref2}_seg_manchas.csv")[["t", "id", "u_cab", "v_cab"]]
    c2 = c2.merge(f2, on="t").merge(m2, on=["t", "id"], how="left")
    uu = np.where(c2.encontrada == 1, c2.u, c2.u_cab)
    vv = np.where(c2.encontrada == 1, c2.v, c2.v_cab)
    obs2 = {}
    for modo in ["nivelado", "actitud"]:
        k_ = 0.0 if modo == "nivelado" else 1.0
        oe, on = proyectar(uu, vv, c2.e.values, c2.n.values, c2.z.values, k_ * c2.roll.values, k_ * c2.pitch.values,
                           c2.yaw.values)
        cc = c2.assign(oe=oe, on=on)
        obs2[modo] = [(t, list(zip(g.oe, g.on, g.encontrada == 1, g.z))) for t, g in cc.groupby("t", sort=True)]
        for radio in [0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.0, 5.0]:
            for k, n in [(1, 1), (3, 5), (5, 5)]:
                r = correr(radio, k, n, obs2[modo])
                r.pop("R", None)
                sens.append(dict(vuelo="165756", proyeccion=modo, radio=radio, voto=f"{k} de {n}", **r))
    s = pd.DataFrame(sens)
    s.loc[s.vuelo == "172250", "t_ultimo"] -= 35.0  # despegue de ese vuelo en t ≈ 35 s (PLAN §12)
    s["duplicados"] = s.confirmados - s.distintos
    print("\nSensibilidad (172250: t_ultimo desde el despegue; 165756: t de simulación):")
    with pd.option_context("display.width", 200):
        print(s.round(2).to_string(index=False))
    RESUMEN["registro_sens"] = s

    fig, ax = plt.subplots(1, 2, figsize=(13, 4.4))
    a = ax[0]
    for k, (modo, voto) in enumerate([("nivelado", "1 de 1"), ("nivelado", "3 de 5"), ("actitud", "1 de 1"),
                                      ("actitud", "3 de 5")]):
        g = s[(s.vuelo == "165756") & (s.proyeccion == modo) & (s.voto == voto)]
        col = C[7] if modo == "nivelado" else C[0]
        ls = "-" if voto == "1 de 1" else "--"
        a.plot(g.radio, g.pistas, marker="o", ls=ls, color=col, label=f"pistas · {modo} · {voto}")
        a.plot(g.radio, g.confirmados, marker="s", ls=ls, lw=1, color=col, alpha=.6,
               label=f"confirmados · {modo} · {voto}")
    a.axhline(6, color=GRIS, lw=1)
    a.axvline(1.5, color=GRIS, ls=":", lw=1)
    a.set_yscale("log")
    a.set(xlabel="radio de asociación (m)", ylabel="número (log)",
          title="Vuelo de bajadas y giros: pistas abiertas frente al radio")
    a.legend(fontsize=7, ncol=2, loc="upper right")
    g = s[(s.vuelo == "172250") & (s.radio == 1.5)]
    ax[1].bar(g.voto, g.t_ultimo, color=C[0], width=.6)
    for x, y, n in zip(g.voto, g.t_ultimo, g.confirmados):
        ax[1].text(x, y + 2, f"{n} conf.", ha="center", fontsize=8.5)
    ax[1].set(xlabel="regla de votación (radio 1.5 m)", ylabel="último confirmado (s desde el despegue)",
              title="Barrido a 12 m: la votación apenas retrasa (±0.3 s)", ylim=(0, 185))
    fig.suptitle("Figura 7 · Registro sin repetir: sensibilidad al radio y a la votación (Haar del ejercicio)",
                 fontweight="bold")
    guardar(fig, "07_registro_sensibilidad.png")


# =================================================================== 9. misiones: carga y tabla
def misiones():
    titulo("9. MISIONES COMPLETAS (Fases 4 y 5): métricas recalculadas desde la telemetría")
    prefs = sorted(p.name[:-len("_mision.csv")] for p in LOGS.glob("*_mision.csv"))
    D, filas = {}, []
    for p in prefs:
        if p == "20261129-173902_mision_v2.5":
            print(f"  {p}: descartada para tiempos (sello de pared con 6 cifras: todos los t valen 1.79597e9)")
            continue
        d = cargar_mision(p)
        D[p] = d
        filas.append(metricas(d))
    df = pd.DataFrame(filas).set_index("mision")
    tandas = df[df.index.str.contains("_t_")].copy()
    g = tandas.groupby("config")
    res = pd.DataFrame({
        "n": g.size(), "6de6": g.apply(lambda x: int((x.distintos == 6).sum())),
        "civiles": g.distintos.mean(), "duplicados": g.duplicados.sum(),
        "duracion": g.duracion_s.mean(), "dur_min": g.duracion_s.min(), "dur_max": g.duracion_s.max(),
        "busqueda": g.t_BUSQUEDA.mean(), "aprox": g.t_APROXIMACION.mean(),
        "primer": g.primer_conf_s.mean(), "ultimo": g.ultimo_conf_s.mean(),
        "dist_m": g.distancia_m.mean(), "dist_busq_m": g.dist_busqueda_m.mean(),
        "v_media": g.v_media_busq.mean(), "tilt_medio": g.tilt_medio_busq.mean(), "tilt_max": g.tilt_max.max(),
        "z_max": g.z_max.max(), "cobertura": g.cobertura.mean(), "cob_nodo": g.cobertura_registrada.mean(),
        "h_conf": g.h_conf_media.mean(), "err_medio": g.err_medio_m.mean(), "err_max": g.err_max_m.max(),
        "pistas_max": g.pistas.max(), "pistas_final": g.pistas_final.max(), "aterrizaje_max": g.aterrizaje_m.max(),
    }).sort_values("duracion")
    with pd.option_context("display.width", 250, "display.max_columns", 40):
        print(res.round(2).to_string())
    print(f"\nTodas las tandas: {len(tandas)} misiones; duplicados {int(tandas.duplicados.sum())}; aterrizaje máx "
          f"{tandas.aterrizaje_m.max():.3f} m; pistas sin confirmar al aterrizar: máx {int(tandas.pistas_final.max())}; "
          f"abiertas a la vez durante la misión: máx {int(tandas.pistas.max())}")
    # Comparación con el resumen guardado
    ts = LOGS / "tandas_resumen.csv"
    if ts.exists():
        t = pd.read_csv(ts).set_index("mision")
        comun = t.index.intersection(tandas.index)
        dif = (t.loc[comun, "duracion_s"] - tandas.loc[comun, "duracion_s"]).abs().max()
        print(f"Coherencia con logs/tandas_resumen.csv ({len(comun)} misiones): |Δ duración| máx {dif:.3f} s")
    # Intervalos de fiabilidad
    print("\nFiabilidad (misiones 6/6) con intervalo de Clopper-Pearson al 95 %:")
    for cfg, x in res.iterrows():
        lo, hi = ic_binomial(int(x["6de6"]), int(x.n))
        print(f"  {cfg:28s} {int(x['6de6'])}/{int(x.n)}  IC95 {lo * 100:4.0f}–{hi * 100:3.0f} %   "
              f"civiles {x.civiles:.2f}   duración {x.duracion:6.1f} s (rango {x.dur_min:.1f}–{x.dur_max:.1f})")
    zz = tandas[tandas.estrategia == "zigzag"]
    lo, hi = ic_binomial(int((zz.distintos == 6).sum()), len(zz))
    print(f"  zigzag (todas las cascadas y civiles movidos): {(zz.distintos == 6).sum()}/{len(zz)}, IC95 {lo * 100:.0f}–{hi * 100:.0f} %")
    civ_tot = tandas.distintos.sum()
    print(f"  civiles confirmados en todas las tandas: {civ_tot} de {6 * len(tandas)}")
    RESUMEN.update(tandas=tandas, res=res, df=df, zz_ic=(lo, hi, (zz.distintos == 6).sum(), len(zz)))
    return D, df, res


# =================================================================== 10. trayectorias por estrategia
def _mapa(a, d, color, titulo_, plan=None, mostrar_cob=False):
    m, civ = d["m"], d["civ"]
    vuelo = m[(m.t >= d["t0"]) & (m.estado != "FIN")]
    cab = cabezas(d["mundo"])
    if mostrar_cob:
        k = 20
        g = (np.arange(k) + 0.5) * 2
        visto = np.isfinite(d["primera_vista"]).reshape(k, k)
        a.imshow(np.where(visto.T, 1.0, np.nan), extent=(PISTA[0] - 20, PISTA[0] + 20, PISTA[1] - 20, PISTA[1] + 20),
                 origin="lower", cmap=mcolors.ListedColormap(["#dbeafe"]), alpha=1, zorder=0)
        a.imshow(np.where(~visto.T, 1.0, np.nan), extent=(PISTA[0] - 20, PISTA[0] + 20, PISTA[1] - 20, PISTA[1] + 20),
                 origin="lower", cmap=mcolors.ListedColormap(["#fde2e2"]), alpha=1, zorder=0)
    a.add_patch(plt.Rectangle((PISTA[0] - 20, PISTA[1] - 20), 40, 40, fill=False, ec=GRIS, ls="--", lw=1))
    if plan is not None:
        a.plot(plan[:, 0], plan[:, 1], color=GRIS, lw=1, ls=":", zorder=1)
    sc = a.scatter(vuelo.e, vuelo.n, c=vuelo.z, s=2, cmap="viridis", vmin=0, vmax=20, zorder=2)
    a.scatter(cab[:, 0], cab[:, 1], marker="x", s=55, color=TXT, zorder=4, label="cabeza real (.world)")
    if len(civ):
        a.scatter(civ.e, civ.n, s=70, facecolor="none", edgecolor=color, lw=2, zorder=5, label="civil confirmado")
        for _, c in civ.iterrows():
            a.annotate(f"{c.t_confirmacion - d['t0']:.0f}s", (c.e, c.n), xytext=(4, 4), textcoords="offset points",
                       fontsize=7, color=TXT2)
    a.scatter([0], [0], marker="s", color=C[5], s=40, zorder=4)
    a.scatter(*PISTA, marker="*", color=C[0], s=110, zorder=4)
    a.set(aspect="equal", xlim=(-4, 76), ylim=(-58, 6), title=titulo_)
    a.set_xlabel("Este (m)", fontsize=8.5)
    a.set_ylabel("Norte (m)", fontsize=8.5)
    a.tick_params(labelsize=7.5)
    return sc


def trayectorias(D, df):
    titulo("10. TRAYECTORIAS Y PATRONES TEÓRICOS")
    ce, cn = PISTA
    z, paso, k = zigzag(ce, cn, LADO, H_BUSQ)
    ec, s = espiral_cuadrada(ce, cn, LADO, H_BUSQ)
    se = sector(ce, cn, LADO / 2)
    pl = {"zigzag": z, "espiral_cuadrada": ec, "sector": se, "ascenso": np.array([[ce, cn], [ce, cn]])}
    print(f"Zigzag: {k} calles separadas {paso:.2f} m (huella {huella(H_BUSQ)[0]:.2f} × {huella(H_BUSQ)[1]:.2f} m); "
          f"longitud del patrón {longitud(z):.0f} m")
    print(f"Espiral cuadrada: tramo base s = {s:.2f} m, {len(ec) - 1} tramos, longitud {longitud(ec):.0f} m")
    print(f"Sector: 6 pétalos de radio 20 m, longitud {longitud(se):.0f} m")
    # Arquímedes desde el primer contacto real de la tanda
    d = D[[p for p in D if "_t_arquimedes_yunet_1" in p][0]]
    c0 = d["civ"].sort_values("t_confirmacion").iloc[0] if len(d["civ"]) else None
    ar = arquimedes(c0.e, c0.n, H_BUSQ, 20.0, 16.0)
    vueltas = ar[-1, 3] / (2 * math.pi)
    print(f"Arquímedes (centro en el primer civil, 12→20 m, r_max 16 m): {vueltas:.2f} vueltas, longitud "
          f"{longitud(ar):.0f} m; paso b(12 m) = {(1 - SOLAPE) * min(huella(12)) / (2 * math.pi):.3f} m/rad, "
          f"b(20 m) = {(1 - SOLAPE) * min(huella(20)) / (2 * math.pi):.3f} m/rad")
    pl["arquimedes"] = ar[:, :2]
    # Ascenso: qué ve desde 20 m sobre la pista
    hz = huella(20.0)
    for i, (x, y) in enumerate(CAB0):
        print(f"  ascenso a 20 m: civil {i + 1} a ΔE {x - ce:+.1f}, ΔN {y - cn:+.1f} m de la pista "
              f"(semihuella {hz[1] / 2:.1f} m en E × {hz[0] / 2:.1f} m en N con yaw 0) → "
              f"{'dentro' if abs(x - ce) < hz[1] / 2 and abs(y - cn) < hz[0] / 2 else 'FUERA'}")
    tab = []
    for est, L in [("zigzag", longitud(z)), ("espiral_cuadrada", longitud(ec)), ("sector", longitud(se)),
                   ("arquimedes", longitud(ar)), ("ascenso", 0.0)]:
        x = df[(df.config == f"{est}_yunet")]
        tab.append(dict(estrategia=est, patron_m=L, recorrido_busqueda_m=x.dist_busqueda_m.mean(),
                        recorrido_total_m=x.distancia_m.mean(), t_busqueda=x.t_BUSQUEDA.mean(),
                        v_media=x.v_media_busq.mean(), L_sobre_v5=L / 5.0))
    print(pd.DataFrame(tab).round(1).to_string(index=False))
    RESUMEN["patrones"] = pd.DataFrame(tab)

    fig, ax = plt.subplots(2, 3, figsize=(17, 10.5))
    fig.subplots_adjust(right=0.9, wspace=0.22, hspace=0.25)
    cfgs = ["zigzag_yunet", "arquimedes_yunet", "espiral_cuadrada_yunet", "sector_yunet", "ascenso_yunet",
            "arquimedes_cob_yunet"]
    for a, cfg in zip(ax.ravel(), cfgs):
        p = [q for q in D if q.endswith(f"_t_{cfg}_1")][0]
        dd = D[p]
        r = df.loc[p]
        est = dd["params"].get("estrategia", "zigzag")
        lab, col = ESTRATEGIAS[cfg]
        sc = _mapa(a, dd, col, f"{lab}: {r.distintos:.0f}/6 en {r.duracion_s:.0f} s · cob. {r.cobertura * 100:.0f} %",
                   plan=pl.get(est), mostrar_cob=True)
    ax[0, 0].legend(loc="upper right", fontsize=7.5)
    cb = fig.colorbar(sc, cax=fig.add_axes([0.92, 0.3, 0.012, 0.4]))
    cb.set_label("altura z (m)")
    fig.suptitle("Figura 8 · Trayectorias por estrategia (civiles del .world, YuNet, 5 m/s)\nfondo azul: celdas vistas · "
                 "rojo: sin ver · punteado: patrón teórico · etiqueta: segundo de la confirmación", fontweight="bold", y=0.97)
    guardar(fig, "08_trayectorias_estrategias.png")


# =================================================================== 11. tiempos por estado y descubrimiento
def tiempos(D, df, res):
    titulo("11. TIEMPOS POR ESTADO Y CURVAS DE DESCUBRIMIENTO")
    orden = ["ascenso_yunet", "arquimedes_yunet", "zigzag_yunet", "zigzag_alt2", "zigzag_default",
             "mov_zigzag_yunet", "mov_arquimedes_yunet", "arquimedes_cob_yunet", "mov_arquimedes_cob_yunet",
             "espiral_cuadrada_yunet", "sector_yunet"]
    t = df[df.index.str.contains("_t_")].groupby("config")[[f"t_{e}" for e in ESTADOS]].mean().reindex(orden)
    print(t.round(1).to_string())
    fig, ax = plt.subplots(1, 3, figsize=(17, 5.2), gridspec_kw={"width_ratios": [1.25, 1, 1]})
    a = ax[0]
    y = np.arange(len(orden))
    izq = np.zeros(len(orden))
    for est in ESTADOS:
        a.barh(y, t[f"t_{est}"], left=izq, color=COL_EST[est], height=.62, label=est.lower().replace("_", " "),
               edgecolor="white", lw=1.5)
        izq += t[f"t_{est}"].values
    for yy, cfg in zip(y, orden):
        r = res.loc[cfg]
        a.scatter(r.primer, yy, marker="|", s=160, color=TXT, zorder=5)
        a.scatter(r.ultimo, yy, marker="D", s=26, color=TXT, zorder=5)
        a.text(izq[yy] + 2, yy, f"{r.civiles:.1f}/6", va="center", fontsize=8)
    a.set_yticks(y, [ESTRATEGIAS[c][0] for c in orden], fontsize=8.5)
    a.invert_yaxis()
    a.set(xlabel="tiempo desde el despegue (s); | primer civil, ◆ último civil (media)",
          title="Tiempo por estado (media de cada tanda)")
    a.legend(loc="upper center", bbox_to_anchor=(0.45, -0.13), fontsize=7.5, ncol=4)

    # Curvas de descubrimiento: confirmados frente al tiempo
    a = ax[1]
    for cfg in ["zigzag_yunet", "arquimedes_yunet", "espiral_cuadrada_yunet", "sector_yunet", "ascenso_yunet",
                "arquimedes_cob_yunet"]:
        lab, col = ESTRATEGIAS[cfg]
        for i, p in enumerate([q for q in D if re.search(rf"_t_{cfg}_\d$", q)]):
            m = D[p]["m"]
            m = m[m.t >= D[p]["t0"]]
            tt = m.t - D[p]["t0"]
            a.step(tt, m.confirmados, where="post", color=col, lw=1.8, alpha=.85, label=lab if i == 0 else None)
    a.set(xlabel="tiempo desde el despegue (s)", ylabel="civiles confirmados", ylim=(-.2, 6.4),
          title="Curvas de descubrimiento (3 misiones por estrategia)")
    a.legend(loc="lower right", fontsize=7.5)
    # Cobertura frente al tiempo
    a = ax[2]
    for cfg in ["zigzag_yunet", "arquimedes_yunet", "espiral_cuadrada_yunet", "sector_yunet", "ascenso_yunet",
                "arquimedes_cob_yunet"]:
        lab, col = ESTRATEGIAS[cfg]
        p = [q for q in D if q.endswith(f"_t_{cfg}_1")][0]
        pv = np.sort(D[p]["primera_vista"][np.isfinite(D[p]["primera_vista"])]) - D[p]["t0"]
        a.step(np.r_[0, pv], np.r_[0, np.arange(1, len(pv) + 1)] / 400 * 100, where="post", color=col, label=lab)
    a.set(xlabel="tiempo desde el despegue (s)", ylabel="% del cuadrado de 40 × 40 m visto",
          title="Cobertura (réplica de MapaCobertura)", ylim=(0, 102))
    a.legend(loc="lower right", fontsize=7.5)
    fig.suptitle("Figura 9 · Cómo gasta el tiempo cada estrategia", fontweight="bold")
    guardar(fig, "09_tiempos_descubrimiento.png")


# =================================================================== 12. civiles movidos
def movidos(D, df):
    titulo("12. CIVILES MOVIDOS AL AZAR (semillas 100–102): comparación emparejada")
    fig, ax = plt.subplots(3, 3, figsize=(15, 14))
    cfgs = ["mov_zigzag_yunet", "mov_arquimedes_yunet", "mov_arquimedes_cob_yunet"]
    for j, cfg in enumerate(cfgs):
        for i in range(3):
            p = [q for q in D if q.endswith(f"_t_{cfg}_{i + 1}")][0]
            r = df.loc[p]
            lab, col = ESTRATEGIAS[cfg]
            _mapa(ax[i, j], D[p], col, f"{lab} · semilla {100 + i}\n{r.distintos:.0f}/6 en {r.duracion_s:.0f} s, "
                  f"cobertura {r.cobertura * 100:.0f} %", mostrar_cob=True)
            # Civiles perdidos: rodeados en rojo
            cab = cabezas(D[p]["mundo"])
            if len(D[p]["civ"]):
                dd = np.linalg.norm(cab[:, None] - D[p]["civ"][["e", "n"]].values[None], axis=2).min(1)
            else:
                dd = np.full(len(cab), 99)
            perd = cab[dd > 1.5]
            ax[i, j].scatter(perd[:, 0], perd[:, 1], s=200, facecolor="none", edgecolor=C[7], lw=2.2, zorder=6,
                             label="civil perdido")
            # ¿Entró alguna vez el civil perdido en la imagen? min sobre la misión de max(|x_b|/(alto/2), |y_b|/(ancho/2))
            m = D[p]["m"]
            mv = m[m.estado.isin(["TRANSITO", "BUSQUEDA"]) & (m.z > 3)]
            for (x, y) in perd:
                de, dn = x - mv.e.values, y - mv.n.values
                xb = np.cos(mv.yaw.values) * de + np.sin(mv.yaw.values) * dn
                yb = -np.sin(mv.yaw.values) * de + np.cos(mv.yaw.values) * dn
                q = np.maximum(np.abs(xb) / (H_PX * mv.z.values / F / 2), np.abs(yb) / (W_PX * mv.z.values / F / 2))
                k_ = q.argmin()
                print(f"  {p.split('_t_')[1]}: civil perdido en ({x:.1f}, {y:.1f}); lo más cerca que estuvo de la imagen: "
                      f"{q[k_]:.2f} semihuellas (1 = borde) a z = {mv.z.values[k_]:.1f} m, "
                      f"{math.hypot(de[k_], dn[k_]):.1f} m en horizontal")
    ax[0, 0].legend(loc="upper right", fontsize=7.5)
    fig.suptitle("Figura 10 · Civiles movidos al azar (mismas semillas en cada columna): la espiral alrededor del primer "
                 "contacto\nno pasa por encima de los civiles lejanos; completar la cobertura los recupera", fontweight="bold", y=0.95)
    guardar(fig, "10_civiles_movidos.png")
    x = df[df.config.str.startswith("mov_")][["config", "distintos", "duracion_s", "cobertura", "ultimo_conf_s",
                                                "t_BUSQUEDA", "z_max"]]
    print(x.round(2).to_string())


# =================================================================== 13. velocidad y control (Fase 4)
def velocidad(D, df):
    titulo("13. BARRIDO DE VELOCIDADES Y PERFIL DE FRENADO (Fase 4)")
    f4 = ["20261129-174258_mision_v2.5", "20261129-174557_mision_v4.0", "20261129-174807_mision_v5.0",
          "20261129-175205_mision_v4.0_corr", "20261129-175432_mision_v5.0_corr", "20261129-175736_mision_v4.0_fren",
          "20261129-180006_mision_v5.0_fren"]
    filas = []
    for p in f4:
        d, r = D[p], df.loc[p]
        m = d["m"]
        bp = m[(m.estado == "BUSQUEDA") & (m.ref_tipo == 1)]
        calle = np.abs(bp.ref_e - bp.e) > np.abs(bp.ref_n - bp.n)
        desv = np.abs(bp.n - bp.ref_n)[calle]
        cab = cabezas(d["mundo"])
        perd = []
        if len(d["civ"]):
            dd = np.linalg.norm(cab[:, None] - d["civ"][["e", "n"]].values[None], axis=2).min(1)
            perd = [i + 1 for i in np.flatnonzero(dd > 1.5)]
        filas.append(dict(mision=p.split("_", 1)[1], duracion=r.duracion_s, busqueda=r.t_BUSQUEDA,
                          v_media=r.v_media_busq, v_p99=m.vh.quantile(.99), tilt_medio=r.tilt_medio_busq, tilt_max=r.tilt_max,
                          desvio_p95=desv.quantile(.95), desvio_max=desv.max(), civiles=r.distintos,
                          perdidos=perd, aprox=r.t_APROXIMACION, ultimo=r.get("ultimo_conf_s", np.nan),
                          err_medio=r.err_medio_m, aterrizaje=r.aterrizaje_m))
    t = pd.DataFrame(filas).set_index("mision")
    print(t.round(2).to_string())
    RESUMEN["fase4"] = t

    # Modelo de inclinación: g·tanθ frente a la aceleración y la velocidad (misión a 5 m/s con frenado)
    m = D["20261129-180006_mision_v5.0_fren"]["m"]
    s = m[m.estado.isin(["BUSQUEDA", "TRANSITO"])].copy()
    for ax_ in ["e", "n"]:
        s["v" + ax_] = pd.Series(np.gradient(s[ax_].values, s.t.values)).rolling(5, center=True, min_periods=1).mean().values
        s["a" + ax_] = pd.Series(np.gradient(s["v" + ax_].values, s.t.values)).rolling(5, center=True, min_periods=1).mean().values
    A = np.c_[s.an, s.vn]
    co = np.linalg.lstsq(A, -9.81 * np.tan(s.roll), rcond=None)[0]
    rr = np.corrcoef(A @ co, -9.81 * np.tan(s.roll))[0, 1]
    A2 = np.c_[s.ae, s.ve]
    co2 = np.linalg.lstsq(A2, 9.81 * np.tan(s.pitch), rcond=None)[0]
    rr2 = np.corrcoef(A2 @ co2, 9.81 * np.tan(s.pitch))[0, 1]
    print(f"\nInclinación (misión 5 m/s + frenado): −g·tan(roll) ≈ {co[0]:.2f}·a_N + {co[1]:.3f}·v_N (r = {rr:.2f}); "
          f"g·tan(pitch) ≈ {co2[0]:.2f}·a_E + {co2[1]:.3f}·v_E (r = {rr2:.2f})")
    RESUMEN["tilt_modelo"] = (co, rr, co2, rr2)

    fig, ax = plt.subplots(1, 3, figsize=(16, 4.6))
    # (a) desvío de la calle a lo largo del tiempo de búsqueda
    for p, col, lab in [("20261129-174258_mision_v2.5", C[2], "2.5 m/s"), ("20261129-175432_mision_v5.0_corr", C[7], "5 m/s (variante corr)"),
                        ("20261129-180006_mision_v5.0_fren", C[0], "5 m/s + frenado")]:
        m = D[p]["m"]
        bp = m[(m.estado == "BUSQUEDA") & (m.ref_tipo == 1)]
        calle = np.abs(bp.ref_e - bp.e) > np.abs(bp.ref_n - bp.n)
        tt = bp.t - bp.t.iloc[0]
        ax[0].plot(tt[calle], (bp.n - bp.ref_n)[calle], ".", ms=2, color=col, label=lab)
    ax[0].axhspan(-0.73, 0.73, color=C[0], alpha=.08)
    ax[0].set(xlabel="tiempo en búsqueda (s)", ylabel="N − N de la calle (m)",
              title="Desvío transversal en las calles Este-Oeste")
    ax[0].legend(loc="lower right", markerscale=5)
    # (b) velocidad frente a la distancia al punto de paso, con la envolvente √(2ad) + 0.3
    dgrid = np.linspace(0, 25, 200)
    for p, col, lab in [("20261129-175432_mision_v5.0_corr", C[7], "5 m/s sin frenado (corr)"),
                        ("20261129-180006_mision_v5.0_fren", C[0], "5 m/s con frenado")]:
        m = D[p]["m"]
        b = m[(m.estado == "BUSQUEDA") & (m.ref_tipo == 1)]
        dist = np.hypot(b.ref_e - b.e, b.ref_n - b.n)
        ax[1].scatter(dist, b.vh, s=3, alpha=.4, color=col, label=lab)
    ax[1].plot(dgrid, np.minimum(5, np.sqrt(2 * A_FRENADO * dgrid) + 0.3), color=TXT, lw=1.6,
               label="límite min(5, √(2·0.8·d) + 0.3)")
    ax[1].plot(dgrid, np.sqrt(2 * 1.0 * dgrid), color=TXT2, lw=1, ls="--", label="frenada a 1 m/s²: v = √(2·1·d)")
    ax[1].set(xlabel="distancia al punto de paso d (m)", ylabel="velocidad horizontal (m/s)", xlim=(0, 25), ylim=(0, 5.6),
              title="Perfil de frenado")
    ax[1].legend(loc="lower right", markerscale=4)
    # (c) tiempo de misión y velocidad media frente a la consigna
    a = ax[2]
    xs = [("2.5", "v2.5"), ("4", "v4.0"), ("5", "v5.0"), ("4 corr", "v4.0_corr"), ("5 corr", "v5.0_corr"),
          ("4 fren", "v4.0_fren"), ("5 fren", "v5.0_fren")]
    for k, (lab, key) in enumerate(xs):
        r = t.loc[f"mision_{key}"]
        col = C[7] if r.civiles < 6 else C[0]
        a.bar(k, r.duracion, color=col, width=.65)
        a.text(k, r.duracion + 3, f"{r.civiles:.0f}/6\n{r.desvio_max:.1f} m", ha="center", fontsize=8)
    a.set_xticks(range(len(xs)), [x[0] for x in xs], fontsize=8.5)
    a.set(xlabel="consigna de búsqueda (m/s) y variante", ylabel="duración despegue → posado (s)", ylim=(0, 200),
          title="Duración, civiles y desvío máximo (rojo: < 6/6)")
    fig.suptitle("Figura 11 · Velocidad y control: la inercia saca al dron de la calle; el perfil de frenado lo corrige",
                 fontweight="bold")
    guardar(fig, "11_velocidad_frenado.png")


# =================================================================== 14. Arquímedes: curvatura y ascenso
def espiral(D):
    titulo("14. ESPIRAL DE ARQUÍMEDES: límite de curvatura v ≤ √(a·r) y ascenso")
    fig, ax = plt.subplots(1, 3, figsize=(16, 4.5))
    for i, p in enumerate([q for q in D if re.search(r"_t_arquimedes_yunet_\d$", q)]):
        d = D[p]
        m = d["m"]
        civ = d["civ"].sort_values("t_confirmacion")
        # La espiral empieza en el primer contacto: el registro abre una pista (columna pistas) y el patrón cambia
        b = m[m.estado == "BUSQUEDA"]
        t_ini = b[(b.pistas + b.confirmados) > 0].t.min()
        e0 = b[b.t >= t_ini]
        # centro: el primer civil registrado (aproximación con el primer confirmado)
        c0 = civ.iloc[0]
        r = np.hypot(e0.e - c0.e, e0.n - c0.n)
        sel = e0.z > 12.3
        ax[0].scatter(r[sel], e0.vh[sel], s=3, alpha=.5, color=C[i], label=f"misión {i + 1}")
        ax[1].plot(r, e0.z, ".", ms=2, color=C[i])
        if i == 0:
            print(f"  {p}: espiral desde t = {t_ini - d['t0']:.1f} s; z máx {m.z.max():.1f} m; v media en espiral "
                  f"{e0.vh[sel].mean():.2f} m/s; tiempo en búsqueda tras el contacto {e0.dt.sum():.1f} s")
            # Altura a la que se vio cada civil
            print("   altura de confirmación:", ", ".join(f"{h:.1f}" for h in civ.altura_confirmacion))
    rr = np.linspace(0, 20, 200)
    ax[0].plot(rr, np.minimum(5, np.sqrt(A_LATERAL * np.maximum(1.5, rr))), color=TXT, lw=1.6, label="min(5, √(0.8·r))")
    ax[0].set(xlabel="radio respecto al centro de la espiral r (m)", ylabel="velocidad horizontal (m/s)",
              title="Velocidad en la espiral y límite de curvatura")
    ax[0].legend(loc="lower right", markerscale=4)
    ax[1].plot(rr, 12 + 8 * np.minimum(1, rr / 16), color=TXT, lw=1.6, label="consigna h(r) = 12 + 8·min(1, r/16)")
    ax[1].set(xlabel="radio r (m)", ylabel="altura z (m)", title="Ascenso con el radio")
    ax[1].legend(loc="upper left")
    h = np.linspace(12, 20, 50)
    ax[2].plot(h, (1 - SOLAPE) * np.minimum(*huella(h)) / (2 * np.pi), color=C[1], label="b(h) = 0.8·alto_huella(h)/2π")
    ax[2].plot(h, (1 - SOLAPE) * np.minimum(*huella(h)), color=C[0], ls="--", label="paso radial por vuelta 2π·b(h)")
    ax[2].set(xlabel="altura h (m)", ylabel="m/rad · m", title="Paso de la espiral adaptado a la huella")
    ax[2].legend(loc="upper left")
    fig.suptitle("Figura 12 · Espiral de Arquímedes ascendente (civiles del .world)", fontweight="bold")
    guardar(fig, "12_arquimedes.png")


# =================================================================== 15. civiles confirmados: posición, GPS y confirmación
def confirmados(D, df):
    titulo("15. CIVILES CONFIRMADOS: error de posición, GPS, altura y momento de la confirmación")
    filas = []
    for p, d in D.items():
        if "_t_" not in p or not len(d["civ"]):
            continue
        cab = cabezas(d["mundo"])
        for _, c in d["civ"].iterrows():
            dd = np.hypot(cab[:, 0] - c.e, cab[:, 1] - c.n)
            k = dd.argmin()
            filas.append(dict(mision=p, config=df.loc[p, "config"], id=c.id, real=k + 1, err=dd[k],
                              de=c.e - cab[k, 0], dn=c.n - cab[k, 1], h_conf=c.altura_confirmacion,
                              t_conf=c.t_confirmacion - d["t0"], obs=c.observaciones, caras=c.caras,
                              lat=c.lat, lon=c.lon, movidos=d["movidos"], e=c.e, n=c.n))
    cc = pd.DataFrame(filas)
    print(f"{len(cc)} confirmaciones en las tandas; error medio {cc.err.mean():.3f} m, mediana {cc.err.median():.3f}, "
          f"p95 {cc.err.quantile(.95):.3f}, máx {cc.err.max():.3f}; sesgo medio ΔE {cc.de.mean():+.3f} ΔN {cc.dn.mean():+.3f} m")
    print("Error por civil real (civiles del .world):")
    print(cc[~cc.movidos].groupby("real").agg(n=("err", "size"), err=("err", "mean"), de=("de", "mean"),
                                              dn=("dn", "mean"), sd_e=("e", "std"), sd_n=("n", "std")).round(3).to_string())
    print("\nAltura de confirmación por configuración:")
    print(cc.groupby("config").h_conf.describe()[["count", "min", "50%", "max"]].round(1).to_string())
    RESUMEN["conf"] = cc

    # GPS de la misión de referencia (zigzag + YuNet, 1) frente a la verdad
    p = [q for q in D if q.endswith("_t_zigzag_yunet_1")][0]
    civ = D[p]["civ"]
    lat_c, lon_c = enu_a_gps(civ.e.values, civ.n.values)
    print(f"\nComprobación de LocalCartesian en Python frente al CSV del nodo: |Δlat| máx {np.abs(lat_c - civ.lat).max():.2e}°, "
          f"|Δlon| máx {np.abs(lon_c - civ.lon).max():.2e}°")
    lat_r, lon_r = enu_a_gps(CAB0[:, 0], CAB0[:, 1])
    lat_p, lon_p = enu_a_gps(CEN0[:, 0], CEN0[:, 1])
    tab = []
    for _, c in civ.iterrows():
        dd = np.hypot(CAB0[:, 0] - c.e, CAB0[:, 1] - c.n)
        k = dd.argmin()
        tab.append(dict(id=int(c.id), real=k + 1, E=c.e, N=c.n, gps=c.gps, gps_real_cabeza=dms(lat_r[k], lon_r[k]),
                        gps_real_centro=dms(lat_p[k], lon_p[k]), err_m=dd[k],
                        dlat_arcsec=(c.lat - lat_r[k]) * 3600, dlon_arcsec=(c.lon - lon_r[k]) * 3600,
                        t_conf=c.t_confirmacion - D[p]["t0"], pixel=f"({c.u_confirmacion:.0f}, {c.v_confirmacion:.0f})",
                        h_conf=c.altura_confirmacion, obs=int(c.observaciones), caras=int(c.caras)))
    t = pd.DataFrame(tab)
    with pd.option_context("display.width", 250, "display.max_columns", 30):
        print(t.round(3).to_string(index=False))
    m_lat = 1 / 3600 * math.pi / 180 * 6378137
    print(f"1\" de latitud = {m_lat:.1f} m; 1\" de longitud a 40.28° N = {m_lat * math.cos(math.radians(LAT0)):.1f} m; "
          f"0.01\" → {0.01 * m_lat:.2f} m y {0.01 * m_lat * math.cos(math.radians(LAT0)):.2f} m")
    RESUMEN["gps"] = t

    fig, ax = plt.subplots(1, 3, figsize=(16, 4.6))
    a = ax[0]
    for k, (real, g) in enumerate(cc[~cc.movidos].groupby("real")):
        a.scatter(g.de, g.dn, s=22, color=C[k], alpha=.8, label=f"civil {real} ({len(g)})")
    a.scatter(cc[cc.movidos].de, cc[cc.movidos].dn, s=14, color=GRIS, marker="^", label="civiles movidos")
    for r in [0.1, 0.2, 0.3]:
        a.add_patch(plt.Circle((0, 0), r, fill=False, ls=":", color=GRIS))
    a.set(aspect="equal", xlim=(-.35, .35), ylim=(-.35, .35), xlabel="ΔEste (m)", ylabel="ΔNorte (m)",
          title=f"Error de {len(cc)} confirmaciones (círculos 0.1–0.3 m)")
    a.legend(loc="upper left", fontsize=7, ncol=2)
    a = ax[1]
    orden = ["ascenso_yunet", "arquimedes_yunet", "zigzag_yunet", "zigzag_alt2", "zigzag_default", "mov_zigzag_yunet",
             "mov_arquimedes_yunet", "arquimedes_cob_yunet", "mov_arquimedes_cob_yunet", "espiral_cuadrada_yunet",
             "sector_yunet"]
    for k, cfg in enumerate(orden):
        g = cc[cc.config == cfg]
        a.scatter(g.h_conf, np.full(len(g), k) + np.random.default_rng(k).uniform(-.25, .25, len(g)), s=14,
                  color=ESTRATEGIAS[cfg][1])
    a.set_yticks(range(len(orden)), [ESTRATEGIAS[c][0] for c in orden], fontsize=8)
    a.invert_yaxis()
    a.set(xlabel="altura de la confirmación (m)", title="A qué altura se confirma cada civil")
    a = ax[2]
    for k, cfg in enumerate(orden):
        g = cc[cc.config == cfg]
        a.scatter(g.t_conf, np.full(len(g), k) + np.random.default_rng(k).uniform(-.25, .25, len(g)), s=14,
                  color=ESTRATEGIAS[cfg][1])
    a.set_yticks(range(len(orden)), ["" for _ in orden])
    a.invert_yaxis()
    a.set(xlabel="momento de la confirmación (s desde el despegue)", title="Cuándo se confirma cada civil")
    fig.suptitle("Figura 13 · Civiles confirmados en las 32 misiones de las tandas", fontweight="bold")
    guardar(fig, "13_confirmados.png")


# =================================================================== 16. decisión
def decision(res):
    titulo("16. FRONTERA TIEMPO–FIABILIDAD")
    fig, ax = plt.subplots(figsize=(11, 5.8))
    # posición de cada etiqueta (desplazamiento en puntos) para que no se pisen
    off = {"ascenso_yunet": (8, 8), "arquimedes_yunet": (-30, 14), "zigzag_yunet": (-10, 26),
           "zigzag_alt2": (-10, 40), "zigzag_default": (14, -20), "mov_zigzag_yunet": (-10, 54),
           "mov_arquimedes_yunet": (8, 8), "arquimedes_cob_yunet": (-60, 26), "mov_arquimedes_cob_yunet": (-20, -24),
           "espiral_cuadrada_yunet": (-60, 30), "sector_yunet": (6, -30)}
    for cfg, r in res.iterrows():
        lab, col = ESTRATEGIAS[cfg]
        mk = "^" if cfg.startswith("mov_") else "o"
        x = RESUMEN["tandas"][RESUMEN["tandas"].config == cfg]
        ax.errorbar(r.duracion, r.civiles, xerr=[[r.duracion - r.dur_min], [r.dur_max - r.duracion]],
                    yerr=[[r.civiles - x.distintos.min()], [x.distintos.max() - r.civiles]], fmt=mk, ms=10,
                    color=col, mec="white", mew=1.5, capsize=3, lw=1.4)
        dx, dy = off.get(cfg, (8, 8))
        ax.annotate(f"{lab} ({int(r['6de6'])}/{int(r.n)})", (r.duracion, r.civiles), xytext=(dx, dy),
                    textcoords="offset points", fontsize=8.5, color=TXT,
                    arrowprops=dict(arrowstyle="-", color=GRIS, lw=.8))
    ax.set(xlabel="duración media de la misión, despegue → posado (s; barras: mín–máx)",
           ylabel="civiles distintos confirmados (de 6; barras: mín–máx)", ylim=(1.5, 7.3), xlim=(55, 235),
           title="Figura 14 · Tiempo frente a civiles encontrados (círculo: civiles del .world; triángulo: movidos al azar)")
    guardar(fig, "14_decision.png")


def main():
    geometria()
    hsv_capturas()
    out = segmentacion()
    orientacion(out)
    proyeccion()
    c_off, t_off, _ = caras_offline()
    caras_vivo(c_off, t_off)
    registro()
    D, df, res = misiones()
    trayectorias(D, df)
    tiempos(D, df, res)
    movidos(D, df)
    velocidad(D, df)
    espiral(D)
    confirmados(D, df)
    decision(res)


if __name__ == "__main__":
    main()
