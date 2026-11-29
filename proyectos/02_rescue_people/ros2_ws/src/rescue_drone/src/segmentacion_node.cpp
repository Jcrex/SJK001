// Nodo pasivo de la Fase 1: segmenta cada fotograma de la cámara ventral, sin mandar nada al dron.
//
// Publica (para verlo en la web de Unibotics):
//   /webgui/image_debug_right   imagen anotada (civiles en rojo, plataforma en amarillo, cabeza en verde)
//   /webgui/image_debug_left    máscara "no agua" coloreada por clase
// Escribe en log_dir (un prefijo con la hora por ejecución):
//   <prefijo>_fotogramas.csv    un fotograma por fila: pose, manchas por clase y ms por etapa
//   <prefijo>_manchas.csv       una mancha por fila: clase, píxel, área, fracciones, cabeza y (E, N) estimados
//   <prefijo>_caras.csv         Fase 2: cada civil entero y cascada: ¿cara?, puntuación, (E, N) de la cara
//   <prefijo>_civiles.csv       registro: civiles confirmados sin repetir, con E/N, GPS y píxel de confirmación
//   <prefijo>_capturas/         fotogramas crudos cada guardar_cada_s segundos + capturas.csv (para evaluar)
#include "rescue_drone/caras.hpp"
#include "rescue_drone/proyeccion.hpp"
#include "rescue_drone/registro.hpp"
#include "rescue_drone/segmentacion.hpp"

#include <cv_bridge/cv_bridge.h>
#include <geometry_msgs/msg/pose_stamped.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <rclcpp/rclcpp.hpp>
#include <sensor_msgs/msg/image.hpp>

#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>

namespace fs = std::filesystem;

class SegmentacionNode : public rclcpp::Node
{
public:
  SegmentacionNode()
  : Node("rescue_segmentacion")
  {
    const auto ns = declare_parameter<std::string>("ns", "drone");
    camara_.f = declare_parameter<double>("focal_px", 283.0);
    camara_.cx = declare_parameter<double>("cx", 160.0);
    camara_.cy = declare_parameter<double>("cy", 120.0);
    const auto log_dir = declare_parameter<std::string>("log_dir", "/tmp/rescue_logs");
    guardar_cada_s_ = declare_parameter<double>("guardar_cada_s", 2.0);
    publicar_web_ = declare_parameter<bool>("publicar_web", true);
    caras_cada_n_ = declare_parameter<int>("caras_cada_n", 2);
    // Cascada que vota en el registro (índice en "cascadas"; 0 = la del ejercicio).
    cascada_registro_ = declare_parameter<int>("cascada_registro", 0);
    // Cascadas de la Fase 2: la del ejercicio y alt2 (la mejor en las capturas).
    const auto cascadas = declare_parameter<std::vector<std::string>>("cascadas", {
      "/resources/exercises/rescue_people/haarcascade_frontalface_default.xml",
      "/usr/share/opencv4/haarcascades/haarcascade_frontalface_alt2.xml"});
    for (const auto & c : cascadas) {
      rescue::ParamsCaras pc;
      pc.cascada = c;
      pc.focal_px = camara_.f;
      detectores_.emplace_back(pc);
      nombres_cascada_.push_back(std::filesystem::path(c).stem().string());
      if (!detectores_.back().cargado()) {RCLCPP_ERROR(get_logger(), "No se pudo cargar %s", c.c_str());}
    }

    rescue::ParamsSegmentacion p;
    p.focal_px = camara_.f;
    seg_ = std::make_unique<rescue::Segmentador>(p);

    char hora[32];
    const std::time_t ahora = std::time(nullptr);
    std::strftime(hora, sizeof(hora), "%Y%m%d-%H%M%S", std::localtime(&ahora));
    const fs::path base = fs::path(log_dir) / (std::string(hora) + "_seg");
    fs::create_directories(log_dir);
    dir_capturas_ = base.string() + "_capturas";
    if (guardar_cada_s_ > 0) {fs::create_directories(dir_capturas_);}
    f_fot_.open(base.string() + "_fotogramas.csv");
    f_fot_ << "t,e,n,z,roll,pitch,yaw,frac_agua,manchas,civiles,plataformas,otros,"
      "ms_total,ms_hsv,ms_mascaras,ms_componentes,ms_clasificar,desfase_pose_ms\n";
    f_man_.open(base.string() + "_manchas.csv");
    f_man_ << "t,id,clase,u,v,area,area_esperada,alargamiento,frac_cuerpo,frac_piel,frac_verde,toca_borde,"
      "tiene_cabeza,u_cab,v_cab,ang_cabeza_deg,e_est,n_est,e_cab_est,n_cab_est\n";
    ruta_registro_ = base.string() + "_civiles.csv";
    f_car_.open(base.string() + "_caras.csv");
    f_car_ << "t,id,cascada,z,cara_px,ampliacion,encontrada,candidatos,puntuacion,u,v,e_est,n_est,ms,"
      "ang_cabeza_deg,yaw\n";
    if (guardar_cada_s_ > 0) {
      f_cap_.open(dir_capturas_ + "/capturas.csv");
      f_cap_ << "nombre,e,n,z,roll,pitch,yaw\n";
    }

    const auto qos = rclcpp::SensorDataQoS();
    sub_pose_ = create_subscription<geometry_msgs::msg::PoseStamped>(
      "/" + ns + "/self_localization/pose", qos,
      [this](geometry_msgs::msg::PoseStamped::ConstSharedPtr m) {al_recibir_pose(*m);});
    sub_img_ = create_subscription<sensor_msgs::msg::Image>(
      "/" + ns + "/ventral_cam/image_raw", qos,
      [this](sensor_msgs::msg::Image::ConstSharedPtr m) {al_recibir_imagen(m);});
    pub_der_ = create_publisher<sensor_msgs::msg::Image>("/webgui/image_debug_right", 1);
    pub_izq_ = create_publisher<sensor_msgs::msg::Image>("/webgui/image_debug_left", 1);
    RCLCPP_INFO(get_logger(), "Segmentando /%s/ventral_cam/image_raw; registros en %s_*", ns.c_str(),
      base.string().c_str());
  }

private:
  struct Pose
  {
    rescue::PoseDron p;
    double roll = 0, pitch = 0;
  };

