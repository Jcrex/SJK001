"""Vuelo de la Fase 2: bajar sobre cada civil que estimó la percepción y medir la cara a cada altura.

Lee los civiles estimados de un vuelo anterior (tools/analizar_vuelo.py → *_civiles_estimados.json;
salen de las detecciones, no del .world) y los visita por vecino más cercano. Sobre cada uno:
  - baja por las alturas de --alturas, quieto --espera s en cada una;
  - a --altura-giro gira el dron 90°, 180° y 270° (prueba el enderezado con imágenes reales).
El nodo segmentacion_node (lanzado a la vez por tools/vuelo.sh) registra la cara en *_caras.csv.

    python3 vuelo_caras.py civiles.json [--alturas 12,10,8,6,5,4,3] [--altura-giro 6] [--espera 2.5]
"""
import argparse
import json
import math
import os
import time

import rclpy
from vuelo_fase0 import Vuelo


def orden_vecino(casa, civiles):
    pendientes = list(civiles)
    actual = casa
    ruta = []
    while pendientes:
        sig = min(pendientes, key=lambda c: math.hypot(c["e"] - actual[0], c["n"] - actual[1]))
        pendientes.remove(sig)
        ruta.append(sig)
        actual = (sig["e"], sig["n"])
    return ruta


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("civiles")
    ap.add_argument("--alturas", default="12,10,8,6,5,4,3")
    ap.add_argument("--altura-giro", type=float, default=6.0)
    ap.add_argument("--espera", type=float, default=2.5)
    ap.add_argument("--salida", default="/tmp/rescue/logs/vuelo_caras")
    a = ap.parse_args()
    alturas = [float(x) for x in a.alturas.split(",")]
    civiles = json.load(open(a.civiles))

    rclpy.init()
    v = Vuelo(a.salida)
    d = v.d
    try:
        time.sleep(2)
        casa = [float(x) for x in d.get_position()]
        ruta = orden_vecino(casa[:2], civiles)
        print("orden:", [c["id"] for c in ruta])
        t0 = time.time()
        d.takeoff(casa[2] + 3.0)
        v.ir(casa[0], casa[1], alturas[0])
        for c in ruta:
            print(f"civil estimado #{c['id']} en ({c['e']:.1f}, {c['n']:.1f})")
            v.ir(c["e"], c["n"], alturas[0], tol=0.3, timeout=90)
            for h in alturas:
                v.ir(c["e"], c["n"], h, tol=0.15)
                time.sleep(a.espera)
                if abs(h - a.altura_giro) < 0.01:
                    for g in (90, 180, 270):
                        v.ir(c["e"], c["n"], h, math.radians(g), tol=0.15)
                        time.sleep(a.espera)
                    v.ir(c["e"], c["n"], h, 0.0, tol=0.15)
            print(f"  hecho en {time.time() - t0:.0f} s")
            v.ir(c["e"], c["n"], alturas[0], tol=0.3)
        print("regreso")
        v.ir(casa[0], casa[1], alturas[0], tol=0.3, timeout=120)
        v.ir(casa[0], casa[1], casa[2] + 1.5, tol=0.15)
        d.land()
        print(f"vuelo de caras: {time.time() - t0:.0f} s; posición final {[round(float(x), 2) for x in d.get_position()]}")
    finally:
        v.cerrar()
        os._exit(0)


if __name__ == "__main__":
    main()
