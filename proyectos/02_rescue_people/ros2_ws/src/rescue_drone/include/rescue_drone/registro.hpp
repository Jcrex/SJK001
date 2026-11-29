// Registro de civiles sin repetir (Fase 2–3). Sin ROS.
//
// Cada fotograma aporta observaciones: una por civil entero visto, con la posición (E, N) de su cabeza
// (la de la cara si la cascada la encontró) y si hubo cara. Cada observación se asocia al civil
// registrado más cercano a menos de `radio_asociacion_m` (la separación mínima entre civiles es 4.24 m);
// si no hay ninguno, se crea uno nuevo. Un civil queda CONFIRMADO cuando tiene `votos_k` caras en sus
// últimas `votos_n` observaciones, y ya no se desconfirma. Solo cuentan los confirmados.
//
// GPS: origen en el barco (40°16'48.2" N, 3°49'03.5" W), earth = ENU local (GeographicLib::LocalCartesian).
#pragma once

#include <deque>
#include <string>
#include <vector>

namespace rescue
{

struct ParamsRegistro
{
  double radio_asociacion_m = 1.5;
  int votos_k = 3;
  int votos_n = 5;
  double lat0 = 40.0 + 16.0 / 60 + 48.2 / 3600;     // barco
  double lon0 = -(3.0 + 49.0 / 60 + 3.5 / 3600);
};

struct Observacion
{
  double t = 0.0;
  double e = 0.0, n = 0.0;   // cabeza (o cara) en earth
  bool cara = false;
  double u = 0.0, v = 0.0;   // píxel de la cabeza en la imagen
  double altura = 0.0;
};

struct Civil
{
  int id = 0;                 // orden de confirmación (0 = aún no confirmado)
  int pista = 0;              // identificador interno de la pista
  double e = 0.0, n = 0.0;    // media de las posiciones con cara (o de todas si aún no hay caras)
  int observaciones = 0;
  int caras = 0;
  std::deque<bool> ultimos;   // votos recientes
  bool confirmado = false;
  // Datos del momento de la confirmación (lo que pide el enunciado: cámara y GPS).
  double t_confirmacion = 0.0;
  double u_confirmacion = 0.0, v_confirmacion = 0.0, altura_confirmacion = 0.0;
  double lat = 0.0, lon = 0.0;
};

class RegistroCiviles
{
public:
  explicit RegistroCiviles(ParamsRegistro p = {});

  // Añade las observaciones de un fotograma. Devuelve los índices (en civiles()) de los recién confirmados.
  std::vector<size_t> actualizar(const std::vector<Observacion> & obs);

  const std::vector<Civil> & civiles() const {return civiles_;}
  int confirmados() const {return n_confirmados_;}

  // earth (E, N) ↔ GPS con origen en el barco.
  void a_gps(double e, double n, double & lat, double & lon) const;
  static std::string gps_dms(double lat, double lon);

  // Informe de la misión: un civil confirmado por línea (CSV con cabecera).
  std::string informe_csv() const;

private:
  ParamsRegistro p_;
  std::vector<Civil> civiles_;
  int n_confirmados_ = 0;
  int n_pistas_ = 0;
};

}  // namespace rescue
