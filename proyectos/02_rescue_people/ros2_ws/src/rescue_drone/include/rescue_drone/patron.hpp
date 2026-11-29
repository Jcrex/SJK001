// Patrones de búsqueda: puntos de paso (E, N) a una altura fija. Sin ROS.
//
// Estrategias de PLAN §10: zigzag (lawnmower), espiral cuadrada (IAMSAR expanding square), sector (pétalos
// triangulares), ascenso en la pista y espiral de Arquímedes ascendente (al primer contacto).
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace rescue
{

struct PuntoPaso
{
  double e = 0.0;
  double n = 0.0;
  double z = 0.0;
  int vuelta = -1;   // espiral de Arquímedes: número de vuelta (para cortar tras una vuelta sin pistas nuevas)
};

// Huella de la cámara ventral en el agua a la altura h: ancho (eje u, transversal con yaw 0) y alto.
inline double huella_ancho(double h, double f = 283.0, int w = 320) {return w * h / f;}
inline double huella_alto(double h, double f = 283.0, int hpx = 240) {return hpx * h / f;}

// Zigzag centrado en (ce, cn), cuadrado de `lado` m. Calles en dirección Este (yaw 0), separadas
// (1 − solape) × ancho de la huella, empezando por la calle más al Sur.
inline std::vector<PuntoPaso> zigzag(double ce, double cn, double lado, double h, double solape = 0.2)
{
  const double ancho = huella_ancho(h);
  const double paso = ancho * (1.0 - solape);
  const int k = std::max(1, static_cast<int>(std::ceil((lado - ancho) / paso)) + 1);
  const double n0 = cn - lado / 2 + ancho / 2;
  const double e_ini = ce - lado / 2, e_fin = ce + lado / 2;
  std::vector<PuntoPaso> out;
  for (int i = 0; i < k; ++i) {
    const double n = n0 + i * paso;
    const bool ida = (i % 2) == 0;
    out.push_back({ida ? e_ini : e_fin, n, h});
    out.push_back({ida ? e_fin : e_ini, n, h});
  }
  return out;
}

// Espiral cuadrada (IAMSAR) centrada en (ce, cn): tramos s, s, 2s, 2s, 3s… (E, N, O, S) hasta cubrir el
// cuadrado de `lado`. s = (1 − solape) × el lado menor de la huella.
inline std::vector<PuntoPaso> espiral_cuadrada(double ce, double cn, double lado, double h, double solape = 0.2)
{
  const double s = (1.0 - solape) * std::min(huella_ancho(h), huella_alto(h));
  std::vector<PuntoPaso> out{{ce, cn, h}};
  const double de[4] = {1, 0, -1, 0}, dn[4] = {0, 1, 0, -1};
  double e = ce, n = cn;
  for (int k = 0; ; ++k) {
    const double largo = s * (k / 2 + 1);
    e += de[k % 4] * largo;
    n += dn[k % 4] * largo;
    out.push_back({e, n, h});
    if (largo / 2 > lado / 2 + s) {break;}
  }
  return out;
}

// Sector (pétalos): `petalos` triángulos centro → R·u(α) → R·u(α + 360/petalos) → centro.
inline std::vector<PuntoPaso> sector(double ce, double cn, double radio, double h, int petalos = 6)
{
  std::vector<PuntoPaso> out{{ce, cn, h}};
  for (int i = 0; i < petalos; ++i) {
    const double a0 = 2 * M_PI * i / petalos, a1 = 2 * M_PI * (i + 1) / petalos;
    out.push_back({ce + radio * std::cos(a0), cn + radio * std::sin(a0), h});
    out.push_back({ce + radio * std::cos(a1), cn + radio * std::sin(a1), h});
    out.push_back({ce, cn, h});
  }
  return out;
}

// Ascenso en la pista: subir en vertical de h_ini a h_max sobre (ce, cn).
inline std::vector<PuntoPaso> ascenso(double ce, double cn, double h_ini, double h_max)
{
  return {{ce, cn, h_ini}, {ce, cn, h_max}};
}

// Espiral de Arquímedes ascendente centrada en (ce, cn): r = b(h)·θ, con la altura creciendo con el radio
// (h_ini en el centro, h_max en r_max). El paso radial de cada vuelta es (1 − solape) × el lado menor de la
// huella a la altura de esa vuelta, así que la espiral se abre a medida que sube. Puntos cada `paso_arco` m,
// pensados para seguirlos con un punto adelantado (sin frenar en cada uno).
inline std::vector<PuntoPaso> arquimedes(double ce, double cn, double h_ini, double h_max, double r_max,
  double solape = 0.2, double paso_arco = 2.0)
{
  std::vector<PuntoPaso> out{{ce, cn, h_ini, 0}};
  double r = 0.0, th = 0.0;
  while (r < r_max) {
    const double h = h_ini + (h_max - h_ini) * std::min(1.0, r / r_max);
    const double s = (1.0 - solape) * std::min(huella_ancho(h), huella_alto(h));
    const double b = s / (2 * M_PI);                           // dr/dθ
    const double dth = paso_arco / std::max(0.5, std::hypot(r, b));
    th += dth;
    r += b * dth;
    out.push_back({ce + r * std::cos(th), cn + r * std::sin(th), h, static_cast<int>(th / (2 * M_PI))});
  }
  return out;
}

// Mapa de cobertura del cuadrado de búsqueda: celdas de `celda` m marcadas cuando un civil entero en esa celda
// cabría en la imagen (la huella menos `margen` por cada lado). Sirve para medir la cobertura de cada estrategia
// y para completar lo que falte (Arquímedes con los civiles repartidos por todo el cuadrado).
class MapaCobertura
{
public:
  MapaCobertura() = default;
  MapaCobertura(double ce, double cn, double lado, double celda = 2.0)
  : e0_(ce - lado / 2), n0_(cn - lado / 2), celda_(celda), k_(std::max(1, static_cast<int>(std::ceil(lado / celda)))),
    visto_(static_cast<size_t>(k_ * k_), false) {}

  // Marca la huella de la cámara ventral con el dron en (e, n, h) y yaw (nivelado: la inclinación solo desplaza
  // la huella unos h·tanθ, y aquí se usa un margen de 1.7 m, la semidiagonal de un civil).
  void marcar(double e, double n, double h, double yaw, double margen = 1.7)
  {
    if (visto_.empty() || h < 3.0) {return;}
    const double ax = huella_alto(h) / 2 - margen, ay = huella_ancho(h) / 2 - margen;  // delante, izquierda
    if (ax <= 0 || ay <= 0) {return;}
    const double c = std::cos(yaw), s = std::sin(yaw);
    for (int i = 0; i < k_; ++i) {
      for (int j = 0; j < k_; ++j) {
        const double ce = e0_ + (i + 0.5) * celda_ - e, cn = n0_ + (j + 0.5) * celda_ - n;
        const double xb = c * ce + s * cn, yb = -s * ce + c * cn;
        if (std::abs(xb) <= ax && std::abs(yb) <= ay) {visto_[i * k_ + j] = true;}
      }
    }
  }

  double fraccion() const
  {
    if (visto_.empty()) {return 0.0;}
    return static_cast<double>(std::count(visto_.begin(), visto_.end(), true)) / visto_.size();
  }

  // Fracción vista de la banda rectangular [e_a, e_b] × [n_a, n_b].
  double fraccion_banda(double e_a, double e_b, double n_a, double n_b) const
  {
    int tot = 0, vis = 0;
    for (int i = 0; i < k_; ++i) {
      for (int j = 0; j < k_; ++j) {
        const double ce = e0_ + (i + 0.5) * celda_, cn = n0_ + (j + 0.5) * celda_;
        if (ce < std::min(e_a, e_b) || ce > std::max(e_a, e_b) || cn < std::min(n_a, n_b) || cn > std::max(n_a, n_b)) {
          continue;
        }
        ++tot;
        vis += visto_[i * k_ + j];
      }
    }
    return tot ? static_cast<double>(vis) / tot : 1.0;
  }

private:
  double e0_ = 0, n0_ = 0, celda_ = 2.0;
  int k_ = 0;
  std::vector<bool> visto_;
};

// Calles del zigzag que todavía no están vistas (fracción de su banda < umbral), en orden de zigzag.
inline std::vector<PuntoPaso> zigzag_pendiente(const MapaCobertura & mapa, double ce, double cn, double lado, double h,
  double solape = 0.2, double umbral = 0.9)
{
  const auto z = zigzag(ce, cn, lado, h, solape);
  const double medio = (1.0 - solape) * huella_ancho(h) / 2;
  std::vector<PuntoPaso> out;
  for (size_t i = 0; i + 1 < z.size(); i += 2) {
    if (mapa.fraccion_banda(z[i].e, z[i + 1].e, z[i].n - medio, z[i].n + medio) < umbral) {
      // Alterna el sentido según el último punto añadido, para no cruzar el cuadrado en vacío.
      const bool invertir = !out.empty() && std::abs(out.back().e - z[i + 1].e) < std::abs(out.back().e - z[i].e);
      out.push_back(invertir ? z[i + 1] : z[i]);
      out.push_back(invertir ? z[i] : z[i + 1]);
    }
  }
  return out;
}

// Longitud de un camino abierto (e0, n0) → pts[orden...] → (ef, nf).
template<typename T>
double longitud_ruta(double e0, double n0, const std::vector<T> & pts, const std::vector<size_t> & orden,
  double ef, double nf)
{
  double l = 0, e = e0, n = n0;
  for (size_t i : orden) {l += std::hypot(pts[i].e - e, pts[i].n - n); e = pts[i].e; n = pts[i].n;}
  return l + std::hypot(ef - e, nf - n);
}

// Orden de visita por vecino más cercano desde (e0, n0). Devuelve los índices.
template<typename T>
std::vector<size_t> orden_vecino(double e0, double n0, const std::vector<T> & pts)
{
  std::vector<size_t> pend(pts.size()), out;
  for (size_t i = 0; i < pts.size(); ++i) {pend[i] = i;}
  double e = e0, n = n0;
  while (!pend.empty()) {
    auto it = std::min_element(pend.begin(), pend.end(), [&](size_t a, size_t b) {
          return std::hypot(pts[a].e - e, pts[a].n - n) < std::hypot(pts[b].e - e, pts[b].n - n);
        });
    out.push_back(*it);
    e = pts[*it].e;
    n = pts[*it].n;
    pend.erase(it);
  }
  return out;
}

}  // namespace rescue

namespace rescue
{
// Mejora 2-opt de un orden de visita con extremos fijos: (e0, n0) al principio y (ef, nf) al final (el barco).
template<typename T>
std::vector<size_t> mejorar_2opt(double e0, double n0, const std::vector<T> & pts, std::vector<size_t> orden,
  double ef, double nf)
{
  bool mejora = true;
  while (mejora) {
    mejora = false;
    for (size_t i = 0; i + 1 < orden.size(); ++i) {
      for (size_t j = i + 1; j < orden.size(); ++j) {
        auto prueba = orden;
        std::reverse(prueba.begin() + i, prueba.begin() + j + 1);
        if (longitud_ruta(e0, n0, pts, prueba, ef, nf) + 1e-9 < longitud_ruta(e0, n0, pts, orden, ef, nf)) {
          orden = prueba;
          mejora = true;
        }
      }
    }
  }
  return orden;
}
}  // namespace rescue
