#!/usr/bin/env bash
# Tanda de N misiones con la misma configuración sobre la simulación lanzada desde la web (Fase 5).
#
#   tools/tanda.sh <etiqueta> <N> [--mover SEMILLA_INICIAL] [-p param:=valor ...]
#
# Cada misión despega del verde, busca, confirma, vuelve y aterriza (tools/vuelo.sh mision). Con --mover,
# antes de cada misión los civiles se recolocan al azar (semilla, semilla+1, …) con tools/mover_civiles.py y
# la verdad de esa misión se guarda en logs/<prefijo>_mundo.json; al acabar la tanda se devuelven al .world.
set -euo pipefail
cd "$(dirname "$0")/.."
ET="$1"; N="$2"; shift 2
SEM=""
if [[ "${1:-}" == "--mover" ]]; then SEM="$2"; shift 2; fi
restaurar() { [[ -n "$SEM" ]] && python3 tools/mover_civiles.py --original >/dev/null || true; }
trap restaurar EXIT
for i in $(seq 1 "$N"); do
  echo "=== $ET $i/$N"
  if [[ -n "$SEM" ]]; then
    s=$((SEM + i - 1))
    python3 tools/mover_civiles.py --semilla "$s" --salida /tmp/claude-1000/mundo_tanda.json | head -1
  fi
  antes=$(ls logs/*_mision.csv 2>/dev/null | wc -l)
  tools/vuelo.sh mision "${ET}_${i}" "$@" | grep -E "Misión lista|Estado:|CIVIL #|MISIÓN TERMINADA|rror|No veo" || true
  ultimo=$(ls -t logs/*"_${ET}_${i}_mision.csv" 2>/dev/null | head -1)
  if [[ -n "$SEM" && -n "$ultimo" ]]; then cp /tmp/claude-1000/mundo_tanda.json "${ultimo%_mision.csv}_mundo.json"; fi
done
