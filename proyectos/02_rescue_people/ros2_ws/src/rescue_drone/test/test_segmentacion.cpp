// Pruebas de la segmentación sin simulador:
//  - capturas reales de la Fase 0 contra la verdad proyectada desde el .world;
//  - imágenes sintéticas: la textura de un civil girada 0–330° sobre el agua, para la dirección de la cabeza;
//  - proyección píxel ↔ (E, N).
// RESCUE_DATOS apunta a datos/ del proyecto (lo fija CMake).
#include "rescue_drone/evaluacion.hpp"
#include "rescue_drone/proyeccion.hpp"
#include "rescue_drone/registro.hpp"
#include "rescue_drone/segmentacion.hpp"

#include <gtest/gtest.h>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include <cmath>
#include <string>

namespace
{
const std::string DATOS = RESCUE_DATOS;
const std::string CAPTURAS = DATOS + "/capturas";

std::vector<rescue::Verdad> verdad_de(const std::multimap<std::string, rescue::Verdad> & todas,
  const std::string & nombre)
{
  std::vector<rescue::Verdad> v;
  auto r = todas.equal_range(nombre);
  for (auto it = r.first; it != r.second; ++it) {v.push_back(it->second);}
  return v;
}

double grados(double a) {return std::abs(std::remainder(a, 2 * M_PI)) * 180.0 / M_PI;}
}  // namespace

// Conjuntos: capturas de la Fase 0 (3–20 m, quieto) y fotogramas del barrido de la Fase 1 (12 m, en vuelo).
class Capturas : public ::testing::TestWithParam<std::pair<std::string, size_t>> {};

TEST_P(Capturas, TodosLosCivilesEnterosSinFalsosPositivos)
{
  const std::string dir = DATOS + "/" + GetParam().first;
  const auto capturas = rescue::leer_capturas(dir + "/capturas.csv");
  const auto verdad = rescue::leer_verdad(dir + "/verdad.csv");
  ASSERT_GE(capturas.size(), GetParam().second);
  const rescue::Segmentador seg;
  int enteros = 0;
  for (const auto & c : capturas) {
    const cv::Mat img = cv::imread(dir + "/" + c.nombre + ".png");
    ASSERT_FALSE(img.empty()) << c.nombre;
    const auto r = seg.procesar(img, c.z);
    const auto e = rescue::evaluar_imagen(r, verdad_de(verdad, c.nombre));
    enteros += e.civiles_enteros;
    EXPECT_EQ(e.enteros_encontrados, e.civiles_enteros) << c.nombre;
    EXPECT_EQ(e.falsos_positivos, 0) << c.nombre;
    EXPECT_EQ(e.plataformas_encontradas, e.plataformas) << c.nombre;
    EXPECT_LT(e.err_pos_m_max, 0.9) << c.nombre;
    for (double a : e.err_angulo_deg) {
      EXPECT_LT(a, 25.0) << c.nombre << ": dirección de la cabeza";
    }
  }
  EXPECT_GE(enteros, 10);  // hay suficientes civiles enteros para que la prueba diga algo
}

INSTANTIATE_TEST_SUITE_P(Conjuntos, Capturas, ::testing::Values(
    std::make_pair(std::string("capturas"), size_t{13}),
    std::make_pair(std::string("capturas_barrido12"), size_t{17})));

TEST(Plataforma, EnLaVerticalDelDron)
{
  // Con el dron encima del barco, el centro del verde cae en el centro de la imagen.
  const rescue::Segmentador seg;
  for (const auto & [nombre, z] : std::vector<std::pair<std::string, double>>{
      {"ejes_origen_h5", 5.0}, {"barco_h10", 10.1}, {"barco_h3", 2.89}})
  {
    const auto r = seg.procesar(cv::imread(CAPTURAS + "/" + nombre + ".png"), z);
    ASSERT_EQ(r.contar(rescue::Clase::Plataforma), 1) << nombre;
    EXPECT_EQ(r.contar(rescue::Clase::Civil), 0) << nombre;
    for (const auto & m : r.manchas) {
      if (m.clase == rescue::Clase::Plataforma) {
        EXPECT_NEAR(m.centro_verde.x, 160.0, 3.0) << nombre;
        EXPECT_NEAR(m.centro_verde.y, 120.0, 3.0) << nombre;
      }
    }
  }
}

