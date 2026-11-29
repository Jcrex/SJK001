// Segmentación de la imagen ventral: quitar el agua y quedarse con las manchas (submatrices)
// que pueden ser civiles o la plataforma del barco. Sin ROS: solo OpenCV.
//
// Colores medidos en la Fase 0 (HSV de OpenCV, docs/ENTORNO.md §2.1):
//   agua   H 102 (95–110), S 89–112, V 131–142
//   cuerpo H 60,           S 24–26,  V 112–130   (gris verdoso; el barco es gris neutro S≈0 y oscuro)
//   cara   H 16–20,        S ~100,   V 80–110
//   plataforma H 60, S alta, V alta
#pragma once

#include <opencv2/core.hpp>

#include <string>
#include <vector>

namespace rescue
{

struct RangoHSV
{
  cv::Scalar bajo;
  cv::Scalar alto;
};

struct ParamsSegmentacion
{
  RangoHSV agua{{95, 80, 115}, {110, 125, 155}};
  RangoHSV cuerpo{{50, 15, 90}, {70, 45, 170}};
  RangoHSV verde{{45, 120, 50}, {75, 255, 255}};
  // Piel y pelo: tono cálido (H ≤ h_piel_max o H ≥ h_piel_min_alto) con algo de saturación.
  int h_piel_max = 35;
  int h_piel_min_alto = 170;
  int s_piel_min = 40;
  int v_piel_min = 30;

  double focal_px = 283.0;       // medida en la Fase 0 (calculada: 282.8)
  double area_civil_m2 = 1.95;   // parte opaca del plano de 1.5 × 3 m
  double area_rel_min = 0.35;    // tolerancia sobre el área esperada a la altura h
  double area_rel_max = 2.2;
  double frac_cuerpo_min = 0.35; // fracción de la mancha con color de cuerpo
  double frac_verde_min = 0.05;  // fracción verde para ser el barco o la plataforma
  int area_min_px = 15;          // por debajo, ruido
  int kernel_abrir = 3;          // apertura de la máscara "no agua" (0 = sin apertura)
  double margen_roi = 0.2;       // margen de la ROI alrededor de la caja
};

enum class Clase { Civil, Plataforma, Otro };

const char * nombre_clase(Clase c);

struct Mancha
{
  int id = 0;
  Clase clase = Clase::Otro;
  cv::Rect caja;                // caja de la mancha
  cv::Rect roi;                 // caja con margen, recortada a la imagen
  int area = 0;                 // píxeles
  double area_esperada = 0.0;   // píxeles de un civil a esta altura (0 si no hay altura)
  cv::Point2d centroide;
  double angulo_eje = 0.0;      // eje largo (momentos de 2.º orden), rad, en [-pi/2, pi/2)
  double alargamiento = 1.0;    // lado largo / lado corto de minAreaRect
  double frac_cuerpo = 0.0;
  double frac_piel = 0.0;
  double frac_verde = 0.0;
  bool tiene_cabeza = false;
  cv::Point2d centro_cabeza;    // centroide de piel y pelo
  // Dirección centroide → cabeza en la imagen: 0 = cabeza arriba, +pi/2 = a la derecha
  // (sentido horario visto en pantalla), en (-pi, pi].
  double angulo_cabeza = 0.0;
  cv::Point2d centro_verde;     // centroide del verde (plataforma)
  bool toca_borde = false;
};

struct ResultadoSegmentacion
{
  cv::Mat mascara_objetos;      // CV_8U: 255 donde no hay agua (tras la apertura)
  std::vector<Mancha> manchas;  // todas las manchas ≥ area_min_px, con su clase
  double frac_agua = 0.0;
  double ms_hsv = 0.0;
  double ms_mascaras = 0.0;
  double ms_componentes = 0.0;
  double ms_clasificar = 0.0;
  double ms_total = 0.0;

  int contar(Clase c) const;
};

class Segmentador
{
public:
  explicit Segmentador(ParamsSegmentacion p = {});

  // altura_m: altura de la cámara sobre el agua (z de earth). Si es <= 0, no se filtra por área.
  ResultadoSegmentacion procesar(const cv::Mat & bgr, double altura_m) const;

  // Área en píxeles que ocupa un civil a la altura dada.
  double area_civil_px(double altura_m) const;

  const ParamsSegmentacion & params() const {return p_;}

private:
  void clasificar(Mancha & m, double altura_m) const;
  ParamsSegmentacion p_;
};

// Máscara coloreada por clase para el panel izquierdo de la web: agua azul oscuro, sin clasificar gris,
// civil rojo, plataforma amarillo, otro gris claro; la ROI de cada mancha recuadrada.
cv::Mat dibujar_mascara(const ResultadoSegmentacion & r);

// Dibuja la segmentación sobre la imagen: contornos por clase, cabeza, centro de la imagen (vertical del dron).
cv::Mat dibujar_segmentacion(const cv::Mat & bgr, const ResultadoSegmentacion & r, const std::string & texto = "");

}  // namespace rescue
