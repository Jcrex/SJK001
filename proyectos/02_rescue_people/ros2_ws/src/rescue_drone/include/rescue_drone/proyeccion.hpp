// Píxel de la cámara ventral → coordenadas locales (Este, Norte) sobre el agua, y al revés.
// Versión con el dron nivelado (Fase 1). La Fase 3 añade roll y pitch.
//
// Comprobado en la Fase 0: el centro de la imagen es la vertical del dron y, con yaw = 0,
// arriba en la imagen = +x del cuerpo (delante) e izquierda = +y. earth = mundo de Gazebo (ENU),
// con el agua en z = 0.
#pragma once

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
};

struct PuntoEN
{
  double e = 0.0;
  double n = 0.0;
};

// Historial de poses con su sello de tiempo, para usar la pose del instante de la imagen.
// En el barrido de la Fase 1 la última pose recibida iba ~170 ms por delante de la imagen
// (0.17 m de error a 1 m/s en la dirección de vuelo); interpolando en el sello de la imagen se quita.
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
    return {p0.e + a * (p1.e - p0.e), p0.n + a * (p1.n - p0.n), p0.z + a * (p1.z - p0.z), p0.yaw + a * dyaw};
  }

private:
  double ventana_s_;
  std::deque<double> t_;
  std::deque<PoseDron> p_;
};

// Punto del agua (z_obj = 0) que se ve en el píxel (u, v).
inline PuntoEN pixel_a_en(double u, double v, const PoseDron & p, const Camara & c, double z_obj = 0.0)
{
  const double h = p.z - z_obj;
  const double xb = -(v - c.cy) * h / c.f;  // delante
  const double yb = -(u - c.cx) * h / c.f;  // izquierda
  const double cs = std::cos(p.yaw), sn = std::sin(p.yaw);
  return {p.e + cs * xb - sn * yb, p.n + sn * xb + cs * yb};
}

// Píxel en el que se ve el punto (e, n, z_obj).
inline void en_a_pixel(double e, double n, const PoseDron & p, const Camara & c, double & u, double & v,
  double z_obj = 0.0)
{
  const double h = p.z - z_obj;
  const double de = e - p.e, dn = n - p.n;
  const double cs = std::cos(p.yaw), sn = std::sin(p.yaw);
  const double xb = cs * de + sn * dn;
  const double yb = -sn * de + cs * dn;
  u = c.cx - yb * c.f / h;
  v = c.cy - xb * c.f / h;
}

}  // namespace rescue
