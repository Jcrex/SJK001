// Misión completa en un simulador cinemático (sin Gazebo): el dron va hacia la referencia con los límites
// de velocidad por eje y la percepción se simula con la huella de la cámara.
#include "rescue_drone/mision.hpp"
#include "rescue_drone/patron.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <map>
#include <vector>

namespace
{
struct Sim
{
  rescue::PoseDron p{0.0, 0.0, 1.45, 0.0};
  double vz = 0.0;
  bool en_vuelo = false;
  // Verde desplazado de la casa, para comprobar que se centra sobre lo que ve y no sobre la casa.
  rescue::PuntoEN verde{0.3, -0.2};

  void mover(const rescue::Comando & c, double dt)
  {
    if (!en_vuelo) {vz = 0.0; return;}
    double ve = 0, vn = 0;
    if (c.tipo == rescue::Comando::Tipo::Posicion) {
      ve = std::clamp(1.5 * (c.e - p.e), -c.vlim_e, c.vlim_e);
      vn = std::clamp(1.5 * (c.n - p.n), -c.vlim_n, c.vlim_n);
      vz = std::clamp(1.5 * (c.z - p.z), -c.vlim_z, c.vlim_z);
    } else if (c.tipo == rescue::Comando::Tipo::Velocidad) {
      ve = c.ve; vn = c.vn; vz = c.vz;
    }
    p.e += ve * dt; p.n += vn * dt; p.z += vz * dt;
    // Suelo: la plataforma (z 1.40 con el dron posado) cerca del barco; el agua en otra parte.
    const double suelo = std::hypot(p.e, p.n) < 1.0 ? 1.40 : 0.1;
    if (p.z < suelo) {p.z = suelo; vz = 0.0;}
  }
};

struct ResultadoSim
{
  rescue::Estado final;
  int confirmados;
  std::map<rescue::Comando::Evento, int> eventos;
  std::map<rescue::Estado, int> visitados;
  rescue::PoseDron pose;
  rescue::PuntoEN verde;
  bool espiral, completando;
  double cobertura;
};

// Misión completa en el simulador cinemático. El civil de índice `solo_bajando` solo enseña la cara < 9 m.
ResultadoSim correr(const rescue::ParamsMision & pm, const std::vector<rescue::PuntoEN> & civiles, int solo_bajando)
{
  rescue::Mision m(pm);
  rescue::RegistroCiviles reg;
  Sim sim;
  ResultadoSim out{};
  const double dt = 0.05;
  int k = 0;
  for (double t = 0; t < 1500 && m.estado() != rescue::Estado::Fin; t += dt, ++k) {
    rescue::EntradaMision in;
    in.t = t;
    in.pose_valida = true;
    in.pose = sim.p;
    in.vz = sim.vz;
    in.registro = &reg;
    if (k % 2 == 0 && sim.p.z > 3.0) {
      std::vector<rescue::Observacion> obs;
      for (size_t i = 0; i < civiles.size(); ++i) {
        const double de = civiles[i].e - sim.p.e, dn = civiles[i].n - sim.p.n;
        if (std::abs(de) > rescue::huella_alto(sim.p.z) / 2 - 1.5 ||
          std::abs(dn) > rescue::huella_ancho(sim.p.z) / 2 - 1.5) {continue;}
        const bool cara = static_cast<int>(i) == solo_bajando ? sim.p.z < 9.0 : (k / 2) % 3 != 0;
        obs.push_back({t, civiles[i].e, civiles[i].n, cara, 160, 120, sim.p.z});
      }
      reg.actualizar(obs);
    }
    const double dv = std::hypot(sim.p.e - sim.verde.e, sim.p.n - sim.verde.n);
    in.plataforma = dv < rescue::huella_ancho(sim.p.z) / 2;
    in.plataforma_en = sim.verde;
    const auto c = m.paso(in);
    ++out.visitados[m.estado()];
    if (c.evento != rescue::Comando::Evento::Ninguno) {++out.eventos[c.evento];}
    if (c.evento == rescue::Comando::Evento::Despegar) {sim.en_vuelo = true;}
    if (c.evento == rescue::Comando::Evento::Aterrizado) {sim.en_vuelo = false;}
    sim.mover(c, dt);
  }
  out.final = m.estado();
  out.confirmados = reg.confirmados();
  out.pose = sim.p;
  out.verde = sim.verde;
  out.espiral = m.espiral_iniciada();
  out.completando = m.completando();
  out.cobertura = m.cobertura();
  return out;
}

const std::vector<rescue::PuntoEN> CIVILES_WORLD{{35, -35}, {42, -40}, {32, -39}, {40, -34}, {25, -35}, {37, -31}};
}  // namespace

class Estrategias : public ::testing::TestWithParam<std::string> {};

