"""Sonda de la Fase 0: lee pose, estado de la plataforma, IMU y cámaras del dron y guarda imágenes.

Se ejecuta dentro del contenedor (lo copia tools/sonda.sh):
    python3 sonda.py [--salida DIR] [--prefijo NOMBRE] [--espera S]

Imprime un JSON con todo lo leído y guarda <prefijo>_ventral.png y <prefijo>_frontal.png.
"""
import argparse
import json
import math
import os
import time

import cv2
import rclpy
from cv_bridge import CvBridge
from geometry_msgs.msg import PoseStamped, TwistStamped
from rclpy.node import Node
from rclpy.qos import qos_profile_sensor_data
from sensor_msgs.msg import Image

from as2_msgs.msg import PlatformInfo


def yaw_de(q):
    return math.atan2(2 * (q.w * q.z + q.x * q.y), 1 - 2 * (q.y * q.y + q.z * q.z))


def rpy_de(q):
    roll = math.atan2(2 * (q.w * q.x + q.y * q.z), 1 - 2 * (q.x * q.x + q.y * q.y))
    pitch = math.asin(max(-1.0, min(1.0, 2 * (q.w * q.y - q.z * q.x))))
    return roll, pitch, yaw_de(q)


class Sonda(Node):
    def __init__(self):
        super().__init__("sonda_fase0")
        self.datos = {}
        self.img = {}
        self.bridge = CvBridge()
        qos = qos_profile_sensor_data
        self.create_subscription(PoseStamped, "/drone/self_localization/pose", self.pose, qos)
        self.create_subscription(TwistStamped, "/drone/self_localization/twist", self.twist, qos)
        self.create_subscription(PoseStamped, "/drone/ground_truth/pose", self.gt, qos)
        self.create_subscription(PlatformInfo, "/drone/platform/info", self.info, qos)
        for cam in ("ventral", "frontal"):
            self.create_subscription(Image, f"/drone/{cam}_cam/image_raw",
                                     lambda m, c=cam: self.imagen(c, m), qos)

    def pose(self, m):
        p, q = m.pose.position, m.pose.orientation
        self.datos["pose"] = {"frame": m.header.frame_id, "x": p.x, "y": p.y, "z": p.z,
                              "rpy": [round(a, 4) for a in rpy_de(q)]}

    def gt(self, m):
        p = m.pose.position
        self.datos["ground_truth"] = {"frame": m.header.frame_id, "x": p.x, "y": p.y, "z": p.z,
                                      "yaw": yaw_de(m.pose.orientation)}

    def twist(self, m):
        t = m.twist
        self.datos["twist"] = {"frame": m.header.frame_id, "v": [t.linear.x, t.linear.y, t.linear.z],
                               "w": [t.angular.x, t.angular.y, t.angular.z]}

    def info(self, m):
        self.datos["platform"] = {"armado": m.armed, "offboard": m.offboard,
                                  "estado": m.status.state,
                                  "modo_control": [m.current_control_mode.control_mode,
                                                   m.current_control_mode.yaw_mode,
                                                   m.current_control_mode.reference_frame]}

    def imagen(self, cam, m):
        self.img[cam] = self.bridge.imgmsg_to_cv2(m, "bgr8")
        self.datos[f"img_{cam}"] = {"w": m.width, "h": m.height, "encoding": m.encoding,
                                    "frame": m.header.frame_id,
                                    "stamp": m.header.stamp.sec + m.header.stamp.nanosec * 1e-9}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--salida", default="/tmp/rescue_sonda")
    ap.add_argument("--prefijo", default="sonda")
    ap.add_argument("--espera", type=float, default=4.0)
    a = ap.parse_args()
    os.makedirs(a.salida, exist_ok=True)
    rclpy.init()
    n = Sonda()
    fin = time.time() + a.espera
    while time.time() < fin:
        rclpy.spin_once(n, timeout_sec=0.1)
    for cam, im in n.img.items():
        cv2.imwrite(os.path.join(a.salida, f"{a.prefijo}_{cam}.png"), im)
    print(json.dumps(n.datos, indent=1, default=float))
    n.destroy_node()
    rclpy.shutdown()


if __name__ == "__main__":
    main()
