#include "rescue_drone/percepcion.hpp"

#include <opencv2/imgproc.hpp>

#include <chrono>
#include <filesystem>

namespace rescue
{

Percepcion::Percepcion(ParamsPercepcion p)
: p_(std::move(p)), seg_([&] {
      auto s = p_.segmentacion;
      s.focal_px = p_.camara.f;
      return s;
    }()), registro_(p_.registro)
{
  for (const auto & c : p_.cascadas) {
    ParamsCaras pc;
    pc.cascada = c;
    pc.focal_px = p_.camara.f;
    detectores_.emplace_back(pc);
    nombres_.push_back(std::filesystem::path(c).stem().string());
  }
}

ResultadoFotograma Percepcion::procesar(const cv::Mat & bgr, const PoseDron & pose, double t)
{
  ResultadoFotograma r;
  r.seg = seg_.procesar(bgr, pose.z);

  for (const auto & m : r.seg.manchas) {
    if (m.clase == Clase::Plataforma && m.frac_verde > 0.0) {
      r.plataforma = true;
      r.plataforma_px = m.centro_verde;
      r.plataforma_en = pixel_a_en(m.centro_verde.x, m.centro_verde.y, pose, p_.camara, p_.z_plataforma);
      break;
    }
  }

  r.caras_buscadas = p_.caras_cada_n > 0 && (n_++ % p_.caras_cada_n) == 0 && !detectores_.empty();
  if (!r.caras_buscadas) {return r;}

  const auto t0 = std::chrono::steady_clock::now();
  for (const auto & m : r.seg.manchas) {
    if (m.clase != Clase::Civil || m.toca_borde) {continue;}
    std::vector<DeteccionCara> por_cascada;
    for (const auto & det : detectores_) {por_cascada.push_back(det.detectar(bgr, m, pose.z));}
    const auto & d = por_cascada.at(std::min<size_t>(p_.cascada_registro, por_cascada.size() - 1));
    // Observación: la cara si la hay; si no, la cabeza (centroide de la piel).
    const cv::Point2d px = d.encontrada ? d.centro_imagen : m.centro_cabeza;
    const auto en = pixel_a_en(px.x, px.y, pose, p_.camara);
    r.observaciones.push_back({t, en.e, en.n, d.encontrada, px.x, px.y, pose.z});
    r.caras.push_back(d);
    r.id_mancha_cara.push_back(m.id);
    r.caras_por_cascada.push_back(std::move(por_cascada));
  }
  r.nuevos_confirmados = registro_.actualizar(r.observaciones);
  r.ms_caras = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  return r;
}

cv::Mat Percepcion::dibujar(const cv::Mat & bgr, const ResultadoFotograma & r, const PoseDron & pose,
  const std::string & texto) const
{
  cv::Mat out = dibujar_segmentacion(bgr, r.seg, texto);
  for (const auto & d : r.caras) {dibujar_cara(out, d, pose.z, p_.camara.f);}
  for (const auto & c : registro_.civiles()) {
    if (!c.confirmado) {continue;}
    double u, v;
    en_a_pixel(c.e, c.n, pose, p_.camara, u, v);
    if (u < -20 || v < -20 || u > bgr.cols + 20 || v > bgr.rows + 20) {continue;}
    const int rad = static_cast<int>(std::max(6.0, 0.35 * p_.camara.f / std::max(pose.z, 0.5)));
    cv::circle(out, {static_cast<int>(u), static_cast<int>(v)}, rad, {0, 200, 0}, 2, cv::LINE_AA);
    cv::putText(out, "#" + std::to_string(c.id), {static_cast<int>(u) + rad, static_cast<int>(v) + rad},
      cv::FONT_HERSHEY_SIMPLEX, 0.45, {0, 255, 0}, 1, cv::LINE_AA);
  }
  return out;
}

}  // namespace rescue
