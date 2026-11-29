"""Vuelo de recogida de datos de la Fase 1: barrido en zigzag sobre la zona de la pista GPS.

Solo vuela (HAL de Python); la segmentación la hace a la vez el nodo C++ segmentacion_node, que
guarda fotogramas y telemetría. Lo lanza tools/vuelo.sh cuando la simulación ya está en marcha.

    python3 vuelo_barrido.py [--altura 12] [--lado 40] [--solape 0.2] [--salida DIR]

La zona se centra en la pista GPS del enunciado (40°16'47.23" N, 3°49'01.78" W), que respecto al
barco (origen) cae en E 40.6, N −29.9 (GeographicLib, docs/ENTORNO.md §2). Las calles van en
dirección Este con yaw 0, así que la huella que cubre cada calle es el ancho de la imagen (320 px).
"""
import argparse
import math
import time

from vuelo_fase0 import Vuelo
import os
import rclpy

PISTA_EN = (40.6, -29.9)
F_PX = 283.0


def calles(altura, lado, solape):
    ancho = 320 * altura / F_PX                     # huella transversal (Norte)
    paso = ancho * (1 - solape)
    k = max(1, math.ceil((lado - ancho) / paso) + 1)
    n0 = PISTA_EN[1] - lado / 2 + ancho / 2
    ns = [n0 + i * paso for i in range(k)]
    e_ini, e_fin = PISTA_EN[0] - lado / 2, PISTA_EN[0] + lado / 2
    puntos = []
    for i, n in enumerate(ns):
        a, b = (e_ini, e_fin) if i % 2 == 0 else (e_fin, e_ini)
        puntos += [(a, n), (b, n)]
    return puntos, ancho, paso


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--altura", type=float, default=12.0)
    ap.add_argument("--lado", type=float, default=40.0)
    ap.add_argument("--solape", type=float, default=0.2)
    ap.add_argument("--salida", default="/tmp/rescue/logs/vuelo_barrido")
    a = ap.parse_args()
    puntos, ancho, paso = calles(a.altura, a.lado, a.solape)
    print(f"barrido a {a.altura} m: huella {ancho:.1f} m, calles cada {paso:.1f} m, {len(puntos) // 2} calles")

    rclpy.init()
    v = Vuelo(a.salida)
    d = v.d
    try:
        time.sleep(2)
        casa = [float(x) for x in d.get_position()]
        print("casa (despegue):", [round(x, 2) for x in casa], "estado", d.get_landed_state())
        t0 = time.time()
        d.takeoff(casa[2] + 3.0)
        v.ir(casa[0], casa[1], a.altura)
        for i, (e, n) in enumerate(puntos):
            t = time.time()
            v.ir(e, n, a.altura, tol=0.4, timeout=90)
            print(f"  punto {i + 1}/{len(puntos)} ({e:.1f}, {n:.1f}) en {time.time() - t:.0f} s")
        print("regreso")
        v.ir(casa[0], casa[1], a.altura, tol=0.3, timeout=120)
        v.ir(casa[0], casa[1], casa[2] + 1.5, tol=0.15)
        d.land()
        print(f"misión de barrido: {time.time() - t0:.0f} s; posición final {[round(float(x), 2) for x in d.get_position()]}")
    finally:
        v.cerrar()
        os._exit(0)


if __name__ == "__main__":
    main()
