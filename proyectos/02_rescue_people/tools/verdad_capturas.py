"""Verdad de referencia de las capturas: dónde debería verse cada civil y la plataforma.

Proyecta las posiciones del .world (datos/verdad/mundo.json, solo para evaluar) con la pose del dron
de cada captura (puntos.json). Escribe en el directorio de capturas:
    verdad.json   todo, para las herramientas de Python
    capturas.csv  nombre,e,n,z,roll,pitch,yaw          (pose de cada captura, para el C++)
    verdad.csv    nombre,tipo,id,u,v,u_cab,v_cab,vis,px_por_m  (civiles y plataforma, para el C++)

Cámara ventral (Fase 0): arriba en la imagen = +x del cuerpo, izquierda = +y; el punto se pasa al cuerpo con
la actitud completa (Fase 2: la inclinación desplaza la imagen h·tan θ) y  u = cx − f·y_b/prof, v = cy − f·x_b/prof.
El civil y su cabeza: la cabeza está en el eje +y local del plano girado con su yaw, a ~1.1 m del centro.

    python3 tools/verdad_capturas.py [--dir datos/capturas]
"""
import argparse
import json
import math
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]
CABEZA_M = 1.1          # centro del plano → centro de la cara (textura: cara en y ≈ 20–230 de 725 px)
RADIO_CIVIL_M = 1.68    # semidiagonal del plano de 1.5 × 3 m


def proyectar(e, n, z_obj, pose, rpy, cam):
    """Punto (e, n, z_obj) → píxel, con la actitud completa (R = Rz·Ry·Rx, cuerpo FLU; ver proyeccion.hpp)."""
    x, y, z = e - pose[0], n - pose[1], z_obj - pose[2]
    ro, pi, ya = rpy
    x, y = math.cos(ya) * x + math.sin(ya) * y, -math.sin(ya) * x + math.cos(ya) * y        # Rz^T
    x, z = math.cos(pi) * x - math.sin(pi) * z, math.sin(pi) * x + math.cos(pi) * z        # Ry^T
    y, z = math.cos(ro) * y + math.sin(ro) * z, -math.sin(ro) * y + math.cos(ro) * z       # Rx^T
    prof = -z
    return cam["cx"] - cam["f"] * y / prof, cam["cy"] - cam["f"] * x / prof, pose[2] - z_obj


def visibilidad(u, v, r_px, cam):
    if r_px <= u <= cam["w"] - r_px and r_px <= v <= cam["h"] - r_px:
        return "entero"
    if -r_px < u < cam["w"] + r_px and -r_px < v < cam["h"] + r_px:
        return "parcial"
    return "fuera"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--dir", default=str(RAIZ / "datos" / "capturas"))
    a = ap.parse_args()
    mundo = json.load(open(RAIZ / "datos" / "verdad" / "mundo.json"))
    cam = mundo["camara"]
    if (Path(a.dir) / "puntos.json").exists():
        puntos = json.load(open(Path(a.dir) / "puntos.json"))
    else:  # capturas del nodo de segmentación: capturas.csv con nombre,e,n,z,roll,pitch,yaw
        import csv
        puntos = [{"nombre": f["nombre"], "pos": [float(f["e"]), float(f["n"]), float(f["z"])],
                   "rpy": [float(f["roll"]), float(f["pitch"]), float(f["yaw"])]}
                  for f in csv.DictReader(open(Path(a.dir) / "capturas.csv"))]
    salida = {}
    for p in puntos:
        civiles = []
        for c in mundo["civiles"]:
            u, v, h = proyectar(c["x"], c["y"], 0.0, p["pos"], p["rpy"], cam)
            # La cabeza: eje +y local del modelo (la textura tiene la cabeza arriba, v=0 → +y del plano).
            ce = c["x"] - math.sin(c["yaw"]) * CABEZA_M
            cn = c["y"] + math.cos(c["yaw"]) * CABEZA_M
            uc, vc, _ = proyectar(ce, cn, 0.0, p["pos"], p["rpy"], cam)
            vis = visibilidad(u, v, RADIO_CIVIL_M * cam["f"] / h, cam)
            if vis != "fuera":
                civiles.append({"id": c["id"], "u": round(u, 1), "v": round(v, 1),
                                "u_cabeza": round(uc, 1), "v_cabeza": round(vc, 1), "vis": vis,
                                "px_por_m": round(cam["f"] / h, 2)})
        pl = mundo["plataforma"]
        u, v, h = proyectar(pl["x"], pl["y"], pl["z"], p["pos"], p["rpy"], cam)
        plat = None
        if visibilidad(u, v, 0, cam) != "fuera":
            plat = {"u": round(u, 1), "v": round(v, 1), "vis": visibilidad(u, v, pl["lado"] * cam["f"] / h / 2, cam)}
        salida[p["nombre"]] = {"altura": round(p["pos"][2], 2), "civiles": civiles, "plataforma": plat}
        print(f'{p["nombre"]:16s} h={p["pos"][2]:5.2f}  civiles: '
              + ", ".join(f'{c["id"]}({c["vis"][0]}) {c["u"]:.0f},{c["v"]:.0f}' for c in civiles)
              + (f'   plataforma {plat["u"]:.0f},{plat["v"]:.0f}' if plat else ""))
    json.dump(salida, open(Path(a.dir) / "verdad.json", "w"), indent=1)
    with open(Path(a.dir) / "capturas.csv", "w") as f:  # se reescribe igual si ya venía del nodo
        f.write("nombre,e,n,z,roll,pitch,yaw\n")
        for p in puntos:
            f.write(",".join([p["nombre"], *(f"{x:.4f}" for x in (*p["pos"], *p["rpy"]))]) + "\n")
    with open(Path(a.dir) / "verdad.csv", "w") as f:
        f.write("nombre,tipo,id,u,v,u_cab,v_cab,vis,px_por_m\n")
        for nombre, d in salida.items():
            for c in d["civiles"]:
                f.write(f'{nombre},civil,{c["id"]},{c["u"]},{c["v"]},{c["u_cabeza"]},{c["v_cabeza"]},{c["vis"]},{c["px_por_m"]}\n')
            if d["plataforma"]:
                pl = d["plataforma"]
                f.write(f'{nombre},plataforma,0,{pl["u"]},{pl["v"]},0,0,{pl["vis"]},0\n')


if __name__ == "__main__":
    main()
