#include "rescue_drone/caras.hpp"

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>

namespace rescue
{

DetectorCaras::DetectorCaras(ParamsCaras p)
: p_(std::move(p))
{
  const std::string ext = p_.cascada.size() > 5 ? p_.cascada.substr(p_.cascada.size() - 5) : "";
  if (ext == ".onnx") {
    yunet_ = cv::FaceDetectorYN::create(p_.cascada, "", {320, 320}, 0.6f, 0.3f, 20);
  } else {
    cascada_.load(p_.cascada);
  }
}

std::vector<std::pair<cv::Rect, double>> DetectorCaras::detectar_yunet(const cv::Mat & bgr) const
{
  const int W = (bgr.cols + 31) / 32 * 32, H = (bgr.rows + 31) / 32 * 32;
  cv::Mat entrada;
  cv::copyMakeBorder(bgr, entrada, 0, H - bgr.rows, 0, W - bgr.cols, cv::BORDER_REPLICATE);
  yunet_->setInputSize({W, H});
  cv::Mat caras;
  yunet_->detect(entrada, caras);
  std::vector<std::pair<cv::Rect, double>> out;
  for (int i = 0; i < caras.rows; ++i) {
    out.push_back({cv::Rect(static_cast<int>(caras.at<float>(i, 0)), static_cast<int>(caras.at<float>(i, 1)),
      static_cast<int>(caras.at<float>(i, 2)), static_cast<int>(caras.at<float>(i, 3))), caras.at<float>(i, 14)});
  }
  return out;
}

DeteccionCara DetectorCaras::detectar(const cv::Mat & bgr, const Mancha & m, double altura_m) const
{
  const auto t0 = std::chrono::steady_clock::now();
  DeteccionCara d;
  if (!cargado() || altura_m <= 0.0 || !m.tiene_cabeza) {return d;}

  const double px_por_m = p_.focal_px / altura_m;
  d.cara_px_original = p_.ancho_cara_m * px_por_m;
  const double s = std::min(p_.ampliacion_max, p_.cara_objetivo_px / d.cara_px_original);
  d.ampliacion = s;
  const double sy = s * p_.escala_vertical;

  // ROI de salida: margen × ancho de cara en horizontal; en vertical, la cara corregida es 0.57/0.40 más alta.
  const double cara_w = d.cara_px_original * s;
  const double cara_h = p_.alto_cara_m * px_por_m * sy;
  const int W = std::max(24, static_cast<int>(std::lround(p_.margen * cara_w)));
  const int H = std::max(24, static_cast<int>(std::lround(p_.margen * cara_h)));

  // Afín: llevar el centro de la cabeza al centro de la salida, girar para que la cabeza quede
  // arriba y escalar (s, sy). angulo_cabeza es horario en pantalla desde "arriba"; para enderezar,
  // se gira la imagen ese ángulo en sentido antihorario.
  const double a = m.angulo_cabeza;
  const double c = std::cos(a), sn = std::sin(a);
  // Rotación antihoraria en pantalla (y hacia abajo): [c  s; -s  c]
  cv::Matx23d M(s * c, s * sn, 0.0,
    -sy * sn, sy * c, 0.0);
  const cv::Point2d o = m.centro_cabeza;
  M(0, 2) = W / 2.0 - (M(0, 0) * o.x + M(0, 1) * o.y);
  M(1, 2) = H / 2.0 - (M(1, 0) * o.x + M(1, 1) * o.y);

  std::vector<cv::Rect> cajas;
  std::vector<double> pesos;
  const int tmin = static_cast<int>(p_.tam_min_rel * p_.cara_objetivo_px);
  const int tmax = static_cast<int>(p_.tam_max_rel * p_.cara_objetivo_px);
  if (es_yunet()) {
    // YuNet trabaja en color: se endereza la imagen BGR y se filtran las caras por tamaño.
    cv::Mat roi_bgr;
    cv::warpAffine(bgr, roi_bgr, M, {W, H}, cv::INTER_CUBIC, cv::BORDER_REPLICATE);
    cv::cvtColor(roi_bgr, d.roi, cv::COLOR_BGR2GRAY);
    for (const auto & [caja, punt] : detectar_yunet(roi_bgr)) {
      if (caja.width >= tmin && caja.width <= tmax) {cajas.push_back(caja); pesos.push_back(punt);}
    }
  } else {
    cv::Mat gris;
    cv::cvtColor(bgr, gris, cv::COLOR_BGR2GRAY);
    cv::warpAffine(gris, d.roi, M, {W, H}, cv::INTER_CUBIC, cv::BORDER_REPLICATE);
    cv::Mat entrada = d.roi;
    if (p_.ecualizar) {cv::equalizeHist(d.roi, entrada);}
    std::vector<int> niveles;
    cascada_.detectMultiScale(entrada, cajas, niveles, pesos, p_.scale_factor, p_.min_neighbors, 0,
      {tmin, tmin}, {tmax, tmax}, true);
  }
  d.candidatos = static_cast<int>(cajas.size());
  if (!cajas.empty()) {
    // La más cercana al centro de la ROI (donde está la cabeza), desempatando por peso.
    size_t mejor = 0;
    double mejor_coste = 1e18;
    for (size_t i = 0; i < cajas.size(); ++i) {
      const cv::Point2d cc(cajas[i].x + cajas[i].width / 2.0, cajas[i].y + cajas[i].height / 2.0);
      const double dist = std::hypot(cc.x - W / 2.0, cc.y - H / 2.0) / cara_w;
      const double coste = dist - 0.1 * (i < pesos.size() ? pesos[i] : 0.0);
      if (coste < mejor_coste) {mejor_coste = coste; mejor = i;}
    }
    d.encontrada = true;
    d.caja_roi = cajas[mejor];
    d.puntuacion = mejor < pesos.size() ? pesos[mejor] : 0.0;
    cv::Matx23d Minv;
    cv::invertAffineTransform(M, Minv);
    const cv::Point2d cr(d.caja_roi.x + d.caja_roi.width / 2.0, d.caja_roi.y + d.caja_roi.height / 2.0);
    d.centro_imagen = {Minv(0, 0) * cr.x + Minv(0, 1) * cr.y + Minv(0, 2),
      Minv(1, 0) * cr.x + Minv(1, 1) * cr.y + Minv(1, 2)};
  }
  d.ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  return d;
}

std::vector<cv::Rect> DetectorCaras::detectar_imagen_entera(const cv::Mat & bgr, double ampliacion) const
{
  std::vector<cv::Rect> cajas;
  if (!cargado()) {return cajas;}
  if (es_yunet()) {  // YuNet no necesita ampliar ni ecualizar
    for (const auto & cp : detectar_yunet(bgr)) {cajas.push_back(cp.first);}
    return cajas;
  }
  cv::Mat gris;
  cv::cvtColor(bgr, gris, cv::COLOR_BGR2GRAY);
  if (ampliacion != 1.0) {cv::resize(gris, gris, {}, ampliacion, ampliacion, cv::INTER_CUBIC);}
  cv::equalizeHist(gris, gris);
  cascada_.detectMultiScale(gris, cajas, p_.scale_factor, p_.min_neighbors, 0, {16, 16});
  for (auto & c : cajas) {
    c = cv::Rect(static_cast<int>(c.x / ampliacion), static_cast<int>(c.y / ampliacion),
        static_cast<int>(c.width / ampliacion), static_cast<int>(c.height / ampliacion));
  }
  return cajas;
}

void dibujar_cara(cv::Mat & img, const DeteccionCara & d, double altura_m, double focal_px)
{
  if (!d.encontrada) {return;}
  const double r = 0.5 * 0.40 * focal_px / std::max(altura_m, 0.1);
  cv::circle(img, d.centro_imagen, static_cast<int>(std::max(3.0, r)), {0, 255, 0}, 2, cv::LINE_AA);
  char t[32];
  std::snprintf(t, sizeof(t), "CARA %.1f", d.puntuacion);
  cv::putText(img, t, d.centro_imagen + cv::Point2d(r + 2, -2), cv::FONT_HERSHEY_PLAIN, 0.9, {0, 255, 0}, 1,
    cv::LINE_AA);
}

}  // namespace rescue
