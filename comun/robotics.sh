#!/usr/bin/env bash
# Arranca el contenedor de JdeRobot Robotics Academy que usan todos los proyectos.
# La web (unibotics.org, simulador local) se conecta a él por el puerto 7163;
# 6080–6090 son las vistas de Gazebo/noVNC y los puertos libres para paneles propios.
#   comun/robotics.sh          arranca el contenedor si no está en marcha
#   comun/robotics.sh stop     lo para (se borra solo: --rm)
set -euo pipefail
NOMBRE=robotics
IMAGEN=jderobot/robotics-backend:latest

if [[ "${1:-}" == "stop" ]]; then
  docker stop "$NOMBRE" >/dev/null && echo "Contenedor $NOMBRE parado."
  exit 0
fi

if docker ps --format '{{.Names}}' | grep -qx "$NOMBRE"; then
  echo "El contenedor $NOMBRE ya está en marcha."
else
  docker run -d --rm --name "$NOMBRE" --device /dev/dri --gpus all \
    -p 6080-6090:6080-6090 -p 7163:7163 "$IMAGEN" >/dev/null
  echo "Contenedor $NOMBRE arrancado. Abre el ejercicio en unibotics.org con simulador local."
fi