TEST_P(Estrategias, CompletaConAproximacionYAterrizajeCentrado)
{
  rescue::ParamsMision pm;
  pm.v_busqueda = 2.5;
  pm.v_transito = 3.0;
  pm.estrategia = GetParam();
  const bool todos = pm.estrategia != "ascenso";  // el ascenso en la pista no ve a los civiles 3 y 5
  const auto r = correr(pm, CIVILES_WORLD, 3);
  ASSERT_EQ(r.final, rescue::Estado::Fin) << pm.estrategia;
  if (todos) {
    EXPECT_EQ(r.confirmados, 6) << pm.estrategia;
    EXPECT_GT(r.visitados.at(rescue::Estado::Aproximacion), 0) << "el civil 4 solo se confirma bajando";
  } else {
    EXPECT_GE(r.confirmados, 3) << pm.estrategia;
  }
  if (pm.estrategia == "arquimedes") {EXPECT_TRUE(r.espiral);}
  for (auto ev : {rescue::Comando::Evento::Despegar, rescue::Comando::Evento::Despegado,
      rescue::Comando::Evento::Aterrizar, rescue::Comando::Evento::Aterrizado})
  {
    EXPECT_EQ(r.eventos.at(ev), 1);
  }
  EXPECT_LT(std::hypot(r.pose.e - r.verde.e, r.pose.n - r.verde.n), 0.2) << "aterriza sobre el verde";
  EXPECT_LT(r.pose.z, 1.5);
}

TEST(Mision, ArquimedesConCivilesRepartidosCompletaLaCobertura)
{
  // Civiles en las esquinas del cuadrado de búsqueda (como con tools/mover_civiles.py): la espiral alrededor del
  // primer contacto no llega a todos; la misión debe completar las calles sin ver y encontrarlos.
  const std::vector<rescue::PuntoEN> repartidos{
    {24.6, -46.0}, {56.6, -46.0}, {24.6, -13.9}, {56.6, -13.9}, {40.6, -29.9}, {30.0, -20.0}};
  rescue::ParamsMision pm;
  pm.v_busqueda = 2.5;
  pm.estrategia = "arquimedes";
  const auto r = correr(pm, repartidos, -1);
  ASSERT_EQ(r.final, rescue::Estado::Fin);
  EXPECT_TRUE(r.espiral);
  EXPECT_TRUE(r.completando);
  EXPECT_EQ(r.confirmados, 6);
  EXPECT_GT(r.cobertura, 0.9);
  pm.completar_cobertura = false;  // sin completar: se pierden civiles (lo que pasó en vivo)
  EXPECT_LT(correr(pm, repartidos, -1).confirmados, 6);
}

INSTANTIATE_TEST_SUITE_P(Busqueda, Estrategias,
  ::testing::Values("zigzag", "espiral_cuadrada", "sector", "ascenso", "arquimedes"));

TEST(Patron, ArquimedesSubeYSeAbreConLaAltura)
{
  const auto w = rescue::arquimedes(30, -35, 12, 24, 45, 0.2);  // radio grande: varias vueltas
  ASSERT_GT(w.size(), 20u);
  EXPECT_NEAR(w.back().z, 24.0, 0.5);
  // Paso radial entre vueltas: crece con la altura (la huella crece).
  double r_prev = 0;
  int v_prev = 0;
  std::vector<double> pasos;
  for (const auto & p : w) {
    if (p.vuelta != v_prev) {
      const double r = std::hypot(p.e - 30, p.n + 35);
      pasos.push_back(r - r_prev);
      r_prev = r;
      v_prev = p.vuelta;
    }
  }
  ASSERT_GE(pasos.size(), 2u);
  EXPECT_GT(pasos.back(), pasos[1]);
  for (size_t i = 1; i < w.size(); ++i) {
    EXPECT_LT(std::hypot(w[i].e - w[i - 1].e, w[i].n - w[i - 1].n), 2.6);  // puntos densos
  }
}

TEST(Patron, DosOptNoEmpeoraYDeshaceCruces)
{
  const std::vector<rescue::PuntoEN> pts{{10, 0}, {0, 10}, {10, 10}, {0, 0.5}};
  const auto nn = rescue::orden_vecino(0.0, 0.0, pts);
  const auto mejor = rescue::mejorar_2opt(0.0, 0.0, pts, nn, 0.0, 0.0);
  EXPECT_LE(rescue::longitud_ruta(0.0, 0.0, pts, mejor, 0.0, 0.0),
    rescue::longitud_ruta(0.0, 0.0, pts, nn, 0.0, 0.0) + 1e-9);
}

TEST(Patron, ZigzagCubreElCuadrado)
{
  const auto w = rescue::zigzag(40.6, -29.9, 40.0, 12.0, 0.2);
  ASSERT_EQ(w.size() % 2, 0u);
  EXPECT_EQ(w.size(), 8u);  // 4 calles a 12 m (como el barrido de la Fase 1)
  const double medio = rescue::huella_ancho(12.0) / 2;
  EXPECT_NEAR(w.front().n - medio, -29.9 - 20.0, 1e-9);   // la primera calle cubre el borde Sur
  EXPECT_GE(w.back().n + medio, -29.9 + 20.0 - 1e-9);     // la última llega al borde Norte
  for (const auto & p : w) {EXPECT_DOUBLE_EQ(p.z, 12.0);}
}
