#!/usr/bin/env bash
# Lanza el ejercicio Rescue People dentro del contenedor "robotics" sin pasar por la web:
# el mundo (Gazebo servidor, sin interfaz) y el dron con Aerostack2, igual que hace el
# gestor de Robotics Academy (launcher_ros2_gz_api + launcher_robot_ros2_api).
#
# OJO: por defecto la simulación la lanza el usuario desde la web (play) para auditar el vuelo.
# Este script solo se usa si lo pide expresamente.
#
#   tools/sim_local.sh [x y z yaw]   arranca (por defecto el dron sobre la plataforma: 0 0 1.4 0)
#   tools/sim_local.sh stop          para el mundo y el dron
#   tools/sim_local.sh estado        lista nodos y topics del dron
#
# Los registros de los dos lanzamientos quedan en /tmp/rescue_{mundo,dron}.log del contenedor.
set -euo pipefail
C=robotics
ENV='source /.env'   # RMW por defecto (Fast DDS), como el gestor de la web
DRI=$(docker exec $C bash -c 'ls /dev/dri | grep -m1 ^card')
VGL="export VGL_DISPLAY=/dev/dri/$DRI; vglrun"

case "${1:-}" in
  stop)
    docker exec $C bash -c 'pkill -f "rescue_people.launch.py|quadrotor.launch.py|gz sim|parameter_bridge|image_bridge|as2_|ground_truth_bridge|robot_state_publisher" || true'
    echo "Simulación parada."; exit 0 ;;
  estado)
    docker exec $C bash -c "$ENV; ros2 node list; echo; ros2 topic list | grep -E '^/drone|^/clock'"
    exit 0 ;;
esac

X=${1:-0}; Y=${2:-0}; Z=${3:-1.4}; YAW=${4:-0}
docker exec -d $C bash -c "$ENV; $VGL ros2 launch /opt/jderobot/Launchers/rescue_people.launch.py > /tmp/rescue_mundo.log 2>&1"
echo "Mundo lanzado; esperando a Gazebo…"
for _ in $(seq 60); do
  docker exec $C bash -c "$ENV; timeout 3 ros2 topic echo --once /clock >/dev/null 2>&1" && break
  sleep 2
done
docker exec -d $C bash -c "$ENV; $VGL ros2 launch custom_robots quadrotor.launch.py x:=$X y:=$Y z:=$Z R:=0 P:=0 Y:=$YAW entity:=drone namespace:=drone > /tmp/rescue_dron.log 2>&1"
sleep 15
# El launch del ejercicio arranca Gazebo en pausa (gz_args "-s" sin "-r"); la web lo quita al pulsar play.
docker exec $C bash -c "$ENV; gz service -s /world/default/control --reqtype gz.msgs.WorldControl \
  --reptype gz.msgs.Boolean --timeout 5000 --req 'pause: false'" >/dev/null
echo "Dron lanzado en ($X, $Y, $Z, yaw $YAW) y simulación en marcha. Comprueba con: tools/sim_local.sh estado"
