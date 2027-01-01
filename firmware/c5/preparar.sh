#!/bin/bash
# Arma el programa de la C5: baja ESP32-DroneID en el commit probado y le agrega lo de esta carpeta (main/ y radar.patch).
# Uso: bash firmware/c5/preparar.sh [carpeta]      Sin carpeta: ESP32-DroneID, al lado del README.
# Si la carpeta ya existe la pone al día, y se pierde lo que hayas cambiado ahí adentro: cambiá firmware/c5 y volvé a correrlo.
set -euo pipefail
C=612998684330b299bc477c519d63672d05e337aa
Y=$(cd "$(dirname "$0")" && pwd); D=${1:-$Y/../../ESP32-DroneID}
if [ -d "$D" ]; then D=$(cd "$D" && pwd); else D=$(cd "$(dirname "$D")" && pwd)/$(basename "$D"); fi
armar() {
  git -C "$1" read-tree $C; git -C "$1" apply --cached --check "$Y/radar.patch" # si no entra, no se toca ningún archivo
  git -C "$1" checkout -qf $C
  git -C "$1" apply "$Y/radar.patch"
  cp "$Y"/main/* "$1/firmware/esp32c5/main/"
  rm -f "$1/firmware/esp32c5/sdkconfig" # se vuelve a armar con las opciones de esta versión
}
# la marca que deja este programa: el commit que bajó entero. Se busca sólo en esa carpeta, no en las de más arriba
M=$(git --git-dir="$D/.git" config --local radar.commit 2>/dev/null || :)
if [ -e "$D" ] && [ -z "$M" ]; then
  echo "$D existe y no la armó este programa: no la toco. Borrala, movela o elegí otra carpeta." >&2; exit 1
fi
if [ "$M" = $C ]; then armar "$D"
else # se arma aparte y se cambia recién cuando está entera: si algo falla, lo que había queda como estaba
  T=$(mktemp -d "$D.XXXXXX"); trap '[ -e "$D" ] || [ ! -e "$T/viejo" ] || mv "$T/viejo" "$D"; rm -rf "$T"' EXIT
  git init -q "$T/n"
  git -C "$T/n" fetch -q --depth 1 https://github.com/esevenboy/ESP32-DroneID $C
  git -C "$T/n" -c advice.detachedHead=false checkout -q $C
  git -C "$T/n" submodule update -q --init --recursive --depth 1 third_party/esp-sdr
  armar "$T/n"
  git -C "$T/n" config radar.commit $C
  if [ -n "$M" ]; then mv "$D" "$T/viejo"; fi
  mv "$T/n" "$D"
fi
echo "Listo: $D/firmware/esp32c5"
