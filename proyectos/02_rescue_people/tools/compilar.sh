#!/usr/bin/env bash
# Compila el paquete ROS 2 en el contenedor "robotics" y, si se pide, pasa las pruebas y el evaluador.
# No necesita la simulación (las pruebas usan las capturas de datos/).
#
#   tools/compilar.sh            compila
#   tools/compilar.sh test       compila + gtest + evaluador sobre datos/capturas (anotadas → logs/eval_capturas/)
#   tools/compilar.sh caras [DIR...]  evaluador de caras (Fase 2) con varias cascadas (→ logs/eval_caras/)
#   tools/compilar.sh eval DIR   evaluador sobre otro directorio de capturas del contenedor o local (con capturas.csv y verdad.csv)
#
# En el contenedor: /tmp/rescue/{ros2_ws,datos} (misma estructura que el proyecto).
set -euo pipefail
cd "$(dirname "$0")/.."
C=robotics
R=/tmp/rescue
ENV='source /.env'   # ROS 2 + Aerostack2 (drones_ws) + CustomRobots; RMW por defecto

docker exec $C bash -c "mkdir -p $R && rm -rf $R/ros2_ws/src $R/datos"
docker exec $C mkdir -p $R/ros2_ws
docker cp ros2_ws/src $C:$R/ros2_ws/src >/dev/null
docker cp datos $C:$R/datos >/dev/null
docker exec -w $R/ros2_ws $C bash -c "$ENV; colcon build --event-handlers console_direct- \
  --cmake-args -DCMAKE_BUILD_TYPE=Release 2>&1 | grep -vE '^(Starting|Finished) >>>' | tail -25"

case "${1:-}" in
  test)
    docker exec -w $R/ros2_ws $C bash -c "$ENV; ./build/rescue_drone/test_segmentacion 2>&1; ./build/rescue_drone/test_mision 2>&1" \
      | grep -E '^\[ *(OK|FAILED|PASSED|==========) *\]|Failure|Expected|Which is|giro|h=' | head -60
    docker exec $C bash -c "rm -rf $R/eval && mkdir -p $R/eval"
    docker exec $C $R/ros2_ws/build/rescue_drone/evaluar_segmentacion $R/datos/capturas $R/eval || true
    rm -rf logs/eval_capturas && mkdir -p logs
    docker cp $C:$R/eval logs/eval_capturas >/dev/null
    echo "Imágenes anotadas y resumen.csv en logs/eval_capturas/"
    ;;
  caras)
    shift
    H=/usr/share/opencv4/haarcascades; L=/usr/share/opencv4/lbpcascades
    CASC="/resources/exercises/rescue_people/haarcascade_frontalface_default.xml,$H/haarcascade_frontalface_alt2.xml,$H/haarcascade_frontalface_alt_tree.xml,$L/lbpcascade_frontalface_improved.xml,$R/datos/modelos/face_detection_yunet_2022mar.onnx"
    DIRS=("$R/datos/capturas" "$R/datos/capturas_barrido12")
    for d in "$@"; do
      b=$(basename "$d"); docker exec $C rm -rf "$R/extra/$b"; docker exec $C mkdir -p $R/extra
      docker cp "$d" $C:$R/extra/$b >/dev/null; DIRS+=("$R/extra/$b")
    done
    docker exec $C bash -c "rm -rf $R/eval_caras && mkdir -p $R/eval_caras"
    docker exec $C $R/ros2_ws/build/rescue_drone/evaluar_caras $R/eval_caras "$CASC" "${DIRS[@]}"
    rm -rf logs/eval_caras; docker cp $C:$R/eval_caras logs/eval_caras >/dev/null
    echo "CSV y ROIs enderezadas en logs/eval_caras/"
    ;;
  eval)
    D="$2"
    if [[ -d "$D" ]]; then docker exec $C rm -rf $R/eval_in; docker cp "$D" $C:$R/eval_in >/dev/null; D=$R/eval_in; fi
    docker exec $C bash -c "rm -rf $R/eval && mkdir -p $R/eval"
    docker exec $C $R/ros2_ws/build/rescue_drone/evaluar_segmentacion "$D" $R/eval || true
    out=logs/eval_$(basename "$2"); rm -rf "$out"; docker cp $C:$R/eval "$out" >/dev/null
    echo "Anotadas en $out/"
    ;;
esac
