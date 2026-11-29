// Nodo de la misión completa (Fase 4): percepción + máquina de estados + Aerostack2.
//
//   ros2 run rescue_drone mision_node --ros-args -r __ns:=/drone -p v_busqueda:=2.5 ...
//
// - Percepción en cada imagen ventral (segmentación, cara cada 2 fotogramas, registro sin repetir, verde).
// - Máquina de estados (rescue::Mision) a 20 Hz → PositionMotion con límite de velocidad por eje
//   (el HAL de Python lo fijaba en 1.0; el controlador de Gazebo admite 5 m/s) o SpeedMotion al aterrizar.
// - Eventos de la plataforma: armar → offboard → TAKE_OFF … TOOK_OFF … LAND … LANDED → desarmar.
// Publica la imagen anotada en /webgui/image_debug_right y la máscara en _left, y escribe en log_dir:
//   <prefijo>_mision.csv (20 Hz), <prefijo>_fotogramas.csv, <prefijo>_civiles.csv (registro) y _informe.txt.
#include "rescue_drone/mision.hpp"
#include "rescue_drone/percepcion.hpp"

#include <as2_core/node.hpp>
#include <as2_motion_reference_handlers/position_motion.hpp>
#include <as2_motion_reference_handlers/speed_motion.hpp>
#include <as2_msgs/msg/platform_state_machine_event.hpp>
#include <as2_msgs/srv/set_platform_state_machine_event.hpp>
#include <cv_bridge/cv_bridge.h>
#include <geometry_msgs/msg/pose_stamped.hpp>
#include <geometry_msgs/msg/twist_stamped.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>
#include <std_srvs/srv/set_bool.hpp>

#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <mutex>

namespace fs = std::filesystem;
using EventoPSM = as2_msgs::msg::PlatformStateMachineEvent;

