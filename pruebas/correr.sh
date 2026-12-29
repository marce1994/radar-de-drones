#!/bin/bash
# Repite todas las pruebas en una carpeta de trabajo. Uso: bash pruebas/correr.sh <carpeta>
# Necesita git, curl, python3 con venv, ~5 GB libres y unos 8 GB de RAM. Baja 1,6 GB de Wi-Fi real de Zenodo.
set -e
R=$(cd "$(dirname "$0")/.." && pwd); mkdir -p "$1"; cd "$1"; mkdir -p ext wifi
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1; J=${J:-5}
cp "$R"/pruebas/*.py "$R"/pruebas/*.c "$R"/pruebas/build.sh "$R"/firmware/c5/sens.* .; rm -rf s3; cp -r "$R/firmware/s3" s3
[ -d v ] || { python3 -m venv v; v/bin/pip -q install numpy scipy h5py pillow ziglang; }
[ -d ext/a_droneid ] || { git clone -q https://github.com/esevenboy/ESP32-DroneID ext/a_droneid
  (cd ext/a_droneid; git checkout -q 612998684330b299bc477c519d63672d05e337aa; git submodule update -q --init --recursive; git apply "$R/firmware/c5/presencia-xiao-c5.patch"); }
[ -d ext/r_dji-drone-ocusync-research ] || git clone -q --depth 1 https://github.com/huangjiansheng321-cloud/dji-drone-ocusync-research ext/r_dji-drone-ocusync-research
[ -d ext/c_rub ] || GIT_LFS_SKIP_SMUDGE=1 git clone -q --depth 1 https://github.com/RUB-SysSec/DroneSecurity ext/c_rub
for c in CH1 CH6 CH11; do curl -sSL -C - -o wifi/${c}_Normal_P2.zip https://zenodo.org/api/records/10456777/files/${c}_Normal_P2.zip/content || true; done
(cd wifi; md5sum -c <<'M'
ad6cde9d0a9893ce3a9cd491b323a8bf  CH1_Normal_P2.zip
cd5bb912aa4a446f20ed1d3e647e87da  CH6_Normal_P2.zip
c0a59aa64c76d8050dfb443b12507d89  CH11_Normal_P2.zip
M
)
bash "$R/pruebas/rapidas.sh"
bash build.sh sens.c
echo "== logica de la S3"; v/bin/python t_core.py | tail -1
echo "== rafagas reales"; v/bin/python t_real.py | grep '=>'
echo "== sensibilidad, video y señales sinteticas"
{ for s in 1 2 3 4 5 6 7 8; do echo "t_sens.py $s 3 > ts$s.txt"; done; for s in 1 2 3 4 5 6; do echo "t_noise.py $s > tn$s.txt"; done
  for k in Air_2S Air_3S Mini_5_Pro; do echo "t_vid.py '${k//_/ }' > tv$k.txt"; done; } | xargs -P $J -d '\n' -I{} sh -c 'v/bin/python {}'
cat tn*.txt | awk '{n+=$2;f+=$5}END{print n" capturas sinteticas, "f" falsas"}'
echo "== viajes"; for r in 0 10 20; do for a in 1 4; do echo "road.py 600 $a 110 $r 777 > road_$a$r.txt"; done; done | xargs -P $J -d '\n' -I{} sh -c 'v/bin/python {}'; cut -c1-110 road_110.txt road_410.txt
echo "== punta a punta"; v/bin/python e2e.py 0
{ for s in $(seq 101 124); do echo "e2e.py $s > p_$s.txt"; done; for s in $(seq 201 212); do echo "e2e.py $s sin > s_$s.txt"; done; } | xargs -P $J -d '\n' -I{} sh -c 'v/bin/python {}'
echo "avisaron $(grep -l ' pres' p_*.txt | wc -l) de 24 con drone y $(grep -l ' pres' s_*.txt | wc -l) de 12 sin drone"
echo "== Wi-Fi real"; for c in CH1 CH6 CH11; do for q in 0 1 2; do echo "$c $q 3"; done; done | xargs -P 3 -L 1 v/bin/python hold.py
v/bin/python alarma.py; v/bin/python graf.py
v/bin/python graf_ruta.py . g/ruta.svg
