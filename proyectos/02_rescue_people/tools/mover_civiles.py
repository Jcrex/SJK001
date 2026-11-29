"""Mueve los 6 civiles de la simulación EN MARCHA a posiciones aleatorias (o los devuelve a las originales),
sin relanzar nada: usa el servicio /world/default/set_pose de Gazebo dentro del contenedor "robotics".

    python3 tools/mover_civiles.py --semilla 7 --salida logs/mundo_s7.json   # posiciones aleatorias
    python3 tools/mover_civiles.py --original                                 # vuelta al .world

Las posiciones se sortean dentro del cuadrado de búsqueda de la misión (40 m centrado en la pista GPS,
con 3 m de margen), separadas al menos 4 m y con yaw aleatorio. El JSON tiene el mismo formato que
datos/verdad/mundo.json, para evaluar la misión con esa verdad (solo para evaluar).
"""
import argparse
import json
import math
import random
import subprocess
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]
PISTA = (40.6, -29.9)


def set_pose(nombre, x, y, yaw):
    q = f"orientation: {{z: {math.sin(yaw / 2):.6f}, w: {math.cos(yaw / 2):.6f}}}"
    req = f'name: "{nombre}", position: {{x: {x:.3f}, y: {y:.3f}, z: 0}}, {q}'
    r = subprocess.run(["docker", "exec", "robotics", "bash", "-c",
                        f"source /.env; gz service -s /world/default/set_pose --reqtype gz.msgs.Pose "
                        f"--reptype gz.msgs.Boolean --timeout 3000 --req '{req}'"],
                       capture_output=True, text=True)
    return "true" in r.stdout


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--semilla", type=int, default=0)
    ap.add_argument("--original", action="store_true")
    ap.add_argument("--lado", type=float, default=40.0)
    ap.add_argument("--margen", type=float, default=3.0)
    ap.add_argument("--salida")
    a = ap.parse_args()
    mundo = json.load(open(RAIZ / "datos" / "verdad" / "mundo.json"))
    if not a.original:
        rnd = random.Random(a.semilla)
        pos = []
        while len(pos) < len(mundo["civiles"]):
            m = a.lado / 2 - a.margen
            p = (PISTA[0] + rnd.uniform(-m, m), PISTA[1] + rnd.uniform(-m, m))
            if all(math.dist(p, q) >= 4.0 for q in pos):
                pos.append(p)
        for c, (x, y) in zip(mundo["civiles"], pos):
            c["x"], c["y"], c["yaw"] = round(x, 2), round(y, 2), round(rnd.uniform(-math.pi, math.pi), 3)
        mundo["_nota"] = f"Civiles movidos con tools/mover_civiles.py --semilla {a.semilla}. Solo para evaluar."
    ok = all(set_pose(f"face{c['id']}", c["x"], c["y"], c["yaw"]) for c in mundo["civiles"])
    print("civiles", "devueltos al .world" if a.original else f"movidos (semilla {a.semilla})", "OK" if ok else "CON ERRORES")
    for c in mundo["civiles"]:
        print(f"  face{c['id']}: ({c['x']:.1f}, {c['y']:.1f}) yaw {c['yaw']:.2f}")
    if a.salida:
        json.dump(mundo, open(a.salida, "w"), indent=1)
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