class MisionNode : public as2::Node
{
public:
  MisionNode()
  : as2::Node("rescue_mision", rclcpp::NodeOptions().parameter_overrides({{"use_sim_time", true}})),
    pos_(this), vel_(this)
  {
    // Todo en tiempo de simulación: los sellos de las imágenes y el ciclo de control usan el mismo reloj.
    rescue::ParamsMision pm;
    pm.pista_e = declare_parameter("pista_e", pm.pista_e);
    pm.pista_n = declare_parameter("pista_n", pm.pista_n);
    pm.lado = declare_parameter("lado", pm.lado);
    pm.solape = declare_parameter("solape", pm.solape);
    pm.h_busqueda = declare_parameter("h_busqueda", pm.h_busqueda);
    pm.h_conf = declare_parameter("h_conf", pm.h_conf);
    pm.v_busqueda = declare_parameter("v_busqueda", pm.v_busqueda);
    pm.v_transito = declare_parameter("v_transito", pm.v_transito);
    pm.v_vertical = declare_parameter("v_vertical", pm.v_vertical);
    pm.v_corr_min = declare_parameter("v_corr_min", pm.v_corr_min);
    pm.estrategia = declare_parameter("estrategia", pm.estrategia);
    pm.h_max = declare_parameter("h_max", pm.h_max);
    pm.r_espiral = declare_parameter("r_espiral", pm.r_espiral);
    pm.vueltas_min = declare_parameter("vueltas_min", pm.vueltas_min);
    pm.completar_cobertura = declare_parameter("completar_cobertura", pm.completar_cobertura);
    pm.a_frenado = declare_parameter("a_frenado", pm.a_frenado);
    pm.t_mision_max = declare_parameter("t_mision_max", pm.t_mision_max);
    mision_ = rescue::Mision(pm);

    rescue::ParamsPercepcion pp;
    pp.cascadas = declare_parameter("cascadas", pp.cascadas);
    // Atajo: cascada:=default (la del ejercicio) | alt2 (Fase 2: 98–99 % a 12 m) | yunet (DNN, 100 % a 5–20 m).
    const auto cascada = declare_parameter<std::string>("cascada", "");
    if (cascada == "alt2") {
      pp.cascadas = {"/usr/share/opencv4/haarcascades/haarcascade_frontalface_alt2.xml"};
    } else if (cascada == "yunet") {
      // DNN de OpenCV Zoo (2022mar: la última compatible con OpenCV 4.5). tools/compilar.sh copia datos/.
      pp.cascadas = {declare_parameter<std::string>("modelo_yunet",
          "/tmp/rescue/datos/modelos/face_detection_yunet_2022mar.onnx")};
    } else if (cascada == "default") {
      pp.cascadas = {"/resources/exercises/rescue_people/haarcascade_frontalface_default.xml"};
    }
    pp.cascada_registro = declare_parameter("cascada_registro", pp.cascada_registro);
    pp.caras_cada_n = declare_parameter("caras_cada_n", pp.caras_cada_n);
    percepcion_ = std::make_unique<rescue::Percepcion>(pp);

    const auto log_dir = declare_parameter<std::string>("log_dir", "/tmp/rescue_logs");
    const auto etiqueta = declare_parameter<std::string>("etiqueta", "mision");
    char hora[32];
    const std::time_t ahora = std::time(nullptr);
    std::strftime(hora, sizeof(hora), "%Y%m%d-%H%M%S", std::localtime(&ahora));
    fs::create_directories(log_dir);
    base_ = (fs::path(log_dir) / (std::string(hora) + "_" + etiqueta)).string();
    f_mis_.open(base_ + "_mision.csv");
    f_mis_ << std::fixed << std::setprecision(4);
    f_mis_ << "t,estado,e,n,z,roll,pitch,yaw,vz,ref_tipo,ref_e,ref_n,ref_z,vlim_e,vlim_n,ve,vn,vzc,wp,"
      "confirmados,pistas,cobertura\n";
    f_fot_.open(base_ + "_fotogramas.csv");
    f_fot_ << std::fixed << std::setprecision(4);
    f_fot_ << "t,estado,e,n,z,roll,pitch,yaw,manchas,civiles,plataforma,caras_buscadas,caras,ms_seg,ms_caras\n";
    {
      std::ofstream f(base_ + "_parametros.txt");
      f << "estrategia " << pm.estrategia << "\nv_busqueda " << pm.v_busqueda << "\nv_transito " << pm.v_transito << "\nh_busqueda " << pm.h_busqueda
        << "\nh_conf " << pm.h_conf << "\nlado " << pm.lado << "\nsolape " << pm.solape << "\nh_max " << pm.h_max
        << "\nr_espiral " << pm.r_espiral << "\nvueltas_min " << pm.vueltas_min << "\ncompletar_cobertura "
        << pm.completar_cobertura << "\na_frenado " << pm.a_frenado << "\nv_corr_min " << pm.v_corr_min
        << "\ncascada_registro "
        << pp.cascadas.at(pp.cascada_registro) << "\n";
    }

    const auto qos = rclcpp::SensorDataQoS();
    sub_pose_ = create_subscription<geometry_msgs::msg::PoseStamped>("self_localization/pose", qos,
        [this](geometry_msgs::msg::PoseStamped::ConstSharedPtr m) {al_recibir_pose(*m);});
    sub_twist_ = create_subscription<geometry_msgs::msg::TwistStamped>("self_localization/twist", qos,
        [this](geometry_msgs::msg::TwistStamped::ConstSharedPtr m) {
          std::lock_guard<std::mutex> l(mtx_);
          vz_ = m->twist.linear.z;  // en base_link; con el dron casi nivelado vale como vz de earth
        });
    // La imagen va en su propio grupo: se procesa en paralelo al ciclo de control (MultiThreadedExecutor).
    rclcpp::SubscriptionOptions op_img;
    op_img.callback_group = create_callback_group(rclcpp::CallbackGroupType::MutuallyExclusive);
    sub_img_ = create_subscription<sensor_msgs::msg::Image>("ventral_cam/image_raw", qos,
        [this](sensor_msgs::msg::Image::ConstSharedPtr m) {al_recibir_imagen(m);}, op_img);
    pub_web_ = create_publisher<sensor_msgs::msg::Image>("/webgui/image_debug_right", 1);
    pub_mascara_ = create_publisher<sensor_msgs::msg::Image>("/webgui/image_debug_left", 1);
    cli_armar_ = create_client<std_srvs::srv::SetBool>("set_arming_state");
    cli_offboard_ = create_client<std_srvs::srv::SetBool>("set_offboard_mode");
    cli_psm_ = create_client<as2_msgs::srv::SetPlatformStateMachineEvent>("platform/state_machine_event");
    timer_ = create_wall_timer(std::chrono::milliseconds(50), [this]() {ciclo();});
    RCLCPP_INFO(get_logger(), "Misión lista: %s, cascada %s, v_busqueda %.1f m/s, h %.0f/%.0f m. Registros: %s_*",
      pm.estrategia.c_str(), std::filesystem::path(pp.cascadas.at(pp.cascada_registro)).stem().c_str(),
      pm.v_busqueda, pm.h_busqueda, pm.h_conf, base_.c_str());
  }

private:
  // ---- Servicios de la plataforma, en cola (cada uno espera al anterior) ----
  void encolar(std::function<bool()> enviar) {cola_.push_back(std::move(enviar));}

