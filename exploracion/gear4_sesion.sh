#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Empareja el Gear4 guardando la clave (solo si falta) y corre iap_saludo.py con los argumentos dados.
# Uso: ESPERA=540 ./gear4_sesion.sh --sesion --leer 5D   (ya emparejado: espera su llamada y tambien lo llama)
# Sin clave guardada, el Gear4 debe estar parpadeando lento. Con clave, basta con que este encendido.
set -u
cd "$(dirname "$0")"; . ../.env || exit 1   # GEAR4_MAC y GEAR4_ADAPTADOR, ver ../env.ejemplo
M=$GEAR4_MAC; H=$GEAR4_ADAPTADOR; FIN=$((SECONDS + ${ESPERA:-540}))
coproc BT { bluetoothctl 2>&1 | sed -u 's/\x1b\[[0-9;]*[A-Za-z]//g' | grep --line-buffered -aE 'Pairing|Failed|Bonded|AlreadyExists' >&2; }
di() { echo "$1" >&"${BT[1]}"; sleep "${2:-0.5}"; }
clave() { bluetoothctl info $M 2>/dev/null | grep -q 'Bonded: yes'; }
trap 'di "scan off"; di quit; kill ${BT_PID:-} 2>/dev/null' EXIT
sleep 1; di "select $H"; di "agent off"; di "agent NoInputNoOutput"; di default-agent
while ! clave; do
  [ $SECONDS -ge $FIN ] && { echo "no aparecio en modo de emparejamiento"; exit 1; }
  di "scan bredr" 1
  for _ in $(seq 1 12); do bluetoothctl devices | grep -q $M && break; sleep 1; done
  di "scan off" 1
  bluetoothctl devices | grep -q $M && { echo "visible a los ${SECONDS}s; emparejando"; di "pair $M" 8; }
done
# El enlace se duerme solo (sniff, 12,5 a 70 ms) y despierta al mandarle algo. Con pilas agotadas se quedaba mudo: SIN_DORMIR=1 lo prohibe (sudo).
[ -z "${SIN_DORMIR:-}" ] || { ( while sleep 0.3; do hcitool con | grep -q "$M" && sudo -n hcitool -i hci0 lp $M RSWITCH && sleep 2; done ) >/dev/null 2>&1 & SNIFF=$!; }
trap '[ -z "${SNIFF:-}" ] || kill $SNIFF 2>/dev/null; di "scan off"; di quit; kill ${BT_PID:-} 2>/dev/null' EXIT
echo "clave guardada"; python3 -u iap_saludo.py $M $H --ambos --espera ${ESPERA:-540} --segundos ${SEGUNDOS:-25} "$@"