// Civil sintético: textura (RGBA) con el cuerpo recoloreado al gris verdoso medido y la cara oscurecida
// como la ve Gazebo, estirada a 1.5 × 3 m a la escala de la altura h y girada `giro` (horario en pantalla).
cv::Mat escena_sintetica(double h, double giro_rad, cv::Point2d centro)
{
  cv::Mat agua = cv::imread(DATOS + "/texturas/waterlow.png");
  cv::Mat fondo;
  cv::resize(agua, fondo, {320, 240});
  // Llevar el agua al color medido en Gazebo (HSV ≈ 102, 103, 135).
  cv::Mat hsv;
  cv::cvtColor(fondo, hsv, cv::COLOR_BGR2HSV);
  std::vector<cv::Mat> ch;
  cv::split(hsv, ch);
  ch[0] = 102; ch[1] = ch[1] * 0 + 103; ch[2] = ch[2] * 0.15 + 115;
  cv::merge(ch, hsv);
  cv::cvtColor(hsv, fondo, cv::COLOR_HSV2BGR);

  cv::Mat tex = cv::imread(DATOS + "/texturas/face1.png", cv::IMREAD_UNCHANGED);
  const double px_por_m = 283.0 / h;
  cv::Mat t;
  cv::resize(tex, t, {static_cast<int>(1.5 * px_por_m), static_cast<int>(3.0 * px_por_m)}, 0, 0, cv::INTER_AREA);
  // Lienzo cuadrado para poder girar sin recortar.
  const int lado = static_cast<int>(std::ceil(std::hypot(t.cols, t.rows))) + 2;
  cv::Mat lienzo(lado, lado, CV_8UC4, cv::Scalar::all(0));
  t.copyTo(lienzo(cv::Rect((lado - t.cols) / 2, (lado - t.rows) / 2, t.cols, t.rows)));
  const cv::Mat rot = cv::getRotationMatrix2D(cv::Point2f(lado / 2.0f, lado / 2.0f), -giro_rad * 180.0 / M_PI, 1.0);
  cv::Mat girada;
  cv::warpAffine(lienzo, girada, rot, lienzo.size(), cv::INTER_NEAREST, cv::BORDER_CONSTANT, cv::Scalar::all(0));

  cv::Mat out = fondo.clone();
  const int x0 = static_cast<int>(centro.x) - lado / 2, y0 = static_cast<int>(centro.y) - lado / 2;
  for (int y = 0; y < lado; ++y) {
    for (int x = 0; x < lado; ++x) {
      const auto p = girada.at<cv::Vec4b>(y, x);
      const int u = x0 + x, v = y0 + y;
      if (p[3] < 128 || u < 0 || v < 0 || u >= out.cols || v >= out.rows) {continue;}
      const bool blanco = p[0] > 200 && p[1] > 200 && p[2] > 200;
      out.at<cv::Vec3b>(v, u) = blanco ? cv::Vec3b(114, 126, 114) :           // cuerpo: HSV ≈ (60, 25, 126)
        cv::Vec3b(p[0] * 0.55, p[1] * 0.55, p[2] * 0.55);                     // cara, más oscura
    }
  }
  return out;
}

TEST(Sintetico, DireccionDeLaCabezaEnTodosLosGiros)
{
  const rescue::Segmentador seg;
  for (double h : {8.0, 12.0, 16.0}) {
    for (int g = 0; g < 360; g += 30) {
      const double giro = g * M_PI / 180.0;
      const auto r = seg.procesar(escena_sintetica(h, giro, {160, 120}), h);
      ASSERT_EQ(r.contar(rescue::Clase::Civil), 1) << "h=" << h << " giro=" << g;
      for (const auto & m : r.manchas) {
        if (m.clase != rescue::Clase::Civil) {continue;}
        ASSERT_TRUE(m.tiene_cabeza) << "h=" << h << " giro=" << g;
        EXPECT_LT(grados(m.angulo_cabeza - giro), 20.0) << "h=" << h << " giro=" << g;
      }
    }
  }
}

TEST(Sintetico, AguaSolaNoDaManchas)
{
  const rescue::Segmentador seg;
  // Civil fuera de la imagen: solo agua.
  const auto r = seg.procesar(escena_sintetica(10.0, 0.0, {-500, -500}), 10.0);
  EXPECT_EQ(r.manchas.size(), 0u);
  EXPECT_GT(r.frac_agua, 0.98);
}

TEST(Proyeccion, IdaYVueltaConYaw)
{
  const rescue::Camara c;
  for (double yaw : {0.0, 0.7, M_PI / 2, -2.5}) {
    const rescue::PoseDron p{12.0, -7.0, 10.0, yaw};
    double u, v;
    rescue::en_a_pixel(14.5, -5.0, p, c, u, v);
    const auto q = rescue::pixel_a_en(u, v, p, c);
    EXPECT_NEAR(q.e, 14.5, 1e-9);
    EXPECT_NEAR(q.n, -5.0, 1e-9);
  }
  // Fase 0: con yaw 0, un punto delante (+E) sale arriba y uno a la izquierda (+N) sale a la izquierda.
  double u, v;
  rescue::en_a_pixel(1.0, 0.0, {0, 0, 5, 0}, c, u, v);
  EXPECT_NEAR(u, 160.0, 1e-9);
  EXPECT_LT(v, 120.0);
  rescue::en_a_pixel(0.0, 1.0, {0, 0, 5, 0}, c, u, v);
  EXPECT_LT(u, 160.0);
  EXPECT_NEAR(v, 120.0, 1e-9);
}

