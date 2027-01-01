#!/bin/bash
# Prueba en una PC el programa de la pantalla (S3) y el detector de la C5, sin descargas y en un minuto. Sólo necesita gcc, git y python3.
set -e
R=$(cd "$(dirname "$0")/.." && pwd); M=$R/firmware/s3/main; D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
mkdir -p "$D/driver" "$D/freertos"
for h in driver/gpio driver/spi_master driver/uart esp_check esp_heap_caps esp_task_wdt esp_timer freertos/FreeRTOS freertos/task; do : > "$D/$h.h"; done
F="-g -O1 -fsanitize=address,undefined -fno-sanitize-recover=all -Wall -Wextra -Werror"; export ASAN_OPTIONS=detect_leaks=0
gcc $F -I"$M" "$R/pruebas/t_bordes.c" "$M/radar_core.c" "$M/radar_draw.c" -lm -o "$D/bordes"
gcc $F -I"$D" -I"$M" "$R/pruebas/t_main.c" "$M/radar_core.c" "$M/radar_draw.c" -lm -o "$D/main"
gcc $F -O2 -I"$R/firmware/c5" "$R/pruebas/t_c5.c" "$R/firmware/c5/sens.c" -lm -o "$D/c5"
echo "== casos borde"; "$D/bordes"; echo "== programa completo en una placa inventada"; "$D/main"; echo "== detector de la C5"; "$D/c5"
echo "== modo de captura"; mkdir "$D/cap"; python3 "$R/pruebas/t_captura.py" "$D/cap"
