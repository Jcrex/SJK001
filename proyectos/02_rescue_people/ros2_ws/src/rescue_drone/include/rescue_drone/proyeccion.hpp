// Píxel de la cámara ventral → coordenadas locales (Este, Norte) sobre el agua, y al revés.
// El rayo del píxel se gira con la actitud completa del dron (R = Rz(yaw)·Ry(pitch)·Rx(roll), cuerpo FLU)
// y se corta con el plano del agua. Fase 2: suponer el dron nivelado daba un error de h·tan(inclinación)
// (0.17 m de media y hasta 1.8 m con el dron acelerando); con la actitud, 0.04 m de media y 0.13 m máx.
//
// Comprobado en la Fase 0: el centro de la imagen es la vertical del dron y, con yaw = 0,
// arriba en la imagen = +x del cuerpo (delante) e izquierda = +y. earth = mundo de Gazebo (ENU),
// con el agua en z = 0.
#pragma once

#include <algorithm>
#include <cmath>
#include <deque>

namespace rescue
{

struct Camara
{
  double f = 283.0;
  double cx = 160.0;
  double cy = 120.0;
};

struct PoseDron
{
  double e = 0.0;    // x de earth (Este)
  double n = 0.0;    // y de earth (Norte)
  double z = 0.0;    // altura sobre el agua
  double yaw = 0.0;  // rad, 0 = morro al Este
  double roll = 0.0;
  double pitch = 0.0;  // > 0: morro abajo (la cámara ventral mira hacia atrás)
};

struct PuntoEN
{
  double e = 0.0;
  double n = 0.0;
};

// Historial de poses con su sello de tiempo, para usar la pose del instante de la imagen.
// En la Fase 1 se atribuyó a un desfase un error proporcional a la velocidad; la Fase 2 demostró que era la
// inclinación (los sellos de pose e imagen coinciden: desfase 0 ms). Se mantiene por robustez.
class HistorialPoses
{
public:
  explicit HistorialPoses(double ventana_s = 2.0)
  : ventana_s_(ventana_s) {}

  void agregar(double t, const PoseDron & p)
  {
    if (!t_.empty() && t < t_.back()) {t_.clear(); p_.clear();}  // el reloj volvió atrás (reinicio)
    t_.push_back(t);
    p_.push_back(p);
    while (t_.size() > 2 && t_.front() < t - ventana_s_) {t_.pop_front(); p_.pop_front();}
  }

  bool vacio() const {return t_.empty();}

  // Pose interpolada en t. Fuera del historial devuelve el extremo más cercano.
  PoseDron en(double t) const
  {
    if (t_.empty()) {return {};}
    if (t <= t_.front()) {return p_.front();}
    if (t >= t_.back()) {return p_.back();}
    size_t i = 1;
    while (t_[i] < t) {++i;}
    const double a = (t - t_[i - 1]) / (t_[i] - t_[i - 1]);
    const PoseDron & p0 = p_[i - 1];
    const PoseDron & p1 = p_[i];
    const double dyaw = std::remainder(p1.yaw - p0.yaw, 2 * M_PI);
    return {p0.e + a * (p1.e - p0.e), p0.n + a * (p1.n - p0.n), p0.z + a * (p1.z - p0.z), p0.yaw + a * dyaw,
      p0.roll + a * (p1.roll - p0.roll), p0.pitch + a * (p1.pitch - p0.pitch)};
  }

private:
  double ventana_s_;
  std::deque<double> t_;
  std::deque<PoseDron> p_;
};

namespace detalle
{
// Rota v (cuerpo FLU) al marco earth: Rz(yaw)·Ry(pitch)·Rx(roll)·v. inversa = true aplica R^T.
inline void rotar(const PoseDron & p, double & x, double & y, double & z, bool inversa = false)
{
  const double cr = std::cos(p.roll), sr = std::sin(p.roll);
  const double cp = std::cos(p.pitch), sp = std::sin(p.pitch);
  const double cy = std::cos(p.yaw), sy = std::sin(p.yaw);
  double a, b;
  if (!inversa) {
    a = y * cr - z * sr; b = y * sr + z * cr; y = a; z = b;    // Rx
    a = x * cp + z * sp; b = -x * sp + z * cp; x = a; z = b;   // Ry
    a = x * cy - y * sy; b = x * sy + y * cy; x = a; y = b;    // Rz
  } else {
    a = x * cy + y * sy; b = -x * sy + y * cy; x = a; y = b;   // Rz^T
    a = x * cp - z * sp; b = x * sp + z * cp; x = a; z = b;    // Ry^T
    a = y * cr + z * sr; b = -y * sr + z * cr; y = a; z = b;   // Rx^T
  }
}
}  // namespace detalle

// Punto del plano z = z_obj que se ve en el píxel (u, v).
inline PuntoEN pixel_a_en(double u, double v, const PoseDron & p, const Camara & c, double z_obj = 0.0)
{
  // Rayo en el cuerpo: cámara hacia abajo; arriba en la imagen = +x (delante), izquierda = +y.
  double x = -(v - c.cy) / c.f, y = -(u - c.cx) / c.f, z = -1.0;
  detalle::rotar(p, x, y, z);
  const double t = (p.z - z_obj) / std::max(1e-6, -z);
  return {p.e + x * t, p.n + y * t};
}

// Píxel en el que se ve el punto (e, n, z_obj).
inline void en_a_pixel(double e, double n, const PoseDron & p, const Camara & c, double & u, double & v,
  double z_obj = 0.0)
{
  double x = e - p.e, y = n - p.n, z = z_obj - p.z;
  detalle::rotar(p, x, y, z, true);
  const double prof = std::max(1e-6, -z);
  u = c.cx - c.f * y / prof;
  v = c.cy - c.f * x / prof;
}

}  // namespace rescue
