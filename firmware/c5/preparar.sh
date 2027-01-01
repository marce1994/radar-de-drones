#!/bin/bash
# Arma el programa de la C5: baja ESP32-DroneID en el commit probado y le agrega lo de esta carpeta (main/ y radar.patch).
# Uso: bash firmware/c5/preparar.sh [carpeta]      Sin carpeta: ESP32-DroneID, al lado del README.
# Si la carpeta ya existe la pone al día, y se pierde lo que hayas cambiado ahí adentro: cambiá firmware/c5 y volvé a correrlo.
set -euo pipefail
C=612998684330b299bc477c519d63672d05e337aa
Y=$(cd "$(dirname "$0")" && pwd); D=${1:-$Y/../../ESP32-DroneID}; P=$D/firmware/esp32c5
if [ -e "$D" ] && [ "$(git -C "$D" config --local radar.carpeta 2>/dev/null)" != si ] \
   && { [ ! -d "$D/.git" ] || [ "$(git -C "$D" rev-parse -q --verify HEAD)" != $C ]; }; then
  echo "$D existe y no la armó este programa: no la toco. Borrala o elegí otra carpeta." >&2; exit 1
fi
[ -d "$D/.git" ] || git init -q "$D"
git -C "$D" config radar.carpeta si
# primero lo que usa internet: si se corta, lo que ya andaba queda como estaba
if [ "$(git -C "$D" rev-parse -q --verify HEAD)" != $C ]; then
  git -C "$D" fetch -q --depth 1 https://github.com/esevenboy/ESP32-DroneID $C
  git -C "$D" -c advice.detachedHead=false checkout -qf $C
fi
git -C "$D" submodule update -q --init --recursive --depth 1 third_party/esp-sdr
git -C "$D" checkout -qf $C
git -C "$D" apply "$Y/radar.patch"
cp "$Y"/main/* "$P/main/"
rm -f "$P/sdkconfig" # se vuelve a armar con las opciones de esta versión
echo "Listo: $(cd "$P" && pwd)"
