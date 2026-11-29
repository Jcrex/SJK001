"""Vuelo de reconocimiento de la Fase 0 (Python + HAL oficial; el código de la misión irá en C++).

Comprueba ejes, orientación de la imagen ventral, alturas y velocidades, y guarda capturas
ventrales con su pose en <salida>/: <nombre>.png + puntos.json + telemetria.csv.

    python3 vuelo_fase0.py [--salida DIR] [--fase ejes|civiles|todo]
"""
import argparse
import csv
import json
import math
import os
import threading
import time

import cv2
import rclpy
from cv_bridge import CvBridge
from jderobot_drones.drone_wrapper import DroneWrapper
from rclpy.executors import SingleThreadedExecutor
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data
from sensor_msgs.msg import Image

CENTRO_CIVILES = (33.5, -35.5)  # solo para la Fase 0: calibrar con imágenes reales


class Camaras(Node):
    """Última imagen de cada cámara. El image_sub.py oficial escucha /drone0/sensor_measurements/…,
    pero el dron del ejercicio publica en /drone/<cam>_cam/image_raw (rgb8)."""

    def __init__(self):
        super().__init__("camaras_fase0")
        self.bridge = CvBridge()
        self.img = {}
        for cam in ("ventral", "frontal"):
            self.create_subscription(Image, f"/drone/{cam}_cam/image_raw",
                                     lambda m, c=cam: self.img.__setitem__(c, m), qos_profile_sensor_data)
        ex = SingleThreadedExecutor(); ex.add_node(self)
        threading.Thread(target=ex.spin, daemon=True).start()

    def bgr(self, cam):
        return self.bridge.imgmsg_to_cv2(self.img[cam], "bgr8")


class Vuelo:
    def __init__(self, salida):
        self.salida = salida
        os.makedirs(salida, exist_ok=True)
        self.d = DroneWrapper(drone_id="drone")
        self.cam = Camaras()
        self.puntos = []
        self.t0 = time.time()
        self.fin = False
        self.log = open(os.path.join(salida, "telemetria.csv"), "w", newline="")
        self.w = csv.writer(self.log)
        self.w.writerow(["t", "x", "y", "z", "roll", "pitch", "yaw", "vx", "vy", "vz", "estado"])
        threading.Thread(target=self._telemetria, daemon=True).start()

    def _telemetria(self):
        while not self.fin:
            try:
                p = self.d.get_position(); v = self.d.get_velocity(); o = self.d.get_orientation()
                self.w.writerow([round(time.time() - self.t0, 3), *map(lambda a: round(float(a), 4), [*p, *o, *v]),
                                 self.d.get_landed_state()])
            except Exception:
                pass
            time.sleep(0.1)

    def ir(self, x, y, z, yaw=0.0, tol=0.15, timeout=60.0):
        t = time.time()
        while time.time() - t < timeout:
            self.d.set_cmd_pos(x, y, z, yaw)
            p = self.d.get_position(); v = self.d.get_velocity()
            err = math.dist(p, (x, y, z)); vel = math.hypot(*v)
            dyaw = abs(math.remainder(self.d.get_yaw() - yaw, 2 * math.pi))
            if err < tol and vel < 0.08 and dyaw < 0.03:
                time.sleep(0.5)  # que se asiente la imagen
                return time.time() - t
            time.sleep(0.05)
        print(f"  aviso: no llegó a ({x}, {y}, {z}) en {timeout} s (err {err:.2f} m)")
        return timeout

    def foto(self, nombre):
        img = self.cam.bgr("ventral")
        cv2.imwrite(os.path.join(self.salida, nombre + ".png"), img)
        p = self.d.get_position(); o = self.d.get_orientation()
        self.puntos.append({"nombre": nombre, "pos": [float(a) for a in p], "rpy": [float(a) for a in o]})
        print(f"  {nombre}: pos {[round(float(a), 2) for a in p]} rpy {[round(float(a), 3) for a in o]}")

    def cerrar(self):
        self.fin = True
        time.sleep(0.2)
        self.log.close()
        with open(os.path.join(self.salida, "puntos.json"), "w") as f:
            json.dump(self.puntos, f, indent=1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", default="/tmp/rescue_fase0")
    ap.add_argument("--fase", default="todo", choices=["ejes", "civiles", "todo"])
    a = ap.parse_args()
    rclpy.init()
    v = Vuelo(a.salida)
    d = v.d
    try:
        mision(v, d, a)
    finally:
        v.cerrar()
        os._exit(0)


def mision(v, d, a):
    time.sleep(2)
    print("estado inicial", d.get_landed_state(), d.get_position())

    t = time.time(); d.takeoff(5.0); print(f"despegue a 5 m: {time.time() - t:.1f} s")
    if a.fase in ("ejes", "todo"):
        print("ejes:")
        v.ir(0, 0, 5); v.foto("ejes_origen_h5")
        v.ir(2, 0, 5); v.foto("ejes_x+2_h5")
        v.ir(0, 2, 5); v.foto("ejes_y+2_h5")
        v.ir(0, 0, 5, math.pi / 2); v.foto("ejes_yaw90_h5")
        v.ir(0, 0, 5, 0.0)
        v.ir(0, 0, 10); v.foto("barco_h10")
    if a.fase in ("civiles", "todo"):
        cx, cy = CENTRO_CIVILES
        print("civiles:")
        t = time.time(); v.ir(cx, cy, 20, timeout=120); print(f"  tránsito ~45 m: {time.time() - t:.1f} s")
        v.foto("civiles_h20")
        for h in (15, 10, 8):
            v.ir(cx, cy, h); v.foto(f"civiles_h{h}")
        for h in (5, 4, 3):  # sobre face1 (35, -35)
            v.ir(35, -35, h); v.foto(f"face1_h{h}")
        v.ir(35, -35, 10)
        print("regreso:")
        t = time.time(); v.ir(0, 0, 10, timeout=120); print(f"  regreso: {time.time() - t:.1f} s")
    v.ir(0, 0, 3); v.foto("barco_h3")
    t = time.time(); d.land(); print(f"aterrizaje: {time.time() - t:.1f} s; pos final {d.get_position()}")


if __name__ == "__main__":
    main()
