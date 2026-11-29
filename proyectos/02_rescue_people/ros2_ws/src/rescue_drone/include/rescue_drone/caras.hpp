// Reconocimiento facial en la submatriz de cada civil (Fase 2). Sin ROS.
//
// Para cada mancha de civil:
//   1. recorta alrededor de la cabeza (centroide de la piel, Fase 1);
//   2. en un solo warpAffine la gira con la cabeza arriba, deshace el estiramiento vertical ×1.41 de la
//      textura (escala vertical 0.71) y la amplía hasta que la cara mida `cara_objetivo_px` de ancho;
//   3. pasa el detector con el tamaño de cara acotado: una cascada (Haar del ejercicio por defecto, alt2, LBP)
//      o YuNet (DNN, OpenCV Zoo 2022mar, si el fichero es .onnx; entrada rellenada a múltiplos de 32).
// El detector de imagen entera queda como referencia para comparar.
#pragma once

#include "rescue_drone/segmentacion.hpp"

#include <opencv2/core.hpp>
#include <opencv2/objdetect.hpp>
#include <opencv2/objdetect/face.hpp>

#include <string>
#include <vector>

namespace rescue
{

struct ParamsCaras
{
  std::string cascada = "/resources/exercises/rescue_people/haarcascade_frontalface_default.xml";
  double focal_px = 283.0;
  double ancho_cara_m = 0.40;       // cara en el mundo (Fase 0): 0.40 × 0.81 m, estirada ×1.41
  double alto_cara_m = 0.81;
  double escala_vertical = 0.71;    // deshace el estiramiento: la cara vuelve a ≈ 0.40 × 0.57 m
  double cara_objetivo_px = 48.0;   // ancho de la cara tras ampliar (la ventana de Haar es 24 × 24)
  double ampliacion_max = 6.0;      // no ampliar más (a 12 m haría falta ×5)
  double margen = 2.2;              // lado de la ROI enderezada, en anchos de cara
  double scale_factor = 1.05;
  int min_neighbors = 3;
  double tam_min_rel = 0.6;         // minSize / maxSize respecto a cara_objetivo_px
  double tam_max_rel = 1.6;
  bool ecualizar = true;
};

struct DeteccionCara
{
  bool encontrada = false;
  int candidatos = 0;               // detecciones de la cascada en la ROI
  double puntuacion = 0.0;          // levelWeight de la mejor detección (detectMultiScale3)
  cv::Rect caja_roi;                // en la ROI enderezada
  cv::Point2d centro_imagen;        // centro de la cara en la imagen original
  double ampliacion = 0.0;          // factor aplicado (px de salida por px de entrada, en horizontal)
  double cara_px_original = 0.0;    // ancho esperado de la cara en la imagen original
  double ms = 0.0;
  cv::Mat roi;                      // ROI enderezada en gris (para depurar y guardar)
};

class DetectorCaras
{
public:
  explicit DetectorCaras(ParamsCaras p = {});
  bool cargado() const {return !cascada_.empty() || !yunet_.empty();}
  bool es_yunet() const {return !yunet_.empty();}
  const ParamsCaras & params() const {return p_;}

  // Busca la cara de una mancha de civil a la altura h (m sobre el agua).
  DeteccionCara detectar(const cv::Mat & bgr, const Mancha & m, double altura_m) const;

  // Referencia: la cascada sobre la imagen entera (sin enderezar ni corregir).
  std::vector<cv::Rect> detectar_imagen_entera(const cv::Mat & bgr, double ampliacion = 1.0) const;

private:
  ParamsCaras p_;
  mutable cv::CascadeClassifier cascada_;  // detectMultiScale no es const en OpenCV 4.5
  mutable cv::Ptr<cv::FaceDetectorYN> yunet_;
  // YuNet: caras (x, y, w, h, puntuación) en una imagen BGR cualquiera (la rellena a múltiplos de 32).
  std::vector<std::pair<cv::Rect, double>> detectar_yunet(const cv::Mat & bgr) const;
};

// Dibuja la caja de la cara (en la imagen original) y su puntuación.
void dibujar_cara(cv::Mat & img, const DeteccionCara & d, double altura_m, double focal_px);

}  // namespace rescue
