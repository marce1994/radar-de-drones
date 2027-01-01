#!/bin/bash
# Prueba en una PC el programa de la pantalla (S3) y los detectores de la C5, sin descargas y en un minuto. Sólo necesita gcc y python3.
# Si ya corriste firmware/c5/preparar.sh, también compara el detector de ráfagas rápido con el original.
set -e
R=$(cd "$(dirname "$0")/.." && pwd); M=$R/firmware/s3/main; D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
mkdir -p "$D/driver" "$D/freertos"
for h in driver/gpio driver/spi_master driver/uart esp_check esp_heap_caps esp_task_wdt esp_timer freertos/FreeRTOS freertos/task; do : > "$D/$h.h"; done
F="-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror"; export ASAN_OPTIONS=detect_leaks=0
gcc $F -I"$M" "$R/pruebas/t_bordes.c" "$M/radar_core.c" "$M/radar_draw.c" -lm -o "$D/bordes"
gcc $F -I"$D" -I"$M" "$R/pruebas/t_main.c" "$M/radar_core.c" "$M/radar_draw.c" -lm -o "$D/main"
C=$R/firmware/c5/main; U=$R/ESP32-DroneID/firmware/esp32c5/main
gcc $F -O2 -I"$C" "$R/pruebas/t_c5.c" "$C/sens.c" "$C/sens_fast.c" -lm -o "$D/c5"
echo "== casos borde"; "$D/bordes"; echo "== programa completo en una placa inventada"; "$D/main"; echo "== detector de la C5"; "$D/c5"
if [ -f "$U/c5_detect.c" ]; then
  gcc $F -O2 -DCON_RAFAGAS -I"$C" -I"$U" "$R/pruebas/t_c5.c" "$C/sens.c" "$C/sens_fast.c" "$C/c5_fast.c" -lm -o "$D/c5r"; echo "== detector de ráfagas"; "$D/c5r"
fi
echo "== modo de captura"; mkdir "$D/cap"; python3 "$R/pruebas/t_captura.py" "$D/cap"
