<p align="center"><img src="img/demo.gif" alt="Simulación de lo que muestra la pantalla al acercarse a un drone" width="900"></p>

# Radar de drones

Un experimento de radio: un aparatito que avisa si hay un **drone DJI** cerca. Son dos plaquitas ESP32, una pantalla redonda y una antena. Solo escucha: no interfiere, no descifra y no ve el video de nadie.

> [!WARNING]
> **Experimental y sin probar en hardware.** Los algoritmos se probaron en PC con señales reales grabadas y el programa de la pantalla, en una placa simulada. Nadie armó uno todavía. Todos los números de esta página salen de simulaciones, salvo donde dice otra cosa.

| ✅ Lo que intenta hacer | ❌ Lo que no puede hacer |
|---|---|
| Avisar que hay una señal DJI cerca | Decir dónde está o a cuántos metros |
| Contar hasta 4 drones, si logra leer su ID | Saber de quién es o si te filma |
| Marcar si el mismo ID te sigue 5 min y 3 km | Ver drones de otras marcas |

**Pantalla vacía no significa que no haya drones.**

¿Querés armarlo? Leé [para qué no es](#para-qué-no-es) y empezá [por acá](#por-dónde-empezar).

## Para qué no es

**No es para esquivar controles de tránsito, y no sabemos si detecta los drones que se usan ahí.** En Argentina hay normas que prohíben vender, publicitar, instalar o llevar aparatos para eso. Dos que revisamos en diciembre de 2026:

- **Provincia de Buenos Aires:** [Ley 12.458](https://normas.gba.gob.ar/ar-b/ley/2000/12458/4406).
- **Ciudad de Buenos Aires:** [Ley 451](https://juristeca.jusbaires.gob.ar/compilacion-normativa-juristeca/ley-451/), punto 6.1.11, con multa y decomiso por llevarlos en el vehículo.

Puede haber otras. Antes de ponerlo en un auto, averiguá qué rige en tu zona. Esto no es asesoramiento legal.

## Por dentro

<p align="center"><img src="img/despiece.png" alt="Despiece en 3D con todas las partes" width="900"></p>

Mide 60 mm de diámetro por 36 de fondo, sin contar pie ni antena. Se imprime en 4 piezas (~47 g de ASA) y se alimenta por USB-C.

```mermaid
flowchart LR
  D([Drone DJI]) -. "2,4 / 5,8 GHz" .-> A[Antena]
  A --> C5["<b>XIAO ESP32-C5</b><br/>captura 0,8 ms a 20 MS/s<br/>busca el patrón DJI"]
  C5 -- "UART, 1 Mbaudio" --> S3["<b>XIAO ESP32-S3 Plus</b><br/>junta avisos, cuenta IDs"]
  G[GPS] --> S3
  S3 --> P[Pantalla redonda]
  S3 --> B[Buzzer]
```

## Las pantallas

<p align="center"><img src="img/pantallas.png" alt="Las seis pantallas del radar" width="900"></p>

El anillo muestra **intensidad de señal**: más chico es más fuerte. No es distancia ni dirección.

## Cómo escucha

<p align="center"><img src="img/senal.svg" alt="Saltos de canal del DroneID y prefijo cíclico" width="900"></p>

Los DJI usan OFDM, la misma técnica que el Wi-Fi y el 4G, y cada símbolo empieza con una copia de su propio final. El detector compara la señal con ella misma, corrida un símbolo útil $T_u$:

$$
z_s=\frac{\sum_n x[n]\,x^*[n+T_u]}{\tfrac12\sum_n\left(|x[n]|^2+|x[n+T_u]|^2\right)}
$$

$$
\rho=\max_{\text{fase}}\ \frac1L\left|\sum_{s=1}^{L}z_s\right|
$$

El ruido se cancela y la copia se acumula, así que encuentra señales **más débiles que el ruido**. El firmware original primero busca un salto de energía, y por eso necesita una señal mucho más fuerte.

<p align="center"><img src="img/sensibilidad.svg" alt="El modo presencia nota señales 14 dB más débiles" width="900"></p>

<details>
<summary><b>Detalles para curiosos</b></summary>

| | |
|---|---|
| Captura | 16.380 muestras de 10 + 10 bits a 20 MS/s |
| Separación de portadoras | 15 kHz (retardo de 1.333 muestras) y 30 kHz (667) |
| Umbral de ρ | 0,190 a 15 kHz · 0,215 a 30 kHz, y 2,5 veces el resto de las fases |
| Descarte de Bluetooth y tonos | Correlación a 0,2 µs mayor que 0,35 |
| Costo en la C5 | ~8 ms por captura (estimado), todo en enteros: el chip no tiene FPU |
| Memoria | 45 KB prestados del decodificador, que está libre en ese momento |
| Recorrido | 8 canales, 4 capturas en cada uno, ~1,5 s la vuelta |
| Para sonar | 3 avisos en 6 segundos |

El **DroneID** es un identificador que el drone manda cada 640 ms. En los modelos con O4 va cifrado y solo se lee un número de 4 bytes, que alcanza para distinguir un drone de otro.

</details>

## ¿Desde qué distancia avisa?

En simulación, depende mucho de la potencia del drone y de dónde esté la antena.

<p align="center"><img src="img/ruta.svg" alt="Porcentaje de viajes con aviso a más de 300 m" width="900"></p>

**Una antena en alto cambia todo.** La simulación supone campo abierto: no incluye lomas, camiones ni ciudad. Si el drone vuela solo sin mandar video, es mucho más difícil.

### Con señales grabadas de verdad

| Prueba | Resultado |
|---|---|
| ID de Mini 2 y Mavic Air 2, señal fuerte | 13 de 13 leídos |
| Video de Air 3S / Air 2S / Mini 5 Pro, en su mejor canal | ~88 % / ~80 % / ~49 % de las capturas |
| Falsas detecciones con Wi-Fi real | 26 en 38.688 capturas, antes del filtro de 3 avisos. La mitad, por un solo router |
| Matrice y otros DJI profesionales | **Sin probar:** no encontramos grabaciones públicas |

Cerca de un router molesto puede dar falsas alarmas. Si te pasa, subí `RC_PRES_ON` a 4 en `firmware/s3/main/radar_core.h`: avisa unos 50 m más tarde.

Pruebas rápidas, sin descargas y sin placas: `bash pruebas/rapidas.sh` (Linux con `gcc`). Todas: `bash pruebas/correr.sh <carpeta>` (baja 1,6 GB).

## Por dónde empezar

| Paso | Qué hacés | Seguís si… |
|---|---|---|
| **1** | Comprás **la C5 y su antena** y le [cargás el programa](#cargar-los-programas) | dice «la C5 está viva» |
| **2** | La probás cerca de un DJI tuyo o prestado, por USB | aparece «SEÑAL DJI» |
| **3** | Comprás el resto y probás la pantalla en modo demo | ves la demo |
| **4** | Imprimís, soldás y cerrás con la [guía de armado](docs/armar.md) | dice «Escuchando» |

El paso 2 es el que nadie probó todavía. Si no ves nada, **frená ahí y contalo**: también sirve.

## Qué comprar

**1. Para probar si funciona** (con una computadora por USB, sin soldar)

| Componente | Qué verificar | Link |
|---|---|---|
| Seeed XIAO ESP32-C5 | Que sea **C5**. Si no hay stock, esperá: C3 y C6 no sirven | [Mercado Libre](https://www.mercadolibre.com.ar/p/MLA86482731?matt_tool=76323530&matt_word=radar) |
| Antena SMA macho, 2,4 **y 5,8** GHz | Las dos bandas y pin al centro (SMA, no RP-SMA) | [Mercado Libre](https://www.mercadolibre.com.ar/antena-wi-fi-24ghz-sma-dobravel-3dbi-macho-pc-laptop-notebo/p/MLA2082448257?matt_tool=76323530&matt_word=radar) |
| Pigtail: cable de U.FL a SMA hembra, 10 cm | Conector **U.FL o IPEX1**, no IPEX4. La hembra lleva un **agujero** al centro (con pin es RP-SMA y no hace contacto) | [Mercado Libre](https://www.mercadolibre.com.ar/cable-wifi-pigtail-ufl-ipx-ipex-a-sma-hembra-10cm-113/up/MLAU3909850879?matt_tool=76323530&matt_word=radar) |

Y un cable USB-C **de datos**: los que solo cargan no sirven. Según Seeed, la C5 viene con una antenita plana de dos bandas. Si la tuya la trae, debería alcanzar para probar de cerca y podés dejar la SMA y el pigtail para después.

> [!IMPORTANT]
> **Poné la antena antes de enchufar la C5.** Va a presión en el conector redondo chiquito de la **C5**. La S3 tiene uno igual: ahí no va.

**2. El aparato completo**

| Componente | Qué verificar | Link |
|---|---|---|
| Seeed XIAO ESP32-S3 **Plus** | Versión Plus | [Mercado Libre](https://www.mercadolibre.com.ar/p/MLA2099719865?matt_tool=76323530&matt_word=radar) |
| Pantalla redonda 1,28" GC9A01, **de 45 mm** | Placa azul de **45,5 × 38 mm** y **7 pines** (RST, CS, DC, SDA, SCL, GND, VCC). Hay otras parecidas: compará forma y medidas | [Mercado Libre](https://www.mercadolibre.com.ar/pantalla-redonda-tft-ips-de-128-para-arduino/p/MLA57346102?matt_tool=76323530&matt_word=radar) |
| GPS GY-NEO6MV2 | Antena cerámica de 25 × 25 mm | [Mercado Libre](https://www.mercadolibre.com.ar/modulo-gps-gy-neo6mv2-con-antena-gy-neo-6mv2-arduino/up/MLAU1169686533?matt_tool=76323530&matt_word=radar) |
| Buzzer **activo** de 3 V | Suelto, con dos patas, de 12 × 9,5 mm. No el que viene en una plaquita | [Mercado Libre](https://www.mercadolibre.com.ar/buzzer-activo-3v-zumbador-12mm-x-95mm-arduino-nubbeo/up/MLAU304177562?matt_tool=76323530&matt_word=radar) |
| Pulsador metálico de 12 mm | **Momentáneo**, sin traba ni retención, y hasta 24 mm de largo por dentro, con las patas. El del link no dice el largo: preguntalo | [Mercado Libre](https://www.mercadolibre.com.ar/pulsador-metalico-12mm-led-azul-universal-divaio/up/MLAU6289469283?matt_tool=76323530&matt_word=radar) |

**¿Ya tenés la pantalla de 40 mm?** Es la de 40,4 × 37,5 mm y 8 pines, con BL. También sirve, pero es [más cara y tarda unos 25 días](https://www.mercadolibre.com.ar/pantalla-modulo-ips-lcd-redondo-128-arduino-raspberry-pi/up/MLAU6073940205?matt_tool=76323530&matt_word=radar). **Cada pantalla lleva su carcasa y su aro**: los archivos están en la [guía de armado](docs/armar.md#1-imprimir).

**Opcional:** una antena magnética para el techo. Tiene que ser SMA macho, de 2,4 y 5,8 GHz, y con cable de 1 m o menos: uno de 3 m se come casi toda la ventaja. No encontramos una para recomendar.

**3. Tornillos y materiales**

| Qué | Cuánto | Para qué |
|---|---|---|
| [Inserto de bronce M2](https://www.mercadolibre.com.ar/kit-220-insertos-roscados-tuerca-bronce-impresion-3d-m2-m6/p/MLA2142402546?matt_tool=76323530&matt_word=radar), **3 mm de largo y 3,5 mm por fuera** | 6 | 4 para la tapa y 2 para el aro. Los de 3,2 mm por fuera quedan flojos |
| [Tornillo M2 × 4, cabeza común](https://www.mercadolibre.com.ar/tornillo-metrico-m2-largo-4-mm-philips-m2x4-100-unidades/up/MLAU424561857?matt_tool=76323530&matt_word=radar) | 2 | El aro a la carcasa. Con la pantalla de 40 mm son 6: los otros 4 van del aro a la pantalla |
| [Tornillo M2 × 5](https://www.mercadolibre.com.ar/packx10u-tornillo-allen-fresado-m2-x5mm-acero-inoxidable/up/MLAU3693917338?matt_tool=76323530&matt_word=radar), cabeza **fresada** (cónica) | 4 | La tapa. Uno de 6 mm puede tocar el fondo y no apretar |
| [Transistor S8050](https://www.mercadolibre.com.ar/pack-5x-transistor-s8050-npn-25v-500ma-to92-arduino-nubbeo/up/MLAU219837253?matt_tool=76323530&matt_word=radar) | 1 | Prende el buzzer |
| [Resistencia de 1 kΩ](https://www.mercadolibre.com.ar/pack-10-resistencia-1k-14w-resistor-1000-ohm-nubbeo/up/MLAU264076720?matt_tool=76323530&matt_word=radar) | 1 | Entre la S3 y el transistor |
| [Cable fino, 28 o 30 AWG](https://www.mercadolibre.com.ar/1-metro-cable-plano-16-conductores-16-colores-28-awg/up/MLAU3799190262?matt_tool=76323530&matt_word=radar) | unos 3 m, varios colores | Las conexiones |
| [Termocontraíble de 2, 3 y 5 mm](https://www.mercadolibre.com.ar/kit-tubo-termocontraible-combo-650-piezas-1-a-10-mm-negro/up/MLAU4180328815?matt_tool=76323530&matt_word=radar) | un poco de cada uno | Tapar soldaduras y empalmes |
| Cinta doble faz | un poco | Fijar las placas a sus estantes |
| Almohadilla adhesiva para auto, 44 × 40 mm | 1 | Debajo del pie |
| Filamento ASA | ~47 g | La carcasa |

Comprá algún tornillo e inserto de más: son muy chicos y se pierden.

**4. Herramientas**

| Herramienta | Para qué |
|---|---|
| Soldador de punta fina y estaño | Los cables. También mete los insertos |
| Multímetro | Buscar cortos **antes** de enchufar. No lo saltees |
| Pelacables y alicate de corte | Preparar los cables |
| Destornillador para M2 | Según la cabeza de tus tornillos: Phillips PH0 o Allen |
| Pinza de punta | Sostener cables y ajustar las tuercas del botón y de la antena |
| Encendedor o pistola de calor | Achicar el termocontraíble |
| Calibre | Medir tus piezas antes de imprimir |
| Alcohol isopropílico | Limpiar donde va el adhesivo |
| Impresora 3D cerrada | O mandá a imprimir los [4 archivos de tu pantalla](docs/armar.md#1-imprimir) |

**Cuánto sale**, al 29 de diciembre de 2026: la primera tabla, unos **$37.000**. La segunda, unos **$71.000** con la pantalla de 45 mm (con la de 40 mm, $163.000). Los materiales con link, unos **$102.000** comprando los kits enteros; si te prestan tornillos, cable y termocontraíble, casi nada. Sin contar envíos, impresión ni herramientas.

<sub>Los links de Mercado Libre son de referido: si comprás desde ahí, me llevo una comisión y a vos te sale lo mismo. Son publicaciones de otros, vistas en diciembre de 2026: antes de pagar, compará con la columna «Qué verificar».</sub>

## Cargar los programas

> [!NOTE]
> La última versión del programa de la pantalla (S3) se probó en PC, pero todavía no se compiló con ESP-IDF. Si te da un error, abrí un *issue*.

Los comandos son para Ubuntu 24.04. **¿Tenés Windows?** Primero hacé [estos pasos](docs/windows.md) y después seguí acá.

**1. Preparar la computadora** (una sola vez; baja varios GB). Hace falta ESP-IDF, el programa oficial de Espressif, en un commit exacto:

```bash
sudo apt update
sudo apt install -y git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0
sudo usermod -aG dialout $USER     # permiso para usar el USB: cerrá sesión y volvé a entrar

cd ~
git init esp-idf && cd esp-idf
git remote add origin https://github.com/espressif/esp-idf
git fetch --depth 1 origin 25fe69f946311abdaf9ad56591f25fedbc20ac98
git checkout FETCH_HEAD
git submodule update --init --recursive --depth 1
./install.sh esp32c5,esp32s3
python3 tools/idf_tools.py install cmake ninja
```

Y bajá también este repo: `git clone` con la dirección del botón verde **Code**.

**2. Activar ESP-IDF.** Esto se repite **en cada terminal nueva**:

```bash
. ~/esp-idf/export.sh
```

**3. Cargar la C5.** Con la antena puesta y solo la C5 enchufada, desde la carpeta de este repo:

```bash
# Firmware abierto + el parche de este repo
git clone https://github.com/esevenboy/ESP32-DroneID
cd ESP32-DroneID
git checkout 612998684330b299bc477c519d63672d05e337aa
git submodule update --init --recursive
git apply ../firmware/c5/presencia-xiao-c5.patch
cd firmware/esp32c5
idf.py -B build/x -D SDKCONFIG=build/x/sdkconfig \
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;boards/xiao-esp32c5.defaults" \
  set-target esp32c5 build flash
```

**4. Probar solo la C5.** Desde la carpeta de este repo:

```bash
python firmware/c5/escuchar.py /dev/ttyACM0
```

```text
12:10:53 la C5 está viva                                               ← anda, aunque no haya drones
12:10:54 SEÑAL DJI, sin identificar   canal 2414.5 MHz, 2 de 4 capturas
12:10:54 DRONE IDENTIFICADO           ID ****90, señal 8.7 dB
```

«La C5 está viva» tiene que salir cada unos 10 segundos. Recién ahí prendé el drone **y el control**, con video en pantalla. Empezá a 20 metros.

**5. Cargar la S3.** Solo la S3 enchufada, desde la carpeta de este repo:

```bash
cd firmware/s3
idf.py set-target esp32s3 build flash
```

**6. Ver la demo, sin drone y sin C5.** Con la pantalla conectada, mantené apretado el botón mientras enchufás la S3 (o uní D5 con GND con un cablecito). Recorre los avisos durante 29 segundos con la palabra **DEMO** abajo. Prueba pantalla, buzzer y botón; **no prueba la radio**.

<details>
<summary><b>No me anda</b></summary>

| Qué pasa | Qué mirar |
|---|---|
| `idf.py: command not found` | Falta el paso 2 en esa terminal |
| No aparece ningún puerto | Cable de solo carga, casi siempre. Probá otro. `ls /dev/ttyACM*` tiene que mostrar uno |
| `Permission denied` en el puerto | Faltó cerrar sesión después de `usermod` |
| No conecta al cargar | Desenchufá, mantené **BOOT**, enchufá, soltá BOOT y repetí el comando |
| Hay más de un puerto | Agregá `-p /dev/ttyACM1` (el que corresponda) justo después de `idf.py` |
| La C5 no dice nada por USB | ¿Está unida a la S3? Entonces le contesta a la S3. Probala desconectada |
| «SEÑAL DJI» sin ningún drone | Puede ser un router. Alejate y compará |
| La pantalla dice «Sin radio» | Normal con la S3 sola. Con las dos, revisá los cables cruzados D6 y D7, y que la C5 tenga su programa |
| Pantalla negra | DC y CS cambiados, falta 3,3 V o, si tu pantalla tiene BL, ese cable |
| La imagen sale cabeza abajo | En `firmware/s3/main/main.c`, poné `ROTATE_180` en 0 y volvé a cargar |
| No suena | Buzzer pasivo en vez de activo, + y − al revés, o el transistor girado |
| El GPS no engancha | Tiene que ver el cielo. La primera vez puede tardar varios minutos |
| No detecta el drone | No quiere decir que no haya. Probá más cerca, con el video andando, y contalo en un *issue* |

`python firmware/c5/escuchar.py /dev/ttyACM0 --crudo` muestra también las líneas originales, con ID y ubicación: tapalas antes de compartir.

</details>

## Armarlo

<p align="center"><img src="img/conexiones.svg" alt="Diagrama con todos los cables: pantalla, S3, C5, GPS, botón y buzzer" width="720"></p>

La **[guía de armado](docs/armar.md)** tiene un dibujo por parte y la tabla cable por cable, el orden para soldar, cómo imprimir los [archivos](stl) y qué medir antes de darle corriente.

> [!CAUTION]
> Cargá y probá las dos placas **antes** de soldarlas entre sí. Ya unidas, **nunca enchufes los dos USB a la vez**: podés quemarlas.

## Ayudá a probarlo

Lo que más falta son pruebas reales. Si tenés un DJI y una XIAO C5, abrí un *issue* con modelo, distancia, lugar y lo que salió por el puerto serie. **Tapá los datos de ubicación y números de serie**, y solo con tu drone o con permiso.

- [ ] Detectar un DJI real a 20 y 50 m
- [ ] 48 horas sin drones: como mucho una falsa alarma cada 2 horas
- [ ] 300 m en campo abierto
- [ ] Imprimir y armar la carcasa
- [ ] Probar en movimiento, con acompañante

## Créditos

- [ESP32-DroneID](https://github.com/esevenboy/ESP32-DroneID) (GPL-3) y ESP-SDR de ESPARGOS: la base de la radio.
- Grabaciones: [OcuSync](https://github.com/huangjiansheng321-cloud/dji-drone-ocusync-research), [RUB-SysSec](https://github.com/RUB-SysSec/DroneSecurity) y [Wi-Fi real](https://zenodo.org/records/10456777) (CC BY 4.0). No están incluidas.
- Modelos 3D de Seeed Studio y Waveshare, usados en la imagen del despiece.

Licencia [GPL-3.0](LICENSE). Proyecto personal, sin relación con DJI.