  void al_recibir_pose(const geometry_msgs::msg::PoseStamped & m)
  {
    const auto & q = m.pose.orientation;
    Pose p;
    p.roll = std::atan2(2 * (q.w * q.x + q.y * q.z), 1 - 2 * (q.x * q.x + q.y * q.y));
    p.pitch = std::asin(std::clamp(2 * (q.w * q.y - q.z * q.x), -1.0, 1.0));
    p.p = {m.pose.position.x, m.pose.position.y, m.pose.position.z,
      std::atan2(2 * (q.w * q.z + q.x * q.y), 1 - 2 * (q.y * q.y + q.z * q.z)), p.roll, p.pitch};
    std::lock_guard<std::mutex> l(mtx_);
    pose_ = p;
    t_pose_ = rclcpp::Time(m.header.stamp).seconds();
    historial_.agregar(t_pose_, p.p);
  }

  void al_recibir_imagen(const sensor_msgs::msg::Image::ConstSharedPtr & msg)
  {
    const double t = rclcpp::Time(msg->header.stamp).seconds();
    std::optional<Pose> pose;
    double desfase_ms = 0.0;
    {
      std::lock_guard<std::mutex> l(mtx_);
      pose = pose_;
      if (pose && !historial_.vacio()) {
        // Pose (con actitud) del instante de la imagen.
        desfase_ms = (t_pose_ - t) * 1000.0;
        pose->p = historial_.en(t);
      }
    }
    const cv::Mat bgr = cv_bridge::toCvCopy(msg, "bgr8")->image;
    const double h = pose ? pose->p.z : 0.0;  // sin pose no se filtra por área
    const auto r = seg_->procesar(bgr, h);

    const Pose ps = pose.value_or(Pose{});
    f_fot_ << t << ',' << ps.p.e << ',' << ps.p.n << ',' << ps.p.z << ',' << ps.roll << ',' << ps.pitch << ','
           << ps.p.yaw << ',' << r.frac_agua << ',' << r.manchas.size() << ','
           << r.contar(rescue::Clase::Civil) << ',' << r.contar(rescue::Clase::Plataforma) << ','
           << r.contar(rescue::Clase::Otro) << ',' << r.ms_total << ',' << r.ms_hsv << ',' << r.ms_mascaras << ','
           << r.ms_componentes << ',' << r.ms_clasificar << ',' << desfase_ms << '\n';
    for (const auto & m : r.manchas) {
      rescue::PuntoEN en{}, en_cab{};
      if (pose) {
        en = rescue::pixel_a_en(m.centroide.x, m.centroide.y, ps.p, camara_);
        if (m.tiene_cabeza) {en_cab = rescue::pixel_a_en(m.centro_cabeza.x, m.centro_cabeza.y, ps.p, camara_);}
      }
      f_man_ << t << ',' << m.id << ',' << rescue::nombre_clase(m.clase) << ',' << m.centroide.x << ','
             << m.centroide.y << ',' << m.area << ',' << m.area_esperada << ',' << m.alargamiento << ','
             << m.frac_cuerpo << ',' << m.frac_piel << ',' << m.frac_verde << ',' << m.toca_borde << ','
             << m.tiene_cabeza << ',' << m.centro_cabeza.x << ',' << m.centro_cabeza.y << ','
             << m.angulo_cabeza * 180.0 / M_PI << ',' << en.e << ',' << en.n << ',' << en_cab.e << ','
             << en_cab.n << '\n';
    }

    // Fase 2: cara en cada civil entero, cada caras_cada_n fotogramas.
    std::vector<rescue::DeteccionCara> caras;
    if (pose && caras_cada_n_ > 0 && (n_fotogramas_++ % caras_cada_n_) == 0) {
      std::vector<rescue::Observacion> obs;
      for (const auto & m : r.manchas) {
        if (m.clase != rescue::Clase::Civil || m.toca_borde) {continue;}
        for (size_t k = 0; k < detectores_.size(); ++k) {
          const auto d = detectores_[k].detectar(bgr, m, ps.p.z);
          rescue::PuntoEN en{};
          if (d.encontrada) {en = rescue::pixel_a_en(d.centro_imagen.x, d.centro_imagen.y, ps.p, camara_);}
          if (static_cast<int>(k) == cascada_registro_) {
            // Observación para el registro: la cara si la hay; si no, la cabeza (centroide de la piel).
            const cv::Point2d px = d.encontrada ? d.centro_imagen : m.centro_cabeza;
            const auto pc = d.encontrada ? en : rescue::pixel_a_en(px.x, px.y, ps.p, camara_);
            obs.push_back({t, pc.e, pc.n, d.encontrada, px.x, px.y, ps.p.z});
          }
          f_car_ << t << ',' << m.id << ',' << nombres_cascada_[k] << ',' << ps.p.z << ',' << d.cara_px_original
                 << ',' << d.ampliacion << ',' << d.encontrada << ',' << d.candidatos << ',' << d.puntuacion << ','
                 << d.centro_imagen.x << ',' << d.centro_imagen.y << ',' << en.e << ',' << en.n << ',' << d.ms
                 << ',' << m.angulo_cabeza * 180.0 / M_PI << ',' << ps.p.yaw << '\n';
          if (static_cast<int>(k) == cascada_registro_) {caras.push_back(d);}
        }
      }
      for (size_t i : registro_.actualizar(obs)) {
        const auto & c = registro_.civiles()[i];
        RCLCPP_INFO(get_logger(), "CIVIL #%d confirmado: E %.2f N %.2f  GPS %s  (píxel %.0f,%.0f a %.1f m)  total %d",
          c.id, c.e, c.n, rescue::RegistroCiviles::gps_dms(c.lat, c.lon).c_str(), c.u_confirmacion,
          c.v_confirmacion, c.altura_confirmacion, registro_.confirmados());
      }
      if (registro_.confirmados() > 0) {
        std::ofstream(ruta_registro_) << registro_.informe_csv();
      }
    }

    if (guardar_cada_s_ > 0 && pose && t - t_ultima_captura_ >= guardar_cada_s_) {
      t_ultima_captura_ = t;
      char nombre[48];
      std::snprintf(nombre, sizeof(nombre), "f%05d_t%.1f", n_capturas_++, t);
      cv::imwrite(dir_capturas_ + "/" + nombre + ".png", bgr);
      f_cap_ << nombre << ',' << ps.p.e << ',' << ps.p.n << ',' << ps.p.z << ',' << ps.roll << ',' << ps.pitch
             << ',' << ps.p.yaw << '\n';
      f_cap_.flush();
    }

    if (publicar_web_) {
      char txt[96];
      std::snprintf(txt, sizeof(txt), "h=%.1f m  E=%.1f N=%.1f", ps.p.z, ps.p.e, ps.p.n);
      char txt2[96];
      std::snprintf(txt2, sizeof(txt2), "%s  confirmados %d", txt, registro_.confirmados());
      cv::Mat anotada = rescue::dibujar_segmentacion(bgr, r, txt2);
      for (const auto & d : caras) {rescue::dibujar_cara(anotada, d, ps.p.z, camara_.f);}
      // Civiles confirmados: siempre dibujados (no parpadean aunque falle la cara en un fotograma).
      for (const auto & c : registro_.civiles()) {
        if (!c.confirmado) {continue;}
        double u, v;
        rescue::en_a_pixel(c.e, c.n, ps.p, camara_, u, v);
        if (u < -20 || v < -20 || u > bgr.cols + 20 || v > bgr.rows + 20) {continue;}
        const int rad = static_cast<int>(std::max(6.0, 0.35 * camara_.f / std::max(ps.p.z, 0.5)));
        cv::circle(anotada, {static_cast<int>(u), static_cast<int>(v)}, rad, {0, 200, 0}, 2, cv::LINE_AA);
        cv::putText(anotada, "#" + std::to_string(c.id), {static_cast<int>(u) + rad, static_cast<int>(v) + rad},
          cv::FONT_HERSHEY_SIMPLEX, 0.45, {0, 255, 0}, 1, cv::LINE_AA);
      }
      pub_der_->publish(*cv_bridge::CvImage(msg->header, "bgr8", anotada).toImageMsg());
      pub_izq_->publish(*cv_bridge::CvImage(msg->header, "bgr8", mascara_coloreada(r)).toImageMsg());
    }
  }

