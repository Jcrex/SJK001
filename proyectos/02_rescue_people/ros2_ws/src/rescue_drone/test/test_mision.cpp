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
}  // namespace

TEST(Mision, CompletaConAproximacionYAterrizajeCentrado)
{
  rescue::ParamsMision pm;
  pm.v_busqueda = 2.5;
  pm.v_transito = 3.0;
  rescue::Mision m(pm);
  rescue::RegistroCiviles reg;
  Sim sim;
  const std::vector<rescue::PuntoEN> civiles{{35, -35}, {42, -40}, {32, -39}, {40, -34}, {25, -35}, {37, -31}};
  std::map<rescue::Comando::Evento, int> eventos;
  std::map<rescue::Estado, int> visitados;
  const double dt = 0.05;
  int k = 0;
  for (double t = 0; t < 1200 && m.estado() != rescue::Estado::Fin; t += dt, ++k) {
    rescue::EntradaMision in;
    in.t = t;
    in.pose_valida = true;
    in.pose = sim.p;
    in.vz = sim.vz;
    in.registro = &reg;
    // Percepción simulada cada 2 pasos: civiles enteros dentro de la huella.
    if (k % 2 == 0 && sim.p.z > 3.0) {
      std::vector<rescue::Observacion> obs;
      for (size_t i = 0; i < civiles.size(); ++i) {
        const double de = civiles[i].e - sim.p.e, dn = civiles[i].n - sim.p.n;
        if (std::abs(de) > rescue::huella_alto(sim.p.z) / 2 - 1.5 ||
          std::abs(dn) > rescue::huella_ancho(sim.p.z) / 2 - 1.5) {continue;}
        // El civil 4 (índice 3) solo enseña la cara por debajo de 9 m: obliga a aproximarse.
        const bool cara = i == 3 ? sim.p.z < 9.0 : (k / 2) % 3 != 0;
        obs.push_back({t, civiles[i].e, civiles[i].n, cara, 160, 120, sim.p.z});
      }
      reg.actualizar(obs);
    }
    const double dv = std::hypot(sim.p.e - sim.verde.e, sim.p.n - sim.verde.n);
    in.plataforma = dv < rescue::huella_ancho(sim.p.z) / 2;
    in.plataforma_en = sim.verde;

    const auto c = m.paso(in);
    ++visitados[m.estado()];
    if (c.evento != rescue::Comando::Evento::Ninguno) {++eventos[c.evento];}
    if (c.evento == rescue::Comando::Evento::Despegar) {sim.en_vuelo = true;}
    if (c.evento == rescue::Comando::Evento::Aterrizado) {sim.en_vuelo = false;}
    sim.mover(c, dt);
  }
  ASSERT_EQ(m.estado(), rescue::Estado::Fin);
  EXPECT_EQ(reg.confirmados(), 6);
  EXPECT_GT(visitados[rescue::Estado::Aproximacion], 0) << "el civil 4 solo se confirma bajando";
  for (auto ev : {rescue::Comando::Evento::Despegar, rescue::Comando::Evento::Despegado,
      rescue::Comando::Evento::Aterrizar, rescue::Comando::Evento::Aterrizado})
  {
    EXPECT_EQ(eventos[ev], 1);
  }
  EXPECT_LT(std::hypot(sim.p.e - sim.verde.e, sim.p.n - sim.verde.n), 0.2) << "aterriza sobre el verde";
  EXPECT_LT(sim.p.z, 1.5);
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
