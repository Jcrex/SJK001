#!/usr/bin/env bash
# Ejecuta el nodo de segmentación (C++) sobre la simulación que el usuario ha lanzado desde la web
# y, si se pide, un vuelo de recogida de datos. NUNCA lanza la simulación: si no está en marcha, avisa.
#
#   tools/vuelo.sh barrido [args de vuelo_barrido.py]   nodo + vuelo en zigzag; al acabar recoge los logs
#   tools/vuelo.sh nodo                                 solo el nodo (en segundo plano); el dron lo mueves tú
#   tools/vuelo.sh parar                                para el nodo y recoge los logs en logs/
#
# Registros: logs/<fecha>_seg_{fotogramas,manchas}.csv, logs/<fecha>_seg_capturas/ (fotogramas + capturas.csv)
# y logs/vuelo_barrido/telemetria.csv.
set -euo pipefail
cd "$(dirname "$0")/.."
C=robotics
R=/tmp/rescue
ENV="source /.env; source $R/ros2_ws/install/setup.bash"   # RMW por defecto, como la web

comprobar_sim() {
  if ! docker exec $C bash -c "source /.env; timeout 6 ros2 topic list 2>/dev/null" | grep -q "^/drone/ventral_cam/image_raw$"; then
    echo "No veo /drone/ventral_cam/image_raw: pulsa play en la web (Rescue People, simulador local) y vuelve a lanzar." >&2
    exit 1
  fi
}

recoger() {
  docker exec $C pkill -f "rescue_drone/segmentacion_node" >/dev/null 2>&1 || true
  sleep 1
  mkdir -p logs
  docker cp $C:$R/logs/. logs/ >/dev/null 2>&1 || true
  docker exec $C rm -rf $R/logs
  # Verdad de referencia para cada conjunto de capturas nuevo (solo para evaluar).
  for d in logs/*_seg_capturas; do
    [[ -f "$d/capturas.csv" && ! -f "$d/verdad.csv" ]] && python3 tools/verdad_capturas.py --dir "$d" >/dev/null
  done
  ls -dt logs/*_seg_* 2>/dev/null | head -3
}

arrancar_nodo() {
  docker exec $C bash -c "mkdir -p $R/logs"
  docker exec -d $C bash -c "$ENV; ros2 run rescue_drone segmentacion_node --ros-args -p log_dir:=$R/logs \
    > $R/logs/segmentacion_node.log 2>&1"
  sleep 2
  docker exec $C bash -c "tail -2 $R/logs/segmentacion_node.log"
}

case "${1:-}" in
  barrido)
    shift
    comprobar_sim
    tools/compilar.sh >/dev/null
    docker exec $C mkdir -p $R/sondas && docker cp tools/sondas/. $C:$R/sondas/ >/dev/null
    arrancar_nodo
    docker exec -w $R/sondas $C bash -c "source /.env; python3 -u vuelo_barrido.py --salida $R/logs/vuelo_barrido $* 2>&1" \
      | grep -vE "RTPS|\[INFO\]"
    recoger
    ;;
  nodo)
    comprobar_sim
    tools/compilar.sh >/dev/null
    arrancar_nodo
    echo "Nodo en marcha. Para pararlo y recoger los registros: tools/vuelo.sh parar"
    ;;
  parar)
    recoger
    ;;
  *)
    sed -n 2,12p "$0"; exit 2 ;;
esac
