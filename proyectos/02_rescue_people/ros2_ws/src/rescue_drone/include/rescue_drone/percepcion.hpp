// Percepción de un fotograma completo (Fases 1–2 juntas), sin ROS:
// segmentación → cara en cada civil entero (cada `caras_cada_n` fotogramas) → registro sin repetir,
// y la plataforma verde del barco en (E, N) para el aterrizaje.
#pragma once

#include "rescue_drone/caras.hpp"
#include "rescue_drone/proyeccion.hpp"
#include "rescue_drone/registro.hpp"
#include "rescue_drone/segmentacion.hpp"

#include <opencv2/core.hpp>

#include <string>
#include <vector>

namespace rescue
{

struct ParamsPercepcion
{
  Camara camara;
  ParamsSegmentacion segmentacion;
  ParamsRegistro registro;
  // Cascadas (la primera vota en el registro salvo que se cambie `cascada_registro`).
  std::vector<std::string> cascadas{
    "/resources/exercises/rescue_people/haarcascade_frontalface_default.xml"};
  int cascada_registro = 0;
  int caras_cada_n = 2;
  double z_plataforma = 1.35;   // superficie de la plataforma verde
};

struct ResultadoFotograma
{
  ResultadoSegmentacion seg;
  bool caras_buscadas = false;
  std::vector<DeteccionCara> caras;        // de la cascada del registro, una por civil entero
  std::vector<std::vector<DeteccionCara>> caras_por_cascada;  // [civil][cascada]
  std::vector<int> id_mancha_cara;         // id de mancha de cada entrada de `caras`
  std::vector<Observacion> observaciones;
  std::vector<size_t> nuevos_confirmados;  // índices en registro().civiles()
  bool plataforma = false;
  cv::Point2d plataforma_px;
  PuntoEN plataforma_en;
  double ms_caras = 0.0;
};

class Percepcion
{
public:
  explicit Percepcion(ParamsPercepcion p = {});

  ResultadoFotograma procesar(const cv::Mat & bgr, const PoseDron & pose, double t);

  const RegistroCiviles & registro() const {return registro_;}
  const ParamsPercepcion & params() const {return p_;}
  const std::vector<std::string> & nombres_cascadas() const {return nombres_;}

  // Imagen anotada para la web: segmentación, caras, civiles confirmados fijos y un texto.
  cv::Mat dibujar(const cv::Mat & bgr, const ResultadoFotograma & r, const PoseDron & pose,
    const std::string & texto) const;

private:
  ParamsPercepcion p_;
  Segmentador seg_;
  std::vector<DetectorCaras> detectores_;
  std::vector<std::string> nombres_;
  RegistroCiviles registro_;
  long n_ = 0;
};

}  // namespace rescue