TEST(Proyeccion, HistorialInterpolaEnElSelloDeLaImagen)
{
  rescue::HistorialPoses h(2.0);
  for (int i = 0; i <= 20; ++i) {  // 1 m/s hacia el Este, pose cada 0.1 s, yaw cruzando ±pi
    const double t = i * 0.1;
    h.agregar(t, {t * 1.0, 0.0, 12.0, M_PI - 0.05 + t * 0.05});
  }
  const auto p = h.en(1.83);
  EXPECT_NEAR(p.e, 1.83, 1e-9);
  EXPECT_NEAR(p.z, 12.0, 1e-9);
  EXPECT_NEAR(std::remainder(p.yaw - (M_PI - 0.05 + 1.83 * 0.05), 2 * M_PI), 0.0, 1e-9);
  EXPECT_NEAR(h.en(-1.0).e, 0.0, 1e-9);   // antes del historial: la primera
  EXPECT_NEAR(h.en(99.0).e, 2.0, 1e-9);   // después: la última
  h.agregar(0.05, {7, 7, 7, 0});          // el reloj vuelve atrás: se reinicia
  EXPECT_NEAR(h.en(3.0).e, 7.0, 1e-9);
}

TEST(Proyeccion, ConInclinacionIdaYVuelta)
{
  const rescue::Camara c;
  for (double roll : {0.0, 0.05, -0.08}) {
    for (double pitch : {0.0, 0.07, -0.04}) {
      for (double yaw : {0.0, 1.2, -2.8}) {
        const rescue::PoseDron p{30.0, -20.0, 12.0, yaw, roll, pitch};
        double u, v;
        rescue::en_a_pixel(33.0, -18.5, p, c, u, v);
        const auto q = rescue::pixel_a_en(u, v, p, c);
        EXPECT_NEAR(q.e, 33.0, 1e-9);
        EXPECT_NEAR(q.n, -18.5, 1e-9);
      }
    }
  }
  // Morro abajo (pitch > 0): la cámara ventral mira hacia atrás; el centro de la imagen ve un punto
  // h·tan(pitch) por detrás del dron (Fase 2: el error de suponerlo nivelado era 1.06·h·tan(pitch)).
  const double h = 12.0, th = 0.05;
  const auto q = rescue::pixel_a_en(160, 120, {0, 0, h, 0, 0, th}, c);
  EXPECT_NEAR(q.e, -h * std::tan(th), 1e-9);
  EXPECT_NEAR(q.n, 0.0, 1e-9);
}

TEST(Registro, DosPasadasSinRepetirYVotacion)
{
  rescue::RegistroCiviles reg;
  const std::vector<std::pair<double, double>> reales{{35, -35}, {42, -40}, {37, -31}};
  int t = 0;
  for (int pasada = 0; pasada < 2; ++pasada) {
    for (int f = 0; f < 10; ++f, ++t) {
      std::vector<rescue::Observacion> obs;
      for (size_t i = 0; i < reales.size(); ++i) {
        const double ruido = 0.2 * std::sin(1.7 * t + i);
        // El civil 2 nunca muestra cara: no debe confirmarse.
        const bool cara = i != 1 && (f % 4 != 3);
        obs.push_back({t * 0.1, reales[i].first + ruido, reales[i].second - ruido, cara, 160, 120, 10});
      }
      reg.actualizar(obs);
    }
  }
  EXPECT_EQ(reg.confirmados(), 2);
  EXPECT_EQ(reg.civiles().size(), 3u);  // tres pistas, ninguna duplicada en la segunda pasada
  for (const auto & c : reg.civiles()) {
    if (!c.confirmado) {continue;}
    double dmin = 1e9;
    for (const auto & r : reales) {dmin = std::min(dmin, std::hypot(c.e - r.first, c.n - r.second));}
    EXPECT_LT(dmin, 0.15);
  }
}

TEST(Registro, GpsDeLaPistaDelEnunciado)
{
  // La pista (40°16'47.23" N, 3°49'01.78" W) cae en E 40.6, N −29.9 respecto al barco (ENTORNO §2).
  rescue::RegistroCiviles reg;
  double lat, lon;
  reg.a_gps(40.6, -29.9, lat, lon);
  EXPECT_NEAR(lat, 40.0 + 16.0 / 60 + 47.23 / 3600, 0.05 / 3600);
  EXPECT_NEAR(lon, -(3.0 + 49.0 / 60 + 1.78 / 3600), 0.05 / 3600);
  EXPECT_EQ(rescue::RegistroCiviles::gps_dms(lat, lon).rfind("40°16'47.2", 0), 0u);  // prefijo (° ocupa 2 bytes)
}
