# Guía de armado

Antes de empezar: las dos placas **ya cargadas y probadas por separado** ([cómo](../README.md#cargar-los-programas)). Si nunca soldaste, practicá primero con cables sueltos o pedile ayuda a alguien.

> [!WARNING]
> **Nadie armó uno todavía.** Las medidas y conexiones se revisaron en el modelo 3D, en un laminador y en la documentación de las placas, no con piezas en la mano.

**Tené a mano** los [tornillos, materiales y herramientas de la lista](../README.md#qué-comprar).

## 1. Imprimir

Los [archivos](../stl) están en milímetros y **ya vienen apoyados en su mejor posición**. No los gires.

**La carcasa y el aro dependen de tu pantalla.** Medila antes de imprimir:

| Tu pantalla | Aro | Carcasa |
|---|---|---|
| **45 mm**, 7 pines | [`aro-pantalla-45.stl`](../stl/aro-pantalla-45.stl), 9 min | [`carcasa-pantalla-45.stl`](../stl/carcasa-pantalla-45.stl), 2 h 57 min |
| **40 mm**, 8 pines | [`aro.stl`](../stl/aro.stl), 12 min | [`carcasa.stl`](../stl/carcasa.stl), 2 h 46 min |

Las otras dos sirven para las dos: [`tapa.stl`](../stl/tapa.stl), 1 h 19 min, y [`pie.stl`](../stl/pie.stl), 1 h 11 min.

**Ninguna lleva soportes.** Los tiempos son de PrusaSlicer, con boquilla de 0,4, capas de 0,2 mm, 3 paredes y 20 % de relleno. Tu impresora puede dar otros.

- **Material: ASA.** Un auto al sol calienta mucho: el PLA se ablanda y el PETG queda justo. El ASA además aguanta el sol. Pide impresora cerrada y ventilar el cuarto. Para probar en casa, cualquier material sirve.
- **Imprimí primero el aro:** es chico y te muestra si tu impresora está dando la medida.
- **El pie entra desde atrás** y se desliza hasta el tope. Tiene 0,3 mm de juego: si entra duro, lijá la ranura.
- **Los estantes de la tapa son finitos** (1,6 mm). No hagas palanca con ellos.

**Medí tus piezas antes.** Esto es lo que entra:

| Pieza | Hasta |
|---|---|
| Pantalla de 45 mm | 45,5 × 38 mm, solapa de los pines de 23 mm. Vidrio y placa juntos, 3,1 mm de espesor |
| Pantalla de 40 mm | 40,4 × 37,5 mm, vidrio de 37,5 mm |
| GPS | placa de 36 × 26 mm, antena de 25 × 25 × 7,4 mm |
| Botón | rosca de 12 mm, tuerca de 16 mm. Desde la cabeza hacia adentro, 24 mm contando las patas |
| Buzzer | 12 mm de diámetro × 9,5 mm |
| Conector SMA | rosca de 6,35 mm (1/4") |
| Ficha del cable USB-C | 13 × 6,4 mm. Una más gorda no entra hasta el fondo |

## 2. Los cables

<p align="center"><img src="../img/conexiones.svg" alt="Diagrama con todos los cables: pantalla, S3, C5, GPS, botón y buzzer" width="720"></p>

La serigrafía de la placa dice D0, D1… Usá esos nombres. Los colores del dibujo son sólo para seguir cada cable: no hace falta que coincidan con los tuyos.

<p align="center"><img src="../img/cables-s3.svg" alt="Qué va en cada uno de los 14 pines de la S3" width="560"></p>

| Desde | Hasta | Para qué |
|---|---|---|
| S3 **D10** | Pantalla **DIN** | datos |
| S3 **D8** | Pantalla **CLK** | reloj |
| S3 **D1** | Pantalla **CS** | |
| S3 **D3** | Pantalla **DC** | |
| S3 **D0** | Pantalla **RST** | |
| S3 **D4** | Pantalla **BL** | luz |
| S3 **D7** | C5 **D6** | la C5 habla |
| S3 **D6** | C5 **D7** | la S3 pide |
| S3 **D9** | GPS **TX** | posición. El RX del GPS queda sin conectar |
| S3 **D5** | Botón, una pata | la otra pata va a GND |
| S3 **D2** | Resistencia de 1 kΩ | la otra punta va a la **base** del transistor |

**La alimentación son tres empalmes:**

<p align="center"><img src="../img/cables-empalmes.svg" alt="Los tres empalmes, 5 V, 3,3 V y GND, y qué se une en cada uno" width="560"></p>

| Empalme | Une |
|---|---|
| **5 V** | S3 `5V` · C5 `5V` · GPS `VCC` |
| **3,3 V** | S3 `3V3` · Pantalla `VCC` · Buzzer **+** |
| **GND** | S3 · C5 · Pantalla · GPS · emisor del transistor · botón |

> [!CAUTION]
> **Los pines D0 a D10 aguantan 3,3 V, no 5 V.** Un cable de 5 V en uno de ellos quema la placa. Fijate también qué dice tu GPS: el GY-NEO6MV2 trae regulador y va a 5 V; si el tuyo dice «3.3V», va al empalme de 3,3 V.

**El buzzer** pide más corriente de la que conviene sacar de un pin, así que lo maneja el transistor:

<p align="center"><img src="../img/cables-buzzer.svg" alt="Emisor a GND, base a la S3 D2 con una resistencia de 1 kΩ, colector al negativo del buzzer y 3,3 V al positivo" width="560"></p>

Con la cara plana del S8050 hacia vos y las patas para abajo, suele ser **emisor, base, colector**. Cambia según el fabricante: confirmalo en la hoja de datos del tuyo.

**La pantalla de 45 mm** dice SDA donde el dibujo dice DIN, y SCL donde dice CLK. No tiene BL: el pin D4 de la S3 queda sin conectar. Los colores del cable no son un estándar, guiate siempre por el nombre impreso. Si tu botón tiene luz, trae patas de más: con el multímetro buscá las dos que pitan **sólo al apretar** y dejá el resto sin usar.

## 3. El orden

1. **Insertos.** Los seis de bronce, con el soldador caliente, derechos y sin fuerza, hasta quedar al ras: cuatro en las torres de la carcasa, para la tapa, y dos a los costados de la pantalla, para el aro.
2. **Los tres empalmes:** GND, 5 V y 3,3 V. Termocontraíble en cada uno.
3. **La pantalla.** Poné la antena en la C5, que ya comparte los 5 V, y mirá la [demo](../README.md#cargar-los-programas) uniendo D5 con GND al enchufar la S3. Si se ve, seguí.
4. **El enlace** entre la C5 y la S3. Van cruzados: D6 con D7 y D7 con D6.
5. **GPS, buzzer con su transistor y botón**, en ese orden.
6. **El cable de antena definitivo, al final**, en el conector chiquito de la **C5**. Se aprieta derecho hasta sentir un clic; se arranca fácil si tirás del cable.

Desenchufá siempre antes de soldar.

## 4. Antes de darle corriente

Con todo desenchufado y el multímetro en continuidad (el que pita):

- [ ] Entre **5 V y GND**: no queda pitando
- [ ] Entre **3,3 V y GND**: no queda pitando
- [ ] Entre **5 V y 3,3 V**: no queda pitando
- [ ] La antena está puesta, y en la C5

Enchufá **solo el USB de la S3**. Con ese se alimenta todo.

| Lo que ves | Significa |
|---|---|
| **«Escuchando»** | Las dos placas se hablan. Está listo |
| **«Sin radio»** más de unos segundos | La S3 anda, pero no escucha a la C5: revisá D6 y D7 |
| Nada, o **algo quema** | Desenchufá ya y revisá los empalmes |

## 5. Cerrar

- Las placas apoyan en sus estantes, pero nada las sujeta: pegalas con cinta doble faz. No tapes la antena cerámica del GPS.
- **La pantalla de 45 mm** entra derecha desde atrás, con los pines **arriba**. Soldá los cables a los pines antes de ponerla: una ficha común queda muy justa. El aro la aprieta por el borde, con dos M2 × 4 a la carcasa. Si baila, pegá una tirita de cinta en el aro.

<p align="center"><img src="../img/pantalla-45.png" alt="La pantalla de 45 mm vista desde atrás: entra con los pines arriba y el aro la aprieta por el borde" width="720"></p>

- **La de 40 mm** lleva seis M2 × 4 en el aro: cuatro a la pantalla y dos a la carcasa.
- La tapa, los cuatro M2 × 5 fresados. Ajustá suave.
- **El cable de la antena** recorre unos 3 cm, así que sobra: uno de 15 también entra. Enrollá el resto en un óvalo suelto entre la C5 y el GPS, sin dobleces cerrados.
- Que ningún cable quede apretado, sobre todo el de la antena.

## 6. Si va en un auto

Primero leé [para qué no es](../README.md#para-qué-no-es): en algunos lugares llevarlo puede traer una multa.

- **Lejos de los airbags** y sin tapar la vista. Que nada quede suelto en un choque.
- La antena, en alto y afuera: adentro escucha peor.
- El GPS necesita ver el cielo por el parabrisas.
- Se prueba con acompañante. El que maneja no lo mira.

**Para reprogramar una placa ya armada:** desenchufá el USB de la otra. Nunca los dos a la vez.
