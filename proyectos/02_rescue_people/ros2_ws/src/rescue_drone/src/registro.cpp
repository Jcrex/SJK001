#include "rescue_drone/registro.hpp"

#include <GeographicLib/LocalCartesian.hpp>

#include <cmath>
#include <cstdio>
#include <limits>
#include <iomanip>
#include <sstream>

namespace rescue
{

RegistroCiviles::RegistroCiviles(ParamsRegistro p)
: p_(p) {}

std::vector<size_t> RegistroCiviles::actualizar(const std::vector<Observacion> & obs)
{
  std::vector<size_t> nuevos;
  std::vector<bool> usado(civiles_.size(), false);  // un civil recibe como mucho una observación por fotograma
  for (const auto & o : obs) {
    size_t mejor = civiles_.size();
    double dmin = p_.radio_asociacion_m;
    for (size_t i = 0; i < civiles_.size(); ++i) {
      if (i < usado.size() && usado[i]) {continue;}
      const double d = std::hypot(civiles_[i].e - o.e, civiles_[i].n - o.n);
      if (d < dmin) {dmin = d; mejor = i;}
    }
    if (mejor == civiles_.size()) {
      Civil c;
      c.pista = ++n_pistas_;
      c.e = o.e;
      c.n = o.n;
      civiles_.push_back(c);
      usado.push_back(false);
    }
    Civil & c = civiles_[mejor];
    usado[mejor] = true;
    ++c.observaciones;
    // Posición: media de las observaciones con cara; mientras no haya ninguna, media de todas.
    if (o.cara) {
      ++c.caras;
      c.e += (o.e - c.e) / c.caras;
      c.n += (o.n - c.n) / c.caras;
    } else if (c.caras == 0) {
      c.e += (o.e - c.e) / c.observaciones;
      c.n += (o.n - c.n) / c.observaciones;
    }
    c.ultimos.push_back(o.cara);
    while (static_cast<int>(c.ultimos.size()) > p_.votos_n) {c.ultimos.pop_front();}
    int votos = 0;
    for (bool b : c.ultimos) {votos += b;}
    if (!c.confirmado && votos >= p_.votos_k) {
      c.confirmado = true;
      c.id = ++n_confirmados_;
      c.t_confirmacion = o.t;
      c.u_confirmacion = o.u;
      c.v_confirmacion = o.v;
      c.altura_confirmacion = o.altura;
      nuevos.push_back(mejor);
    }
  }
  // Las coordenadas GPS se recalculan con la media actual de cada confirmado.
  for (auto & c : civiles_) {
    if (c.confirmado) {a_gps(c.e, c.n, c.lat, c.lon);}
  }
  return nuevos;
}

void RegistroCiviles::a_gps(double e, double n, double & lat, double & lon) const
{
  const GeographicLib::LocalCartesian origen(p_.lat0, p_.lon0, 0.0);
  double h;
  origen.Reverse(e, n, 0.0, lat, lon, h);
}

std::string RegistroCiviles::gps_dms(double lat, double lon)
{
  auto dms = [](double x, char pos, char neg) {
      const char hemi = x >= 0 ? pos : neg;
      x = std::abs(x);
      const int d = static_cast<int>(x);
      const int m = static_cast<int>((x - d) * 60);
      const double s = (x - d - m / 60.0) * 3600;
      char b[40];
      std::snprintf(b, sizeof(b), "%d°%02d'%05.2f\"%c", d, m, s, hemi);
      return std::string(b);
    };
  return dms(lat, 'N', 'S') + " " + dms(lon, 'E', 'W');
}

std::string RegistroCiviles::informe_csv() const
{
  std::ostringstream s;
  s << std::fixed << std::setprecision(7);  // lat/lon con 7 decimales (~1 cm); t en tiempo de simulación
  s << "id,e,n,lat,lon,gps,t_confirmacion,u_confirmacion,v_confirmacion,altura_confirmacion,observaciones,caras\n";
  for (int id = 1; id <= n_confirmados_; ++id) {
    for (const auto & c : civiles_) {
      if (c.id != id) {continue;}
      s << c.id << ',' << c.e << ',' << c.n << ',' << c.lat << ',' << c.lon << ',' << gps_dms(c.lat, c.lon) << ','
        << c.t_confirmacion << ',' << c.u_confirmacion << ',' << c.v_confirmacion << ',' << c.altura_confirmacion
        << ',' << c.observaciones << ',' << c.caras << '\n';
    }
  }
  return s.str();
}

}  // namespace rescue