  void encolar_bool(rclcpp::Client<std_srvs::srv::SetBool>::SharedPtr cli, bool valor, const char * nombre)
  {
    encolar([this, cli, valor, nombre]() {
        if (!cli->service_is_ready()) {return false;}
        auto req = std::make_shared<std_srvs::srv::SetBool::Request>();
        req->data = valor;
        pendiente_ = cli->async_send_request(req).future.share();
        RCLCPP_INFO(get_logger(), "→ %s(%d)", nombre, valor);
        return true;
      });
  }

  void encolar_evento(int8_t evento, const char * nombre)
  {
    encolar([this, evento, nombre]() {
        if (!cli_psm_->service_is_ready()) {return false;}
        auto req = std::make_shared<as2_msgs::srv::SetPlatformStateMachineEvent::Request>();
        req->event.event = evento;
        pendiente_psm_ = cli_psm_->async_send_request(req).future.share();
        RCLCPP_INFO(get_logger(), "→ evento %s", nombre);
        return true;
      });
  }

  bool cola_vacia()
  {
    using namespace std::chrono_literals;
    if (pendiente_.valid() && pendiente_.wait_for(0s) != std::future_status::ready) {return false;}
    if (pendiente_psm_.valid() && pendiente_psm_.wait_for(0s) != std::future_status::ready) {return false;}
    pendiente_ = {};
    pendiente_psm_ = {};
    while (!cola_.empty()) {
      if (!cola_.front()()) {return false;}  // servicio aún no disponible: reintentar en el siguiente ciclo
      cola_.pop_front();
      return false;                          // esperar a la respuesta antes del siguiente
    }
    return true;
  }

  // ---- Entradas ----
  void al_recibir_pose(const geometry_msgs::msg::PoseStamped & m)
  {
    const auto & q = m.pose.orientation;
    rescue::PoseDron p;
    p.e = m.pose.position.x;
    p.n = m.pose.position.y;
    p.z = m.pose.position.z;
    p.roll = std::atan2(2 * (q.w * q.x + q.y * q.z), 1 - 2 * (q.x * q.x + q.y * q.y));
    p.pitch = std::asin(std::clamp(2 * (q.w * q.y - q.z * q.x), -1.0, 1.0));
    p.yaw = std::atan2(2 * (q.w * q.z + q.x * q.y), 1 - 2 * (q.y * q.y + q.z * q.z));
    std::lock_guard<std::mutex> l(mtx_);
    pose_ = p;
    pose_valida_ = true;
  }

