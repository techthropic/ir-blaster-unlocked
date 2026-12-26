#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Pruebas en el PC, sin ESP32 ni Gear4. Con registros de iap_saludo.py como argumentos, ademas los repite.
set -eu; L=(); for f in "$@"; do L+=("$(realpath "$f")"); done; cd "$(dirname "$0")"
cc -Wall -Wextra -fsanitize=address,undefined -o fallas fallas.c ../main/sesion.c ../main/uei.c ../main/iap.c; ./fallas
# El mismo cJSON que lleva el firmware: el de IDF_PATH o, si no esta, el ESP-IDF que baja ESPHome
if [ -n "${IDF_PATH:-}" ]; then J="$IDF_PATH/components/json/cJSON"; else J=$(ls -d ~/.cache/esphome/idf/frameworks/*/components/json/cJSON 2>/dev/null | tail -1); fi
[ -f "$J/cJSON.c" ] || { echo "falta ESP-IDF: define IDF_PATH"; exit 1; }
cc -Wall -Wextra -fsanitize=address,undefined -I"$J" -o contrato contrato.c ../main/contrato.c ../main/sesion.c ../main/uei.c ../main/iap.c "$J/cJSON.c" -lm; ./contrato
[ $# = 0 ] || python3 repetir.py "${L[@]}"
