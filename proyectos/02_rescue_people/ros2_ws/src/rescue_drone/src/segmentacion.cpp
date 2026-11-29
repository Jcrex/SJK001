#include "rescue_drone/segmentacion.hpp"

#include <opencv2/imgproc.hpp>

#include <chrono>
#include <cmath>
#include <cstdio>

namespace rescue
{

namespace
{
using Reloj = std::chrono::steady_clock;

double ms_desde(Reloj::time_point t0)
{
  return std::chrono::duration<double, std::milli>(Reloj::now() - t0).count();
}
}  // namespace

const char * nombre_clase(Clase c)
{
  switch (c) {
    case Clase::Civil: return "civil";
    case Clase::Plataforma: return "plataforma";
    default: return "otro";
  }
}

int ResultadoSegmentacion::contar(Clase c) const
{
  int n = 0;
  for (const auto & m : manchas) {
    n += (m.clase == c);
  }
  return n;
}

Segmentador::Segmentador(ParamsSegmentacion p)
: p_(std::move(p)) {}

double Segmentador::area_civil_px(double altura_m) const
{
  if (altura_m <= 0.0) {return 0.0;}
  const double px_por_m = p_.focal_px / altura_m;
  return p_.area_civil_m2 * px_por_m * px_por_m;
}

ResultadoSegmentacion Segmentador::procesar(const cv::Mat & bgr, double altura_m) const
{
  ResultadoSegmentacion r;
  const auto t_ini = Reloj::now();

  auto t = Reloj::now();
  cv::Mat hsv;
  cv::cvtColor(bgr, hsv, cv::COLOR_BGR2HSV);
  r.ms_hsv = ms_desde(t);

  // 1. Máscaras de color: agua (se invierte), cuerpo, verde y piel.
  t = Reloj::now();
  cv::Mat agua, cuerpo, verde;
  cv::inRange(hsv, p_.agua.bajo, p_.agua.alto, agua);
  cv::inRange(hsv, p_.cuerpo.bajo, p_.cuerpo.alto, cuerpo);
  cv::inRange(hsv, p_.verde.bajo, p_.verde.alto, verde);
  cv::Mat piel_baja, piel_alta, piel;
  cv::inRange(hsv, cv::Scalar(0, p_.s_piel_min, p_.v_piel_min),
    cv::Scalar(p_.h_piel_max, 255, 255), piel_baja);
  cv::inRange(hsv, cv::Scalar(p_.h_piel_min_alto, p_.s_piel_min, p_.v_piel_min),
    cv::Scalar(180, 255, 255), piel_alta);
  cv::bitwise_or(piel_baja, piel_alta, piel);

  cv::bitwise_not(agua, r.mascara_objetos);
  r.frac_agua = static_cast<double>(cv::countNonZero(agua)) / static_cast<double>(agua.total());
  if (p_.kernel_abrir > 1) {
    const cv::Mat k = cv::getStructuringElement(cv::MORPH_RECT, {p_.kernel_abrir, p_.kernel_abrir});
    cv::morphologyEx(r.mascara_objetos, r.mascara_objetos, cv::MORPH_OPEN, k);
  }
  r.ms_mascaras = ms_desde(t);

  // 2. Componentes conexas: cada mancha es una submatriz candidata.
  t = Reloj::now();
  cv::Mat etiquetas, stats, centroides;
  const int n = cv::connectedComponentsWithStats(r.mascara_objetos, etiquetas, stats, centroides, 8, CV_32S);
  r.ms_componentes = ms_desde(t);

  // 3. Medidas de cada mancha (solo dentro de su caja: es donde está el ahorro) y clasificación.
  t = Reloj::now();
  const cv::Rect imagen(0, 0, bgr.cols, bgr.rows);
  for (int i = 1; i < n; ++i) {
    const int area = stats.at<int>(i, cv::CC_STAT_AREA);
    if (area < p_.area_min_px) {continue;}
    Mancha m;
    m.id = i;
    m.area = area;
    m.caja = cv::Rect(stats.at<int>(i, cv::CC_STAT_LEFT), stats.at<int>(i, cv::CC_STAT_TOP),
        stats.at<int>(i, cv::CC_STAT_WIDTH), stats.at<int>(i, cv::CC_STAT_HEIGHT));
    m.centroide = {centroides.at<double>(i, 0), centroides.at<double>(i, 1)};
    m.toca_borde = m.caja.x <= 0 || m.caja.y <= 0 || m.caja.br().x >= bgr.cols || m.caja.br().y >= bgr.rows;
    const int mx = static_cast<int>(std::round(m.caja.width * p_.margen_roi));
    const int my = static_cast<int>(std::round(m.caja.height * p_.margen_roi));
    m.roi = cv::Rect(m.caja.x - mx, m.caja.y - my, m.caja.width + 2 * mx, m.caja.height + 2 * my) & imagen;

    const cv::Mat sel = (etiquetas(m.caja) == i);  // máscara de la mancha dentro de su caja
    cv::Mat tmp;
    cv::bitwise_and(cuerpo(m.caja), sel, tmp);
    m.frac_cuerpo = static_cast<double>(cv::countNonZero(tmp)) / area;
    cv::bitwise_and(verde(m.caja), sel, tmp);
    const int n_verde = cv::countNonZero(tmp);
    m.frac_verde = static_cast<double>(n_verde) / area;
    if (n_verde > 0) {
      const cv::Moments mv = cv::moments(tmp, true);
      m.centro_verde = {m.caja.x + mv.m10 / mv.m00, m.caja.y + mv.m01 / mv.m00};
    }
    cv::bitwise_and(piel(m.caja), sel, tmp);
    const int n_piel = cv::countNonZero(tmp);
    m.frac_piel = static_cast<double>(n_piel) / area;
    if (n_piel >= 3) {
      const cv::Moments mp = cv::moments(tmp, true);
      m.centro_cabeza = {m.caja.x + mp.m10 / mp.m00, m.caja.y + mp.m01 / mp.m00};
      const double dx = m.centro_cabeza.x - m.centroide.x;
      const double dy = m.centro_cabeza.y - m.centroide.y;
      m.tiene_cabeza = std::hypot(dx, dy) > 0.5;
      m.angulo_cabeza = std::atan2(dx, -dy);
    }

    // Orientación del eje largo con los momentos centrales de 2.º orden.
    const cv::Moments mm = cv::moments(sel, true);
    m.angulo_eje = 0.5 * std::atan2(2.0 * mm.mu11, mm.mu20 - mm.mu02);
    std::vector<cv::Point> pts;
    cv::findNonZero(sel, pts);
    const cv::RotatedRect rr = cv::minAreaRect(pts);
    const double lado_l = std::max(rr.size.width, rr.size.height);
    const double lado_c = std::max(1.0f, std::min(rr.size.width, rr.size.height));
    m.alargamiento = lado_l / lado_c;

    clasificar(m, altura_m);
    r.manchas.push_back(m);
  }
  r.ms_clasificar = ms_desde(t);
  r.ms_total = ms_desde(t_ini);
  return r;
}

void Segmentador::clasificar(Mancha & m, double altura_m) const
{
  m.area_esperada = area_civil_px(altura_m);
  if (m.frac_verde >= p_.frac_verde_min) {
    m.clase = Clase::Plataforma;
    return;
  }
  if (m.frac_cuerpo < p_.frac_cuerpo_min) {
    m.clase = Clase::Otro;
    return;
  }
  if (m.area_esperada > 0.0) {
    const double rel = m.area / m.area_esperada;
    // Una mancha cortada por el borde puede ser más pequeña: solo se le exige no ser demasiado grande.
    const bool pequena = rel < p_.area_rel_min && !m.toca_borde;
    if (pequena || rel > p_.area_rel_max) {
      m.clase = Clase::Otro;
      return;
    }
  }
  m.clase = Clase::Civil;
}

cv::Mat dibujar_mascara(const ResultadoSegmentacion & r)
{
  cv::Mat out(r.mascara_objetos.size(), CV_8UC3, cv::Scalar(60, 30, 0));
  out.setTo(cv::Scalar(90, 90, 90), r.mascara_objetos);
  for (const auto & m : r.manchas) {
    const cv::Scalar c = m.clase == Clase::Civil ? cv::Scalar(0, 0, 255) :
      m.clase == Clase::Plataforma ? cv::Scalar(0, 255, 255) : cv::Scalar(160, 160, 160);
    cv::Mat sub = out(m.caja);
    sub.setTo(c, r.mascara_objetos(m.caja));
    cv::rectangle(out, m.roi, c, 1);
  }
  return out;
}

cv::Mat dibujar_segmentacion(const cv::Mat & bgr, const ResultadoSegmentacion & r, const std::string & texto)
{
  cv::Mat out = bgr.clone();
  for (const auto & m : r.manchas) {
    const cv::Scalar color = m.clase == Clase::Civil ? cv::Scalar(0, 0, 255) :
      m.clase == Clase::Plataforma ? cv::Scalar(0, 255, 255) : cv::Scalar(160, 160, 160);
    cv::rectangle(out, m.caja, color, m.clase == Clase::Otro ? 1 : 2);
    if (m.clase == Clase::Civil && m.tiene_cabeza) {
      const cv::Point2d dir(std::sin(m.angulo_cabeza), -std::cos(m.angulo_cabeza));
      const double largo = 0.5 * std::max(m.caja.width, m.caja.height);
      cv::arrowedLine(out, m.centroide, m.centroide + dir * largo, {0, 255, 0}, 1, cv::LINE_AA, 0, 0.3);
      cv::circle(out, m.centro_cabeza, 2, {255, 0, 255}, -1);
    }
    if (m.clase == Clase::Plataforma) {
      cv::drawMarker(out, m.centro_verde, {0, 255, 255}, cv::MARKER_DIAMOND, 10, 2);
    }
  }
  const cv::Point c(out.cols / 2, out.rows / 2);  // vertical del dron
  cv::drawMarker(out, c, {255, 255, 255}, cv::MARKER_CROSS, 12, 1);
  char linea[160];
  std::snprintf(linea, sizeof(linea), "civiles %d  plat %d  otros %d  %.2f ms",
    r.contar(Clase::Civil), r.contar(Clase::Plataforma), r.contar(Clase::Otro), r.ms_total);
  cv::putText(out, linea, {4, out.rows - 6}, cv::FONT_HERSHEY_PLAIN, 0.9, {255, 255, 255}, 1, cv::LINE_AA);
  if (!texto.empty()) {
    cv::putText(out, texto, {4, 12}, cv::FONT_HERSHEY_PLAIN, 0.9, {255, 255, 255}, 1, cv::LINE_AA);
  }
  return out;
}

}  // namespace rescue
