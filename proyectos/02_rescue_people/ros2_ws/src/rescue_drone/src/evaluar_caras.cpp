// Evalúa el reconocimiento facial (Fase 2) sobre capturas con verdad, sin ROS ni simulador.
//
//   evaluar_caras <dir_salida> <cascada1[,cascada2,...]> <dir_capturas1> [dir_capturas2 ...]
//
// Para cada civil entero de la verdad que la segmentación encuentra, pasa cada cascada:
//   - en la ROI enderezada y corregida (método de la Fase 2);
//   - en la imagen entera (referencia), contando aciertos y falsos positivos.
// Escribe <dir_salida>/caras.csv (una fila por civil y cascada), referencia.csv y las ROIs enderezadas.
#include "rescue_drone/caras.hpp"
#include "rescue_drone/evaluacion.hpp"
#include "rescue_drone/segmentacion.hpp"

#include <opencv2/imgcodecs.hpp>

#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

namespace
{
std::vector<std::string> separar(const std::string & s)
{
  std::vector<std::string> out;
  std::stringstream ss(s);
  std::string c;
  while (std::getline(ss, c, ',')) {out.push_back(c);}
  return out;
}

std::string corto(const std::string & ruta)
{
  return fs::path(ruta).stem().string();
}

int tramo(double h)  // tramo de altura para el resumen: 3,4,5,6,8,10,12,15,20
{
  for (int t : {3, 4, 5, 6, 8, 10, 12, 15, 20}) {
    if (h < t + 0.75) {return t;}
  }
  return 25;
}
}  // namespace