  static cv::Mat mascara_coloreada(const rescue::ResultadoSegmentacion & r)
  {
    cv::Mat out(r.mascara_objetos.size(), CV_8UC3, cv::Scalar(60, 30, 0));  // agua: azul oscuro
    out.setTo(cv::Scalar(90, 90, 90), r.mascara_objetos);                  // no agua sin clasificar
    for (const auto & m : r.manchas) {
      const cv::Scalar c = m.clase == rescue::Clase::Civil ? cv::Scalar(0, 0, 255) :
        m.clase == rescue::Clase::Plataforma ? cv::Scalar(0, 255, 255) : cv::Scalar(160, 160, 160);
      cv::Mat sub = out(m.caja);
      sub.setTo(c, r.mascara_objetos(m.caja));
      cv::rectangle(out, m.roi, c, 1);
    }
    return out;
  }

  std::unique_ptr<rescue::Segmentador> seg_;
  rescue::Camara camara_;
  std::mutex mtx_;
  std::optional<Pose> pose_;
  double t_pose_ = 0.0;
  rescue::HistorialPoses historial_;
  double guardar_cada_s_ = 2.0, t_ultima_captura_ = -1e9;
  int n_capturas_ = 0;
  bool publicar_web_ = true;
  std::string dir_capturas_;
  std::ofstream f_fot_, f_man_, f_cap_, f_car_;
  std::vector<rescue::DetectorCaras> detectores_;
  std::vector<std::string> nombres_cascada_;
  int caras_cada_n_ = 2;
  int cascada_registro_ = 0;
  std::string ruta_registro_;
  rescue::RegistroCiviles registro_;
  long n_fotogramas_ = 0;
  rclcpp::Subscription<geometry_msgs::msg::PoseStamped>::SharedPtr sub_pose_;
  rclcpp::Subscription<sensor_msgs::msg::Image>::SharedPtr sub_img_;
  rclcpp::Publisher<sensor_msgs::msg::Image>::SharedPtr pub_der_, pub_izq_;
};

int main(int argc, char ** argv)
{
  rclcpp::init(argc, argv);
  rclcpp::spin(std::make_shared<SegmentacionNode>());
  rclcpp::shutdown();
  return 0;
}
