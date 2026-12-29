# Capturar señales con la C5 y la computadora

Herramienta de banco, **aparte del aparato**. Sirve para enchufar la C5 sola a la computadora y guardar lo que capta su antena, para mirarlo después o ajustar el detector con señales reales. El programa del aparato terminado no lleva nada de esto.

> [!NOTE]
> Se probó en PC con una placa inventada. **Todavía no se compiló con ESP-IDF ni se usó con una C5 real.**

Hacen falta la C5, su antena y un cable USB de datos. Antes seguí los pasos 1 y 2 de [Cargar los programas](../../README.md#cargar-los-programas).

## 1. Cargar el programa de captura

Va en una copia separada del firmware, así no se mezcla con la del aparato. Con la antena puesta:

```bash
cd ~/radar-de-drones
git clone https://github.com/esevenboy/ESP32-DroneID ESP32-DroneID-captura
cd ESP32-DroneID-captura
git checkout 612998684330b299bc477c519d63672d05e337aa
git submodule update --init --recursive
git apply ../firmware/c5/presencia-xiao-c5.patch
git apply ../herramientas/captura/captura-c5.patch
cd firmware/esp32c5
idf.py -B build/captura -D SDKCONFIG=build/captura/sdkconfig \
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/xiao-esp32c5.defaults" \
  set-target esp32c5 build flash
```

La placa guarda un solo programa por vez: este reemplaza al que tenía. Para volver al del aparato, [cargalo de nuevo](#4-volver-al-programa-del-aparato).

## 2. Capturar

```bash
cd ~/radar-de-drones
python herramientas/captura/capturar.py /dev/ttyACM0 --nota "sin drone, en casa"
```

```text
12:10:53  1  canal 2429.5 MHz  sin aviso
12:10:55  2  canal 2459.5 MHz  SEÑAL DJI
```

Los archivos quedan en `capturas/`. Se corta con **Ctrl+C**.

- Si el detector encuentra algo, manda una captura de ese canal cada 2 segundos como mucho.
- Si no encuentra nada, igual manda una de cada canal cada 20 segundos, para ver qué hay de fondo y qué se le escapa.
- `--solo-avisos` guarda solo las que tuvieron aviso, `--canal 2429` solo ese canal, y `--hasta 50` corta al llegar a 50.

**Qué conviene grabar**, cambiando la nota cada vez:

1. Sin drone, con el Wi-Fi de tu casa: las falsas alarmas salen de acá.
2. Tu drone y el control prendidos, con video, a 5, 20 y 50 metros. Fijá la transmisión en 2,4 GHz y después en 5,8.
3. Lo mismo, pero solo con el control prendido.

Si dice **SATURADA**, alejá el drone. Si dice «captura incompleta», se perdió parte en el cable: la descarta entera. Si pasa seguido, probá otro cable o puerto.

## 3. Mirarlas

```bash
python herramientas/captura/ver.py capturas
```

Deja un dibujo `.png` al lado de cada una: 0,8 milésimas de segundo de izquierda a derecha y 20 MHz de abajo a arriba (según la placa, puede salir invertido). El video de un DJI es una banda ancha y pareja; el Wi-Fi, bloques sueltos; el Bluetooth, rayas finas.

Son archivos [SigMF](https://github.com/sigmf/SigMF): el `.sigmf-data` tiene la señal y el `.sigmf-meta`, el canal, la hora, tu nota y los números del detector. También se abren con programas de radio como inspectrum o GNU Radio.

**Probar otros umbrales del detector** sin volver a salir (Linux, con `gcc`):

```bash
cd ~/radar-de-drones/herramientas/captura
gcc -O2 -DSENS_RHO15=170 -DSENS_RHO30=200 -I../../firmware/c5 repasar.c ../../firmware/c5/sens.c -lm -o repasar
./repasar ../../capturas/*.sigmf-data
```

Los de fábrica son 190 y 215. Más bajos encuentran señales más débiles, pero dan más falsas alarmas: comparalos siempre con las capturas sin drone.

## 4. Volver al programa del aparato

Si ya lo habías compilado:

```bash
cd ~/radar-de-drones/ESP32-DroneID/firmware/esp32c5
idf.py -B build/x flash
```

Si no, es el paso 3 de [Cargar los programas](../../README.md#cargar-los-programas).

> [!CAUTION]
> Una captura puede tener el **número de serie y la ubicación** de un drone y de quien lo maneja. Grabá solo el tuyo o con permiso, y no publiques los archivos sin revisar eso. Git ignora la carpeta `capturas/`, así no se suben por error.