  void al_recibir_imagen(const sensor_msgs::msg::Image::ConstSharedPtr & msg)
  {
    rescue::PoseDron p;
    {
      std::lock_guard<std::mutex> l(mtx_);
      if (!pose_valida_) {return;}
      p = pose_;
    }
    const double t = rclcpp::Time(msg->header.stamp).seconds();
    const cv::Mat bgr = cv_bridge::toCvCopy(msg, "bgr8")->image;
    std::lock_guard<std::mutex> lp(mtx_percepcion_);  // el registro también lo lee ciclo()
    const auto r = percepcion_->procesar(bgr, p, t);
    {
      std::lock_guard<std::mutex> l(mtx_);
      plataforma_ = r.plataforma;
      plataforma_en_ = r.plataforma_en;
      t_plataforma_ = t;
    }
    for (size_t i : r.nuevos_confirmados) {
      const auto & c = percepcion_->registro().civiles()[i];
      RCLCPP_INFO(get_logger(), "CIVIL #%d confirmado: E %.2f N %.2f  GPS %s  (píxel %.0f,%.0f a %.1f m)",
        c.id, c.e, c.n, rescue::RegistroCiviles::gps_dms(c.lat, c.lon).c_str(), c.u_confirmacion,
        c.v_confirmacion, c.altura_confirmacion);
    }
    if (!r.nuevos_confirmados.empty()) {std::ofstream(base_ + "_civiles.csv") << percepcion_->registro().informe_csv();}
    int n_caras = 0;
    for (const auto & d : r.caras) {n_caras += d.encontrada;}
    f_fot_ << t << ',' << rescue::nombre_estado(mision_.estado()) << ',' << p.e << ',' << p.n << ',' << p.z << ','
           << p.roll << ',' << p.pitch << ',' << p.yaw << ',' << r.seg.manchas.size() << ','
           << r.seg.contar(rescue::Clase::Civil) << ',' << r.plataforma << ',' << r.caras_buscadas << ','
           << n_caras << ',' << r.seg.ms_total << ',' << r.ms_caras << '\n';

    char txt[128];
    std::snprintf(txt, sizeof(txt), "%s  h=%.1f  civiles %d", mision_.resumen().c_str(), p.z,
      percepcion_->registro().confirmados());
    pub_web_->publish(*cv_bridge::CvImage(msg->header, "bgr8", percepcion_->dibujar(bgr, r, p, txt)).toImageMsg());
    // Panel izquierdo de la web: la máscara por clase (lo publicaba segmentacion_node en las Fases 1–2).
    pub_mascara_->publish(*cv_bridge::CvImage(msg->header, "bgr8", rescue::dibujar_mascara(r.seg)).toImageMsg());
  }

  // ---- Ciclo de la misión (20 Hz) ----
  void ciclo()
  {
    rescue::EntradaMision in;
    {
      std::lock_guard<std::mutex> l(mtx_);
      in.pose_valida = pose_valida_;
      in.pose = pose_;
      in.vz = vz_;
      in.plataforma = plataforma_ && (now().seconds() - t_plataforma_) < 0.3;
      in.plataforma_en = plataforma_en_;
    }
    in.t = now().seconds();
    // Si la web relanza la simulación, el reloj vuelve a empezar: esta misión ya no vale y no debe mandar
    // órdenes al dron nuevo.
    if (in.t + 1.0 < t_ultimo_ciclo_) {
      RCLCPP_ERROR(get_logger(), "El reloj de la simulación ha vuelto atrás (%.1f → %.1f s): simulación "
        "relanzada. Se abandona la misión.", t_ultimo_ciclo_, in.t);
      rclcpp::shutdown();
      return;
    }
    t_ultimo_ciclo_ = std::max(t_ultimo_ciclo_, in.t);
    in.registro = &percepcion_->registro();
    if (!cola_vacia()) {return;}  // esperando a armar/offboard/eventos
    if (mision_.estado() == rescue::Estado::Fin) {
      // Posado, eventos enviados y desarmado: la misión ha terminado.
      if (++ciclos_fin_ > 40) {RCLCPP_INFO(get_logger(), "Fin del nodo."); rclcpp::shutdown();}
      return;
    }
    std::lock_guard<std::mutex> lp(mtx_percepcion_);

    const auto antes = mision_.estado();
    const auto c = mision_.paso(in);
    if (mision_.estado() != antes) {
      RCLCPP_INFO(get_logger(), "Estado: %s → %s (t=%.1f s, civiles %d)", rescue::nombre_estado(antes),
        mision_.resumen().c_str(), in.t, percepcion_->registro().confirmados());
    }
    switch (c.evento) {
      case rescue::Comando::Evento::Despegar:
        encolar_bool(cli_armar_, true, "armar");
        encolar_bool(cli_offboard_, true, "offboard");
        encolar_evento(EventoPSM::TAKE_OFF, "TAKE_OFF");
        break;
      case rescue::Comando::Evento::Despegado: encolar_evento(EventoPSM::TOOK_OFF, "TOOK_OFF"); break;
      case rescue::Comando::Evento::Aterrizar: encolar_evento(EventoPSM::LAND, "LAND"); break;
      case rescue::Comando::Evento::Aterrizado:
        encolar_evento(EventoPSM::LANDED, "LANDED");
        encolar_bool(cli_armar_, false, "desarmar");
        escribir_informe(in.t);
        break;
      default: break;
    }
    if (c.tipo == rescue::Comando::Tipo::Posicion) {
      pos_.sendPositionCommandWithYawAngle("earth", c.e, c.n, c.z, c.yaw, "earth", c.vlim_e, c.vlim_n, c.vlim_z);
    } else if (c.tipo == rescue::Comando::Tipo::Velocidad) {
      vel_.sendSpeedCommandWithYawAngle("earth", c.ve, c.vn, c.vz, "earth", 0.0f);
    }
    const auto & p = in.pose;
    int pistas = 0;
    for (const auto & civ : percepcion_->registro().civiles()) {pistas += !civ.confirmado;}
    f_mis_ << in.t << ',' << rescue::nombre_estado(mision_.estado()) << ',' << p.e << ',' << p.n << ',' << p.z << ','
           << p.roll << ',' << p.pitch << ',' << p.yaw << ',' << in.vz << ',' << static_cast<int>(c.tipo) << ','
           << c.e << ',' << c.n << ',' << c.z << ',' << c.vlim_e << ',' << c.vlim_n << ',' << c.ve << ','
           << c.vn << ',' << c.vz << ',' << mision_.punto_actual() << ',' << percepcion_->registro().confirmados()
           << ',' << pistas << ',' << mision_.cobertura() << '\n';
  }

