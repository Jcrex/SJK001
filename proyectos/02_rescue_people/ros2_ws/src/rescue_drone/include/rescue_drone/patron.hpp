// Patrones de búsqueda: puntos de paso (E, N) a una altura fija. Sin ROS.
//
// Fase 4: zigzag (lawnmower). Las demás estrategias de PLAN §10 (espiral de Arquímedes ascendente al primer
// contacto, espiral cuadrada, sector) se añaden aquí con la misma interfaz para compararlas.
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
