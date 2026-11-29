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

  // Cobertura: lo que la cámara ha visto del cuadrado de búsqueda (métrica y, en Arquímedes, guía).
  if (estado_ == Estado::Transito || estado_ == Estado::Busqueda || estado_ == Estado::Aproximacion) {
    mapa_.marcar(p.e, p.n, p.z, p.yaw);
  }

  switch (estado_) {
    case Estado::Espera:
      if (t_espera_ < 0) {t_espera_ = in.t;}
      if (in.t - t_espera_ > 1.0) {  // 1 s de pose estable
        casa_ = p;
        t_inicio_ = in.t;
        generar_patron(p);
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
        // Arquímedes: al primer contacto (cualquier pista, con o sin cara) empieza la espiral ascendente.
        if (p_.estrategia == "arquimedes" && !espiral_ && !in.registro->civiles().empty()) {
          const auto & c0 = in.registro->civiles().front();
          centro_espiral_ = {c0.e, c0.n};
          patron_ = arquimedes(c0.e, c0.n, p.z, p_.h_max, p_.r_espiral, p_.solape);
          wp_ = 0;
          espiral_ = true;
          suave_ = true;
          t_fin_patron_ = -1.0;
          vuelta_actual_ = 0;
          pistas_inicio_vuelta_ = in.registro->civiles().size();
        }
        if (wp_ + 1 >= patron_.size() && t_fin_patron_ < 0 &&
          llegado(p, patron_.back().e, patron_.back().n, patron_.back().z, p_.tol_punto))
        {
          t_fin_patron_ = in.t;
        }
        const bool espera_hecha = t_fin_patron_ >= 0 &&
          (p_.estrategia != "ascenso" || in.t - t_fin_patron_ > p_.espera_final);
        // Arquímedes con los civiles repartidos: la espiral alrededor del primer contacto no ve todo el
        // cuadrado. Al acabarla se recorren solo las calles del zigzag que quedan sin ver.
        if ((wp_ >= patron_.size() || espera_hecha) && p_.estrategia == "arquimedes" && espiral_ &&
          !completando_ && p_.completar_cobertura)
        {
          completando_ = true;
          auto resto = zigzag_pendiente(mapa_, p_.pista_e, p_.pista_n, p_.lado, p_.h_busqueda, p_.solape,
              p_.umbral_calle);
          if (!resto.empty()) {
            patron_ = resto;
            wp_ = 0;
            suave_ = false;
            t_fin_patron_ = -1.0;
            return limitar(ir(patron_[0].e, patron_[0].n, patron_[0].z, p_.v_busqueda), p_.v_busqueda);
          }
        }
        if (wp_ >= patron_.size() || espera_hecha) {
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
          // Vecino más cercano mejorado con 2-opt, con el barco como destino final.
          const auto orden = mejorar_2opt(p.e, p.n, pos, orden_vecino(p.e, p.n, pos), casa_.e, casa_.n);
          for (size_t i : orden) {pendientes_.push_back(pistas[i]);}
          pendiente_ = 0;
          cambiar(pendientes_.empty() ? Estado::Regreso : Estado::Aproximacion, in.t);
          return paso(in);
        }
        if (suave_) {return seguir_suave(in);}
        const auto & w = patron_[std::min(wp_, patron_.size() - 1)];
        if (llegado(p, w.e, w.n, w.z, p_.tol_punto) && wp_ + 1 < patron_.size()) {++wp_;}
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

void Mision::generar_patron(const PoseDron & p)
{
  (void)p;
  const double ce = p_.pista_e, cn = p_.pista_n, h = p_.h_busqueda;
  espiral_ = false;
  suave_ = false;
  completando_ = false;
  t_fin_patron_ = -1.0;
  mapa_ = MapaCobertura(ce, cn, p_.lado);
  if (p_.estrategia == "espiral_cuadrada" || p_.estrategia == "arquimedes") {
    // Arquímedes busca el primer contacto con la espiral cuadrada desde la pista.
    patron_ = espiral_cuadrada(ce, cn, p_.lado, h, p_.solape);
  } else if (p_.estrategia == "sector") {
    patron_ = sector(ce, cn, p_.lado / 2, h);
  } else if (p_.estrategia == "ascenso") {
    patron_ = ascenso(ce, cn, h, p_.h_max);
  } else {
    patron_ = zigzag(ce, cn, p_.lado, h, p_.solape);
  }
}

Comando Mision::seguir_suave(const EntradaMision & in)
{
  // Punto adelantado: avanzar por el patrón mientras el punto esté a menos de L. Con kp = 1 en el control
  // de posición, la velocidad que sale es ~L, así que L = v deja ir a la velocidad pedida.
  const PoseDron & p = in.pose;
  const double r = std::hypot(p.e - centro_espiral_.e, p.n - centro_espiral_.n);
  const double v = std::min(p_.v_busqueda, std::sqrt(p_.a_lateral * std::max(1.5, r)));  // límite de curvatura
  const double L = std::max(2.0, v);
  while (wp_ + 1 < patron_.size() &&
    std::hypot(patron_[wp_].e - p.e, patron_[wp_].n - p.n) < L)
  {
    ++wp_;
    // Fin de vuelta: si en la vuelta que acaba no ha aparecido ninguna pista nueva, la espiral se corta.
    if (patron_[wp_].vuelta > vuelta_actual_) {
      const size_t pistas = in.registro->civiles().size();
      if (patron_[wp_].vuelta >= p_.vueltas_min && pistas == pistas_inicio_vuelta_) {
        wp_ = patron_.size();
        t_fin_patron_ = in.t;
        return paso(in);
      }
      vuelta_actual_ = patron_[wp_].vuelta;
      pistas_inicio_vuelta_ = pistas;
    }
  }
  const auto & w = patron_[wp_];
  Comando c = ir(w.e, w.n, w.z, v);
  const double de = w.e - p.e, dn = w.n - p.n, d = std::max(1e-3, std::hypot(de, dn));
  c.vlim_e = std::max(0.5, v * std::abs(de) / d);
  c.vlim_n = std::max(0.5, v * std::abs(dn) / d);
  if (wp_ + 1 >= patron_.size() && std::hypot(de, dn) < p_.tol_punto) {wp_ = patron_.size();}
  return c;
}

std::string Mision::resumen() const
{
  char b[96];
  if (estado_ == Estado::Busqueda) {
    std::snprintf(b, sizeof(b), "%s %s%s %zu/%zu cob %.0f%%", nombre_estado(estado_), p_.estrategia.c_str(),
      completando_ ? "(completar)" : espiral_ ? "(espiral)" : "", wp_, patron_.size(), 100 * mapa_.fraccion());
  } else if (estado_ == Estado::Aproximacion) {
    std::snprintf(b, sizeof(b), "%s %zu/%zu", nombre_estado(estado_), pendiente_ + 1, pendientes_.size());
  } else {
    std::snprintf(b, sizeof(b), "%s", nombre_estado(estado_));
  }
  return b;
}

}  // namespace rescue