  void escribir_informe(double t)
  {
    const auto & reg = percepcion_->registro();
    std::ofstream f(base_ + "_informe.txt");
    f << "Misión terminada en t=" << t << " s. Civiles confirmados: " << reg.confirmados() << "\n\n";
    for (const auto & c : reg.civiles()) {
      if (!c.confirmado) {continue;}
      f << "#" << c.id << "  E " << c.e << "  N " << c.n << "  GPS " << rescue::RegistroCiviles::gps_dms(c.lat, c.lon)
        << "  (píxel " << c.u_confirmacion << "," << c.v_confirmacion << " a " << c.altura_confirmacion << " m)\n";
    }
    std::ofstream(base_ + "_civiles.csv") << reg.informe_csv();
    RCLCPP_INFO(get_logger(), "MISIÓN TERMINADA: %d civiles confirmados. Informe: %s_informe.txt", reg.confirmados(),
      base_.c_str());
  }

  rescue::Mision mision_;
  std::unique_ptr<rescue::Percepcion> percepcion_;
  as2::motionReferenceHandlers::PositionMotion pos_;
  as2::motionReferenceHandlers::SpeedMotion vel_;
  std::mutex mtx_;
  std::mutex mtx_percepcion_;  // percepción, registro y misión
  rescue::PoseDron pose_;
  bool pose_valida_ = false;
  double vz_ = 0.0;
  bool plataforma_ = false;
  rescue::PuntoEN plataforma_en_;
  double t_plataforma_ = -1e9;
  int ciclos_fin_ = 0;
  double t_ultimo_ciclo_ = 0.0;
  std::deque<std::function<bool()>> cola_;
  std::shared_future<std::shared_ptr<std_srvs::srv::SetBool::Response>> pendiente_;
  std::shared_future<std::shared_ptr<as2_msgs::srv::SetPlatformStateMachineEvent::Response>> pendiente_psm_;
  std::string base_;
  std::ofstream f_mis_, f_fot_;
  rclcpp::Subscription<geometry_msgs::msg::PoseStamped>::SharedPtr sub_pose_;
  rclcpp::Subscription<geometry_msgs::msg::TwistStamped>::SharedPtr sub_twist_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr sub_img_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr pub_web_, pub_mascara_;
  rclcpp::Client<std_srvs::srv::SetBool>::SharedPtr cli_armar_, cli_offboard_;
  rclcpp::Client<as2_msgs::srv::SetPlatformStateMachineEvent>::SharedPtr cli_psm_;
  rclcpp::TimerBase::SharedPtr timer_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  auto nodo = std::make_shared<MisionNode>();
  // Dos hilos: la percepción (≈ 1–10 ms por imagen) no retrasa el ciclo de control ni las respuestas de servicio.
  rclcpp::executors::MultiThreadedExecutor ex(rclcpp::ExecutorOptions(), 2);
  ex.add_node(nodo);
  ex.spin();
  rclcpp::shutdown();
  return 0;
}
