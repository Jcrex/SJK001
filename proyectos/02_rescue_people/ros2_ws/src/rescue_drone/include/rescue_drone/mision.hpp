// Máquina de estados de la misión de rescate (Fase 4). Sin ROS: entra la pose, la velocidad, el registro de
// civiles y la plataforma vista; sale una orden. mision_node la traduce a Aerostack2.
//
//  ESPERA → DESPEGUE → TRANSITO → BUSQUEDA → APROXIMACION (solo civiles vistos sin confirmar) → REGRESO
//         → APROX_BARCO (centrar sobre el verde) → ATERRIZAJE → FIN
// Sin recarga: la simulación no tiene batería (decisión del 2026-11-29). Si se pasa el tiempo máximo, regresa.
#pragma once

#include "rescue_drone/patron.hpp"
#include "rescue_drone/proyeccion.hpp"
#include "rescue_drone/registro.hpp"

#include <string>
#include <vector>

namespace rescue
{

enum class Estado { Espera, Despegue, Transito, Busqueda, Aproximacion, Regreso, AproxBarco, Aterrizaje, Fin };

const char * nombre_estado(Estado e);

struct ParamsMision
{
  // Estrategia de búsqueda (PLAN §10): zigzag | espiral_cuadrada | sector | ascenso | arquimedes
  std::string estrategia = "zigzag";
  double h_max = 20.0;            // ascenso y Arquímedes: altura final
  double r_espiral = 16.0;        // Arquímedes: radio máximo de la espiral
  int vueltas_min = 2;            // Arquímedes: vueltas mínimas antes de poder cortar
  double espera_final = 3.0;      // s quieto al final del patrón (ascenso: mirar desde arriba)
  double a_lateral = 0.8;         // m/s²: límite de curvatura al seguir la espiral (v ≤ √(a·r))
  bool completar_cobertura = true;  // Arquímedes: tras la espiral, zigzag solo por las calles sin ver
  double umbral_calle = 0.9;      // una calle con menos de este fracción vista se recorre
  // Zona de búsqueda: centrada en la pista GPS del enunciado (E 40.6, N −29.9 respecto al barco).
  double pista_e = 40.6;
  double pista_n = -29.9;
  double lado = 40.0;
  double solape = 0.2;
  double h_busqueda = 12.0;
  double h_conf = 8.0;            // Fase 2: la cascada del ejercicio confirma ~100 % a ≤ 8 m
  // Velocidades (m/s). El controlador de Gazebo admite 5 m/s; el HAL de Python fija 1.0 por eje.
  // Fase 4 (barrido de velocidades): 5 m/s con perfil de frenado da 6/6 en 120 s de misión.
  double v_busqueda = 5.0;
  double v_transito = 5.0;
  double v_vertical = 1.0;
  double a_frenado = 0.8;         // m/s²: perfil de frenado al acercarse a un punto (Gazebo: máx 1 m/s²)
  double v_corr_min = 1.0;        // límite mínimo en el eje transversal (corrección de la calle)
  double tol_punto = 0.5;         // llegada a un punto de paso (m)
  double tol_altura = 0.3;
  int min_obs_pista = 3;          // una pista sin confirmar con ≥ estas observaciones merece aproximación
  double t_confirmar_max = 8.0;   // s quieto sobre una pista sin confirmar antes de darla por perdida
  double h_sobre_plataforma = 3.0;
  double tol_centrado = 0.15;     // m sobre el centro del verde antes de aterrizar
  double v_aterrizaje = 0.4;
  double z_plataforma = 1.35;
  double t_mision_max = 900.0;
};

struct EntradaMision
{
  double t = 0.0;
  bool pose_valida = false;
  PoseDron pose;
  double vz = 0.0;
  const RegistroCiviles * registro = nullptr;
  bool plataforma = false;        // ¿se ve el verde en este instante?
  PuntoEN plataforma_en;
};

struct Comando
{
  enum class Tipo { Nada, Posicion, Velocidad } tipo = Tipo::Nada;
  enum class Evento { Ninguno, Despegar, Despegado, Aterrizar, Aterrizado } evento = Evento::Ninguno;
  double e = 0, n = 0, z = 0, yaw = 0;        // Posicion (earth)
  double vlim_e = 0, vlim_n = 0, vlim_z = 0;  // límites de velocidad por eje (proporcionales a la dirección)
  double ve = 0, vn = 0, vz = 0;              // Velocidad (earth)
};

class Mision
{
public:
  explicit Mision(ParamsMision p = {});

  Comando paso(const EntradaMision & in);

  Estado estado() const {return estado_;}
  const std::vector<PuntoPaso> & patron() const {return patron_;}
  bool espiral_iniciada() const {return espiral_;}
  double cobertura() const {return mapa_.fraccion();}
  bool completando() const {return completando_;}
  size_t punto_actual() const {return wp_;}
  double t_estado(double t) const {return t - t_entrada_;}
  const PoseDron & casa() const {return casa_;}
  const ParamsMision & params() const {return p_;}
  std::string resumen() const;   // una línea para la web y el registro

private:
  void cambiar(Estado e, double t);
  Comando ir(double e, double n, double z, double v_h) const;
  bool llegado(const PoseDron & p, double e, double n, double z, double tol_h) const;

  ParamsMision p_;
  Estado estado_ = Estado::Espera;
  double t_entrada_ = 0.0, t_inicio_ = -1.0, t_quieto_ = -1.0, t_espera_ = -1.0;
  PoseDron casa_;
  std::vector<PuntoPaso> patron_;
  size_t wp_ = 0;
  std::vector<int> pendientes_;   // pistas (Civil::pista) sin confirmar a visitar
  size_t pendiente_ = 0;
  PuntoEN objetivo_barco_;
  int n_plataforma_ = 0;
  bool espiral_ = false;          // Arquímedes: la espiral ha empezado (tras el primer contacto)
  bool suave_ = false;            // seguir el patrón con punto adelantado (sin frenar en cada punto)
  PuntoEN centro_espiral_;
  int vuelta_actual_ = 0;
  size_t pistas_inicio_vuelta_ = 0;
  double t_fin_patron_ = -1.0;
  MapaCobertura mapa_;
  bool completando_ = false;
  void generar_patron(const PoseDron & p);
  Comando seguir_suave(const EntradaMision & in);
  double z_regreso_ = -1.0;
};

}  // namespace rescue