int main(int argc, char ** argv)
{
  if (argc < 4) {
    std::fprintf(stderr, "uso: %s <dir_salida> <cascada1[,cascada2]> <dir_capturas> [...]\n", argv[0]);
    return 2;
  }
  const std::string salida = argv[1];
  fs::create_directories(salida + "/rois");
  std::vector<rescue::DetectorCaras> detectores;
  for (const auto & c : separar(argv[2])) {
    rescue::ParamsCaras p;
    p.cascada = c;
    detectores.emplace_back(p);
    if (!detectores.back().cargado()) {std::fprintf(stderr, "no se pudo cargar %s\n", c.c_str()); return 2;}
  }
  const rescue::Segmentador seg;

  std::ofstream f(salida + "/caras.csv");
  f << "conjunto,imagen,civil,cascada,altura,cara_px,ampliacion,encontrada,candidatos,puntuacion,err_m,ms,"
       "neg_piernas,neg_agua\n";
  std::ofstream fr(salida + "/referencia.csv");
  fr << "conjunto,imagen,cascada,altura,caras_reales,aciertos,falsos\n";

  // [cascada][tramo] → (intentos, aciertos, falsos en ROI) ; referencia: aciertos, reales, falsos
  std::map<std::string, std::map<int, std::array<int, 3>>> res;
  // Controles negativos: [cascada][tramo] → (ROIs de piernas, disparos, ROIs de agua, disparos)
  std::map<std::string, std::map<int, std::array<int, 4>>> neg;
  std::map<std::string, std::map<int, std::array<int, 3>>> ref;
  std::map<std::string, double> ms_suma;
  std::map<std::string, int> ms_n;

  for (int a = 3; a < argc; ++a) {
    const std::string dir = argv[a];
    const std::string conjunto = fs::path(dir).filename().string();
    const auto capturas = rescue::leer_capturas(dir + "/capturas.csv");
    const auto verdad = rescue::leer_verdad(dir + "/verdad.csv");
    for (const auto & cap : capturas) {
      const cv::Mat img = cv::imread(dir + "/" + cap.nombre + ".png");
      if (img.empty()) {continue;}
      const auto r = seg.procesar(img, cap.z);
      std::vector<rescue::Verdad> enteros;
      auto rango = verdad.equal_range(cap.nombre);
      for (auto it = rango.first; it != rango.second; ++it) {
        if (it->second.tipo == "civil" && it->second.vis == "entero") {enteros.push_back(it->second);}
      }
      const int t = tramo(cap.z);

      for (const auto & det : detectores) {
        const std::string nc = corto(det.params().cascada);
        // Referencia: imagen entera, ampliada ×2 (en la Fase 0, ×1 no encontraba nada).
        const auto cajas = det.detectar_imagen_entera(img, 2.0);
        int aciertos = 0, falsos = 0;
        for (const auto & c : cajas) {
          const cv::Point2d cc(c.x + c.width / 2.0, c.y + c.height / 2.0);
          bool ok = false;
          for (const auto & v : enteros) {
            ok |= std::hypot(cc.x - v.u_cab, cc.y - v.v_cab) < 0.5 * v.px_por_m;
          }
          (ok ? aciertos : falsos)++;
        }
        fr << conjunto << ',' << cap.nombre << ',' << nc << ',' << cap.z << ',' << enteros.size() << ','
           << aciertos << ',' << falsos << '\n';
        auto & rf = ref[nc][t];
        rf[0] += std::min<int>(aciertos, enteros.size()); rf[1] += enteros.size(); rf[2] += falsos;

        // Método de la Fase 2: cada civil entero que la segmentación ha encontrado.
        for (const auto & v : enteros) {
          const rescue::Mancha * mejor = nullptr;
          double dmin = 0.9 * v.px_por_m;
          for (const auto & m : r.manchas) {
            const double dd = std::hypot(m.centroide.x - v.u, m.centroide.y - v.v);
            if (m.clase == rescue::Clase::Civil && dd < dmin) {dmin = dd; mejor = &m;}
          }
          if (!mejor) {continue;}
          const auto d = det.detectar(img, *mejor, cap.z);
          double err = -1;
          if (d.encontrada) {err = std::hypot(d.centro_imagen.x - v.u_cab, d.centro_imagen.y - v.v_cab) / v.px_por_m;}
          // Una "cara" a más de 0.5 m de la cabeza real es un falso positivo dentro de la ROI.
          const bool acierto = d.encontrada && err < 0.5;
          // Controles negativos con la misma geometría: (1) las piernas: la ROI centrada en el extremo
          // opuesto del cuerpo; (2) agua: la ROI desplazada a una zona sin manchas.
          rescue::Mancha piernas = *mejor;
          piernas.centro_cabeza = 2.0 * mejor->centroide - mejor->centro_cabeza;
          const bool dispara_piernas = det.detectar(img, piernas, cap.z).encontrada;
          int dispara_agua = -1;
          const int lado = static_cast<int>(1.5 * v.px_por_m);  // 1.5 m sin manchas alrededor
          for (int k = 0; k < 40 && dispara_agua < 0; ++k) {
            const cv::Point2d pc(lado + (k * 53) % std::max(1, img.cols - 2 * lado),
              lado + (k * 31) % std::max(1, img.rows - 2 * lado));
            const cv::Rect zona = cv::Rect(static_cast<int>(pc.x) - lado, static_cast<int>(pc.y) - lado, 2 * lado,
                2 * lado) & cv::Rect(0, 0, img.cols, img.rows);
            if (zona.area() < lado * lado || cv::countNonZero(r.mascara_objetos(zona)) > 0) {continue;}
            rescue::Mancha agua = *mejor;
            agua.centro_cabeza = pc;
            dispara_agua = det.detectar(img, agua, cap.z).encontrada ? 1 : 0;
          }
          auto & ng = neg[nc][t];
          ng[0]++; ng[1] += dispara_piernas;
          if (dispara_agua >= 0) {ng[2]++; ng[3] += dispara_agua;}
          f << conjunto << ',' << cap.nombre << ',' << v.id << ',' << nc << ',' << cap.z << ',' << d.cara_px_original
            << ',' << d.ampliacion << ',' << acierto << ',' << d.candidatos << ',' << d.puntuacion << ',' << err << ','
            << d.ms << ',' << dispara_piernas << ',' << dispara_agua << '\n';
          auto & rr = res[nc][t];
          rr[0]++; rr[1] += acierto; rr[2] += (d.encontrada && !acierto);
          ms_suma[nc] += d.ms; ms_n[nc]++;
          if (&det == &detectores.front()) {
            char n[160];
            std::snprintf(n, sizeof(n), "%s/rois/h%04.1f_%s_c%d_%s.png", salida.c_str(), cap.z, cap.nombre.c_str(),
              v.id, acierto ? "si" : "no");
            cv::imwrite(n, d.roi);
          }
        }
      }
    }
  }

  std::printf("Acierto por altura (ROI enderezada y corregida  |  imagen entera ×2 como referencia)\n");
  for (const auto & [nc, tramos] : res) {
    std::printf("\n%s  (%.2f ms por ROI)\n  h(m)  ROI: aciertos/intentos  falsos | negativos: piernas  agua"
      "  |  entera: aciertos/caras  falsos\n", nc.c_str(), ms_suma[nc] / std::max(1, ms_n[nc]));
    for (const auto & [t, v] : tramos) {
      const auto & rf = ref[nc][t];
      const auto & ng = neg[nc][t];
      std::printf("  %3d   %3d/%-3d (%3.0f%%)   %3d   |      %2d/%-2d   %2d/%-2d  |  %3d/%-3d          %3d\n", t, v[1],
        v[0], 100.0 * v[1] / std::max(1, v[0]), v[2], ng[1], ng[0], ng[3], ng[2], rf[0], rf[1], rf[2]);
    }
  }
  return 0;
}
