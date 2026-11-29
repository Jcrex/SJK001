#include "rescue_drone/mision.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace rescue
{

const char * nombre_estado(Estado e)
{
  switch (e) {
    case Estado::Espera: return "ESPERA";
    case Estado::Despegue: return "DESPEGUE";
    case Estado::Transito: return "TRANSITO";
    case Estado::Busqueda: return "BUSQUEDA";
    case Estado::Aproximacion: return "APROXIMACION";
    case Estado::Regreso: return "REGRESO";
    case Estado::AproxBarco: return "APROX_BARCO";
    case Estado::Aterrizaje: return "ATERRIZAJE";
    case Estado::Fin: return "FIN";
  }
  return "?";
}

Mision::Mision(ParamsMision p)
: p_(p) {}

void Mision::cambiar(Estado e, double t)
{
  if (e == Estado::Regreso) {z_regreso_ = -1.0;}
  estado_ = e;
  t_entrada_ = t;
  t_quieto_ = -1.0;
  t_espera_ = -1.0;
}

Comando Mision::ir(double e, double n, double z, double v_h) const
{
  Comando c;
  c.tipo = Comando::Tipo::Posicion;
  c.e = e; c.n = n; c.z = z; c.yaw = 0.0;  // yaw fijo (heads free): simplifica la proyección
  // Límite provisional igual en los dos ejes; paso() lo reparte según la dirección (limitar()).
  c.vlim_e = v_h;
  c.vlim_n = v_h;
  c.vlim_z = p_.v_vertical;
  return c;
}

bool Mision::llegado(const PoseDron & p, double e, double n, double z, double tol_h) const
{
  return std::hypot(p.e - e, p.n - n) < tol_h && std::abs(p.z - z) < p_.tol_altura;
}

Comando Mision::paso(const EntradaMision & in)
{
  Comando c;
  if (!in.pose_valida) {return c;}
  const PoseDron & p = in.pose;
  auto limitar = [&](Comando k, double v_h) {
      // Reparte v_h entre los ejes según la dirección al objetivo. El eje transversal conserva al menos
      // v_corr_min: con 0.2 m/s, a 4–5 m/s el dron se salía de la calle hasta 2.3 m (llegaba en diagonal desde
      // el tránsito y no podía corregir) y un civil quedaba siempre cortado por el borde (Fase 4).
      const double de = k.e - p.e, dn = k.n - p.n, d = std::hypot(de, dn);
      // Perfil de frenado: el controlador de Gazebo acelera como mucho 1 m/s²; a 5 m/s necesita ~12.5 m para
      // parar y se pasaba de las esquinas hasta 3 m (Fase 4). Con v ≤ √(2·a·d) llega a cada punto controlado.
      v_h = std::min(v_h, std::sqrt(2.0 * p_.a_frenado * d) + 0.3);
      if (d > 1e-3) {
        const double vmin = std::min(v_h, p_.v_corr_min);
        k.vlim_e = std::max(vmin, v_h * std::abs(de) / d);
        k.vlim_n = std::max(vmin, v_h * std::abs(dn) / d);
      }
      return k;
    };

  if (estado_ != Estado::Espera && estado_ != Estado::Fin && t_inicio_ >= 0 &&
    in.t - t_inicio_ > p_.t_mision_max &&
    (estado_ == Estado::Transito || estado_ == Estado::Busqueda || estado_ == Estado::Aproximacion))
  {
    cambiar(Estado::Regreso, in.t);
  }

  switch (estado_) {
    case Estado::Espera:
      if (t_espera_ < 0) {t_espera_ = in.t;}
      if (in.t - t_espera_ > 1.0) {  // 1 s de pose estable
        casa_ = p;
        t_inicio_ = in.t;
        patron_ = zigzag(p_.pista_e, p_.pista_n, p_.lado, p_.h_busqueda, p_.solape);
        wp_ = 0;
        cambiar(Estado::Despegue, in.t);
        c.evento = Comando::Evento::Despegar;
      }
      return c;

    case Estado::Despegue:
      c = ir(casa_.e, casa_.n, p_.h_busqueda, 0.5);
      if (std::abs(p.z - p_.h_busqueda) < p_.tol_altura) {
        c.evento = Comando::Evento::Despegado;
        cambiar(Estado::Transito, in.t);
      }
      return limitar(c, 0.5);

    case Estado::Transito: {
        const auto & w = patron_.front();
        if (llegado(p, w.e, w.n, w.z, p_.tol_punto)) {cambiar(Estado::Busqueda, in.t); wp_ = 1;}
        return limitar(ir(w.e, w.n, w.z, p_.v_transito), p_.v_transito);
      }

    case Estado::Busqueda: {
        if (wp_ >= patron_.size()) {
          // Pistas vistas pero sin confirmar: merece la pena bajar sobre ellas.
          pendientes_.clear();
          std::vector<PuntoEN> pos;
          std::vector<int> pistas;
          for (const auto & civ : in.registro->civiles()) {
            if (!civ.confirmado && civ.observaciones >= p_.min_obs_pista) {
              pos.push_back({civ.e, civ.n});
              pistas.push_back(civ.pista);
            }
          }
          for (size_t i : orden_vecino(p.e, p.n, pos)) {pendientes_.push_back(pistas[i]);}
          pendiente_ = 0;
          cambiar(pendientes_.empty() ? Estado::Regreso : Estado::Aproximacion, in.t);
          return paso(in);
        }
        const auto & w = patron_[wp_];
        if (llegado(p, w.e, w.n, w.z, p_.tol_punto)) {++wp_;}
        return limitar(ir(w.e, w.n, w.z, p_.v_busqueda), p_.v_busqueda);
      }

    case Estado::Aproximacion: {
        // Saltar las pistas que ya se han confirmado mientras tanto.
        const Civil * obj = nullptr;
        while (pendiente_ < pendientes_.size() && !obj) {
          for (const auto & civ : in.registro->civiles()) {
            if (civ.pista == pendientes_[pendiente_] && !civ.confirmado) {obj = &civ;}
          }
          if (!obj) {++pendiente_; t_quieto_ = -1.0;}
        }
        if (!obj) {cambiar(Estado::Regreso, in.t); return paso(in);}
        if (llegado(p, obj->e, obj->n, p_.h_conf, p_.tol_punto)) {
          if (t_quieto_ < 0) {t_quieto_ = in.t;}
          if (in.t - t_quieto_ > p_.t_confirmar_max) {++pendiente_; t_quieto_ = -1.0;}
        }
        return limitar(ir(obj->e, obj->n, p_.h_conf, p_.v_transito), p_.v_transito);
      }

    case Estado::Regreso:
      // Vuelve a la altura a la que esté (entre h_conf y h_busqueda): no sube ni baja sin necesidad.
      if (z_regreso_ < 0) {z_regreso_ = std::clamp(p.z, p_.h_conf, p_.h_busqueda);}
      if (llegado(p, casa_.e, casa_.n, z_regreso_, p_.tol_punto)) {
        objetivo_barco_ = {casa_.e, casa_.n};
        n_plataforma_ = 0;
        cambiar(Estado::AproxBarco, in.t);
      }
      return limitar(ir(casa_.e, casa_.n, z_regreso_, p_.v_transito), p_.v_transito);

    case Estado::AproxBarco: {
        // Objetivo: el centro del verde visto por la cámara (media móvil); si no se ve, la casa.
        if (in.plataforma) {
          ++n_plataforma_;
          const double a = n_plataforma_ < 5 ? 1.0 / n_plataforma_ : 0.2;
          objetivo_barco_.e += a * (in.plataforma_en.e - objetivo_barco_.e);
          objetivo_barco_.n += a * (in.plataforma_en.n - objetivo_barco_.n);
        }
        const double z_obj = p_.z_plataforma + p_.h_sobre_plataforma;
        if (std::hypot(p.e - objetivo_barco_.e, p.n - objetivo_barco_.n) < p_.tol_centrado &&
          std::abs(p.z - z_obj) < p_.tol_altura)
        {
          cambiar(Estado::Aterrizaje, in.t);
          c.evento = Comando::Evento::Aterrizar;
          return c;
        }
        return limitar(ir(objetivo_barco_.e, objetivo_barco_.n, z_obj, 0.8), 0.8);
      }

    case Estado::Aterrizaje: {
        if (in.plataforma) {
          objetivo_barco_.e += 0.2 * (in.plataforma_en.e - objetivo_barco_.e);
          objetivo_barco_.n += 0.2 * (in.plataforma_en.n - objetivo_barco_.n);
        }
        c.tipo = Comando::Tipo::Velocidad;
        c.ve = std::clamp(0.8 * (objetivo_barco_.e - p.e), -0.3, 0.3);
        c.vn = std::clamp(0.8 * (objetivo_barco_.n - p.n), -0.3, 0.3);
        c.vz = -p_.v_aterrizaje;
        // Posado: cerca de la plataforma y sin bajar durante 1 s.
        const bool quieto = std::abs(in.vz) < 0.05 && p.z < p_.z_plataforma + 0.35;
        if (quieto) {
          if (t_quieto_ < 0) {t_quieto_ = in.t;}
          if (in.t - t_quieto_ > 1.0) {
            cambiar(Estado::Fin, in.t);
            Comando f;
            f.evento = Comando::Evento::Aterrizado;
            return f;
          }
        } else {
          t_quieto_ = -1.0;
        }
        return c;
      }

    case Estado::Fin:
      return c;
  }
  return c;
}

std::string Mision::resumen() const
{
  char b[96];
  if (estado_ == Estado::Busqueda) {
    std::snprintf(b, sizeof(b), "%s %zu/%zu", nombre_estado(estado_), wp_, patron_.size());
  } else if (estado_ == Estado::Aproximacion) {
    std::snprintf(b, sizeof(b), "%s %zu/%zu", nombre_estado(estado_), pendiente_ + 1, pendientes_.size());
  } else {
    std::snprintf(b, sizeof(b), "%s", nombre_estado(estado_));
  }
  return b;
}

}  // namespace rescue
