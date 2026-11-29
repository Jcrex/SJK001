// Evaluación de la segmentación contra la verdad de referencia de las capturas
// (datos/capturas/capturas.csv y verdad.csv, generados por tools/verdad_capturas.py).
// La verdad sale de las posiciones del .world: solo se usa para medir, nunca dentro de la misión.
#pragma once

#include "rescue_drone/segmentacion.hpp"

#include <map>
#include <string>
#include <vector>

namespace rescue
{

struct Captura
{
  std::string nombre;
  double e = 0, n = 0, z = 0, roll = 0, pitch = 0, yaw = 0;
};

struct Verdad
{
  std::string nombre;
  std::string tipo;   // "civil" o "plataforma"
  int id = 0;
  double u = 0, v = 0, u_cab = 0, v_cab = 0;
  std::string vis;    // "entero" o "parcial"
  double px_por_m = 0;
};

std::vector<Captura> leer_capturas(const std::string & csv);
std::multimap<std::string, Verdad> leer_verdad(const std::string & csv);

struct EvalImagen
{
  int civiles_enteros = 0;       // civiles enteros en la verdad
  int enteros_encontrados = 0;
  int civiles_parciales = 0;
  int parciales_encontrados = 0;
  int falsos_positivos = 0;      // manchas "civil" sin civil real cerca
  int fragmentos_borde = 0;      // trozos extra de un civil cortado por el borde (no son falsos positivos)
  int plataformas = 0;           // plataformas en la verdad
  int plataformas_encontradas = 0;
  double err_pos_px_max = 0;     // centroide de la mancha frente al centro del civil
  double err_pos_m_max = 0;
  std::vector<double> err_angulo_deg;  // error de la dirección de la cabeza (civiles enteros)
  double err_plataforma_px = -1;
};

// Empareja manchas y verdad: un civil cuenta como encontrado si hay una mancha "civil" a menos de
// tol_m metros de su centro.
EvalImagen evaluar_imagen(const ResultadoSegmentacion & r, const std::vector<Verdad> & verdad,
  double tol_m = 0.9);

}  // namespace rescue
