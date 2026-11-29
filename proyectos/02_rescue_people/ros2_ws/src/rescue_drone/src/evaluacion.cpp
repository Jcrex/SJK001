#include "rescue_drone/evaluacion.hpp"

#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace rescue
{

namespace
{
std::vector<std::string> campos(const std::string & linea)
{
  std::vector<std::string> out;
  std::stringstream ss(linea);
  std::string c;
  while (std::getline(ss, c, ',')) {out.push_back(c);}
  return out;
}

std::vector<std::vector<std::string>> leer_csv(const std::string & ruta)
{
  std::ifstream f(ruta);
  if (!f) {throw std::runtime_error("no se puede abrir " + ruta);}
  std::vector<std::vector<std::string>> filas;
  std::string linea;
  std::getline(f, linea);  // cabecera
  while (std::getline(f, linea)) {
    if (!linea.empty()) {filas.push_back(campos(linea));}
  }
  return filas;
}

double angulo_deg(double a)
{
  return std::abs(std::remainder(a, 2 * M_PI)) * 180.0 / M_PI;
}
}  // namespace

std::vector<Captura> leer_capturas(const std::string & csv)
{
  std::vector<Captura> out;
  for (const auto & c : leer_csv(csv)) {
    out.push_back({c.at(0), std::stod(c.at(1)), std::stod(c.at(2)), std::stod(c.at(3)),
        std::stod(c.at(4)), std::stod(c.at(5)), std::stod(c.at(6))});
  }
  return out;
}

std::multimap<std::string, Verdad> leer_verdad(const std::string & csv)
{
  std::multimap<std::string, Verdad> out;
  for (const auto & c : leer_csv(csv)) {
    Verdad v{c.at(0), c.at(1), std::stoi(c.at(2)), std::stod(c.at(3)), std::stod(c.at(4)),
      std::stod(c.at(5)), std::stod(c.at(6)), c.at(7), std::stod(c.at(8))};
    out.emplace(v.nombre, v);
  }
  return out;
}

EvalImagen evaluar_imagen(const ResultadoSegmentacion & r, const std::vector<Verdad> & verdad, double tol_m)
{
  EvalImagen e;
  std::vector<bool> usada(r.manchas.size(), false);
  for (const auto & v : verdad) {
    if (v.tipo == "plataforma") {
      ++e.plataformas;
      for (const auto & m : r.manchas) {
        if (m.clase == Clase::Plataforma) {
          ++e.plataformas_encontradas;
          e.err_plataforma_px = std::hypot(m.centro_verde.x - v.u, m.centro_verde.y - v.v);
          break;
        }
      }
      continue;
    }
    const bool entero = v.vis == "entero";
    (entero ? e.civiles_enteros : e.civiles_parciales)++;
    // Un civil cortado por el borde deja ver solo una parte: su mancha puede caer hasta a
    // la semidiagonal del plano (1.68 m) de su centro real.
    const double tol_px = (entero ? tol_m : 1.8) * v.px_por_m;
    int mejor = -1;
    double d_mejor = tol_px;
    for (size_t i = 0; i < r.manchas.size(); ++i) {
      const auto & m = r.manchas[i];
      if (m.clase != Clase::Civil || usada[i]) {continue;}
      const double d = std::hypot(m.centroide.x - v.u, m.centroide.y - v.v);
      if (d < d_mejor) {d_mejor = d; mejor = static_cast<int>(i);}
    }
    if (mejor < 0) {continue;}
    usada[mejor] = true;
    (entero ? e.enteros_encontrados : e.parciales_encontrados)++;
    if (entero) {
      e.err_pos_px_max = std::max(e.err_pos_px_max, d_mejor);
      e.err_pos_m_max = std::max(e.err_pos_m_max, d_mejor / v.px_por_m);
      const auto & m = r.manchas[mejor];
      if (m.tiene_cabeza) {
        const double real = std::atan2(v.u_cab - v.u, -(v.v_cab - v.v));
        e.err_angulo_deg.push_back(angulo_deg(m.angulo_cabeza - real));
      } else {
        e.err_angulo_deg.push_back(180.0);
      }
    }
  }
  for (size_t i = 0; i < r.manchas.size(); ++i) {
    const auto & m = r.manchas[i];
    if (m.clase != Clase::Civil || usada[i]) {continue;}
    // Un civil cortado por el borde puede partirse en varias manchas: los trozos de más que tocan el
    // borde cerca de un civil parcial son fragmentos; la misión los junta al acercarse.
    bool fragmento = false;
    for (const auto & v : verdad) {
      if (m.toca_borde && v.tipo == "civil" && v.vis == "parcial" &&
        std::hypot(m.centroide.x - v.u, m.centroide.y - v.v) < 1.8 * v.px_por_m)
      {
        fragmento = true;
        break;
      }
    }
    (fragmento ? e.fragmentos_borde : e.falsos_positivos)++;
  }
  return e;
}

}  // namespace rescue
