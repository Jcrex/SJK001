// Evalúa la segmentación sobre las capturas reales, sin ROS ni simulador.
//
//   evaluar_segmentacion <dir_capturas> [dir_salida] [repeticiones]
//
// Lee capturas.csv y verdad.csv (tools/verdad_capturas.py), segmenta cada imagen con la altura
// de su pose, compara con la verdad, mide el tiempo (media de N repeticiones) y, si se da
// dir_salida, guarda cada imagen anotada y resumen.csv.
#include "rescue_drone/evaluacion.hpp"
#include "rescue_drone/segmentacion.hpp"

#include <opencv2/imgcodecs.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <string>

int main(int argc, char ** argv)
{
  if (argc < 2) {
    std::fprintf(stderr, "uso: %s <dir_capturas> [dir_salida] [repeticiones]\n", argv[0]);
    return 2;
  }
  const std::string dir = argv[1];
  const std::string salida = argc > 2 ? argv[2] : "";
  const int reps = argc > 3 ? std::stoi(argv[3]) : 200;

  const auto capturas = rescue::leer_capturas(dir + "/capturas.csv");
  const auto verdad = rescue::leer_verdad(dir + "/verdad.csv");
  const rescue::Segmentador seg;

  std::ofstream resumen;
  if (!salida.empty()) {
    resumen.open(salida + "/resumen.csv");
    resumen << "imagen,altura,enteros,enteros_ok,parciales,parciales_ok,falsos_pos,plataforma,plataforma_ok,"
      "err_plat_px,err_pos_m_max,err_ang_max_deg,manchas,ms_total,ms_hsv,ms_mascaras,ms_componentes,ms_clasificar\n";
  }

  std::printf("%-16s %6s %9s %9s %3s %5s %8s %8s %7s %7s\n", "imagen", "h(m)", "enteros", "parciales", "FP",
    "plat", "err(m)", "ang(°)", "manchas", "ms");
  int tot_ent = 0, tot_ent_ok = 0, tot_par = 0, tot_par_ok = 0, tot_fp = 0, tot_pl = 0, tot_pl_ok = 0;
  double ms_suma = 0, ang_max = 0;
  for (const auto & c : capturas) {
    const cv::Mat img = cv::imread(dir + "/" + c.nombre + ".png");
    if (img.empty()) {std::fprintf(stderr, "falta %s\n", c.nombre.c_str()); continue;}

    rescue::ResultadoSegmentacion r;
    double ms = 0, ms_hsv = 0, ms_mas = 0, ms_comp = 0, ms_cla = 0;
    for (int i = 0; i < reps; ++i) {
      r = seg.procesar(img, c.z);
      ms += r.ms_total; ms_hsv += r.ms_hsv; ms_mas += r.ms_mascaras; ms_comp += r.ms_componentes;
      ms_cla += r.ms_clasificar;
    }
    ms /= reps; ms_hsv /= reps; ms_mas /= reps; ms_comp /= reps; ms_cla /= reps;

    std::vector<rescue::Verdad> v;
    auto rango = verdad.equal_range(c.nombre);
    for (auto it = rango.first; it != rango.second; ++it) {v.push_back(it->second);}
    const auto e = rescue::evaluar_imagen(r, v);
    const double a = e.err_angulo_deg.empty() ? 0.0 :
      *std::max_element(e.err_angulo_deg.begin(), e.err_angulo_deg.end());

    std::printf("%-16s %6.2f %5d/%-3d %5d/%-3d %3d %3d/%-1d %8.2f %8.1f %7zu %7.3f\n", c.nombre.c_str(), c.z,
      e.enteros_encontrados, e.civiles_enteros, e.parciales_encontrados, e.civiles_parciales,
      e.falsos_positivos, e.plataformas_encontradas, e.plataformas, e.err_pos_m_max, a, r.manchas.size(), ms);
    tot_ent += e.civiles_enteros; tot_ent_ok += e.enteros_encontrados;
    tot_par += e.civiles_parciales; tot_par_ok += e.parciales_encontrados;
    tot_fp += e.falsos_positivos; tot_pl += e.plataformas; tot_pl_ok += e.plataformas_encontradas;
    ms_suma += ms; ang_max = std::max(ang_max, a);

    if (!salida.empty()) {
      char txt[64];
      std::snprintf(txt, sizeof(txt), "%s  h=%.1f m", c.nombre.c_str(), c.z);
      cv::imwrite(salida + "/" + c.nombre + "_seg.png", rescue::dibujar_segmentacion(img, r, txt));
      resumen << c.nombre << ',' << c.z << ',' << e.civiles_enteros << ',' << e.enteros_encontrados << ','
              << e.civiles_parciales << ',' << e.parciales_encontrados << ',' << e.falsos_positivos << ','
              << e.plataformas << ',' << e.plataformas_encontradas << ',' << e.err_plataforma_px << ','
              << e.err_pos_m_max << ',' << a << ',' << r.manchas.size() << ',' << ms << ',' << ms_hsv << ','
              << ms_mas << ',' << ms_comp << ',' << ms_cla << '\n';
    }
  }
  std::printf("\nTOTAL  civiles enteros %d/%d  parciales %d/%d  falsos positivos %d  plataforma %d/%d  "
    "error de cabeza máx %.1f°  media %.3f ms/fotograma\n", tot_ent_ok, tot_ent, tot_par_ok, tot_par, tot_fp,
    tot_pl_ok, tot_pl, ang_max, ms_suma / capturas.size());
  return (tot_ent_ok == tot_ent && tot_fp == 0 && tot_pl_ok == tot_pl) ? 0 : 1;
}
