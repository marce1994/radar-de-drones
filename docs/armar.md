# Guía de armado

Antes de empezar: las dos placas **ya cargadas, y la C5 probada con un drone** ([cómo](../README.md#cargar-los-programas)). Si nunca soldaste, practicá primero con cables sueltos o pedile ayuda a alguien.

> [!WARNING]
> **Nadie armó uno todavía.** Simulamos el armado en la computadora: las piezas entran sin chocar, los 25 cables tienen lugar y casi todas las impresiones con errores normales encajan. Pero nadie lo hizo con piezas en la mano.

**Tené a mano** los [tornillos, materiales y herramientas de la lista](../README.md#qué-comprar).

## 1. Imprimir

Los [archivos](../stl) están en milímetros y **ya vienen apoyados en su mejor posición**. No los gires.

**La carcasa y el aro dependen de tu pantalla.** Medila antes de imprimir:

| Tu pantalla | Aro | Carcasa |
|---|---|---|
| **45 mm**, 7 pines | [`aro-pantalla-45.stl`](../stl/aro-pantalla-45.stl), 9 min | [`carcasa-pantalla-45.stl`](../stl/carcasa-pantalla-45.stl), 2 h 58 min |
| **40 mm**, 8 pines | [`aro.stl`](../stl/aro.stl), 12 min | [`carcasa.stl`](../stl/carcasa.stl), 2 h 47 min |

**La tapa y el pie son iguales para las dos pantallas:** [`tapa.stl`](../stl/tapa.stl), 1 h 26 min, y [`pie.stl`](../stl/pie.stl), 1 h 11 min.

**¿No tenés impresora?** Abrí cada archivo y tocá el botón de descarga (la flechita, arriba a la derecha). Mandá los cuatro con este texto: *«ASA, sin soportes, capas de 0,2 mm, 3 paredes, 20 % de relleno, sin girar las piezas»*.

**Ninguna lleva soportes** (las columnitas descartables que sostienen lo que queda en el aire). Los tiempos son de PrusaSlicer, con boquilla de 0,4, capas de 0,2 mm, 3 paredes y 20 % de relleno. Tu impresora puede dar otros.

- **Material: ASA.** Un auto al sol calienta mucho: el PLA se ablanda y el PETG queda justo. El ASA además aguanta el sol. Pide impresora cerrada y ventilar el cuarto. Para probar en casa, cualquier material sirve.
- **Imprimí primero el aro:** es chico y te muestra si tu impresora está dando la medida.
- **El pie entra desde atrás** y se desliza hasta el tope. Tiene 0,3 mm de juego: si entra duro, lijá la ranura.
- **Si algún agujero quedó chico,** pasale una mecha a mano o una lima redonda. Es lo más común al imprimir.
- **¿Usaste archivos bajados antes del 29 de diciembre a la tarde?** Bajalos de nuevo: corregimos los agujeros y corrimos dos tornillos. Una tapa vieja no va con una carcasa nueva.
- **Los estantes de la tapa son finitos** (1,6 mm). No hagas palanca con ellos.

**Medí tus piezas antes.** Esto es lo que entra:

| Pieza | Hasta |
|---|---|
| Pantalla de 45 mm | 45,5 × 38 mm, solapa de los pines de 23 mm. Vidrio y placa juntos, 3,1 mm de espesor |
| Pantalla de 40 mm | 40,4 × 37,5 mm, vidrio de 37,5 mm |
| GPS | placa de 36 × 26 mm, antena de 25 × 25 × 8 mm |
| C5 y S3 | 21 × 17,8 mm y hasta 5,2 mm de alto, sin tiras de pines |
| Botón | rosca de 12 mm de diámetro y al menos 8 de largo, tuerca de 14 mm entre caras. Desde la cabeza hacia adentro, 24 mm contando las patas |
| Buzzer | 12 mm de diámetro × 9,5 mm |
| Conector SMA | rosca de 6,35 mm (1/4") |
| Ficha del cable USB-C | 13 × 6,8 mm. Una más gorda queda apoyada afuera y debería conectar igual |

## 2. Los cables

<p align="center"><img src="../img/conexiones.svg" alt="Diagrama con todos los cables: pantalla, S3, C5, GPS, botón y buzzer" width="720"></p>

La serigrafía de la placa dice D0, D1… Usá esos nombres. Los colores del dibujo son sólo para seguir cada cable: no hace falta que coincidan con los tuyos.

<p align="center"><img src="../img/cables-s3.svg" alt="Qué va en cada uno de los 14 pines de la S3" width="560"></p>

| Desde | Hasta | Para qué |
|---|---|---|
| S3 **D10** | Pantalla **SDA** (o **DIN**) | datos |
| S3 **D8** | Pantalla **SCL** (o **CLK**) | reloj |
| S3 **D1** | Pantalla **CS** | |
| S3 **D3** | Pantalla **DC** | |
| S3 **D0** | Pantalla **RST** | |
| S3 **D4** | Pantalla **BL** | luz. Sólo la de 40 mm: con la de 45 queda sin conectar |
| S3 **D7** | C5 **D6** | la C5 habla |
| S3 **D6** | C5 **D7** | la S3 pide |
| S3 **D9** | GPS **TX** | posición. El RX del GPS queda sin conectar |
| S3 **D5** | Botón, una pata | la otra pata va a GND |
| S3 **D2** | Resistencia de 1 kΩ | la otra punta va a la **base** del transistor |

**Largo de los cables:** 15 cm los de la pantalla y el botón, para poder abrir la tapa después. Entre las piezas de la tapa, 10 cm alcanzan.

**La alimentación son tres empalmes.** Un empalme son varios cables pelados, retorcidos y soldados en una sola unión, tapada con termocontraíble:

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

Con la cara plana del S8050 hacia vos y las patas para abajo, suele ser **emisor, base, colector**. Cambia según el fabricante: confirmalo buscando «S8050 datasheet» más las letras que trae impresas el tuyo.

**El 3V3 de la C5 no se conecta.** Se alimenta por su pin 5 V. **Si tu botón tiene luz**, trae patas de más: con el multímetro buscá las dos que pitan **sólo al apretar** y dejá el resto sin usar.

## 3. El orden

1. **Insertos.** Los seis de bronce, con el soldador caliente, derechos y sin fuerza, hasta quedar al ras: cuatro en las torres de la carcasa, para la tapa, y dos a los costados de la pantalla, para el aro.
2. **Los tres empalmes:** GND, 5 V y 3,3 V. Acordate de poner el termocontraíble en los cables **antes** de soldar. Soldá ya las puntas que van a los pines `5V`, `3V3` y `GND` de la S3, y a los `5V` y `GND` de la C5. Las de la pantalla, el GPS, el buzzer, el transistor y el botón quedan sueltas hasta su paso.
3. **La pantalla.** Soldá sus siete cables (ocho en la de 40 mm). No la pongas todavía en la carcasa.
4. **Medí** los tres pares del [punto 4](#4-antes-de-darle-corriente) y **tapá con cinta, una por una, las puntas que quedaron sueltas**. La de 5 V que espera al GPS quema la placa si toca un pin.
5. **La demo.** Poné el cable de antena en la C5 con la antena enroscada (si se arrancó, va a presión hasta sentir un clic), uní D5 con GND con un cablecito y enchufá la S3. Tenés que ver [la demo](../README.md#cargar-los-programas), y al final «Sin radio»: es lo normal en este punto. Desenchufá.
6. **El enlace** entre la C5 y la S3. Van cruzados: D6 con D7 y D7 con D6.
7. **El GPS y el buzzer** con su transistor y su resistencia. Cortá las patas que sobren y cubrí cada una con termocontraíble: el transistor y la resistencia quedan colgando de sus cables.
8. **El botón.** Soldale sus dos cables, pasalos **desde afuera** por el agujero del costado de la carcasa, enhebrá la tuerca por adentro y ajustala. Recién ahí soldá las otras puntas: una a D5 y la otra al cable suelto que dejaste en el empalme GND. Si lo soldás antes, no entra más.
9. **Revisá que el cable de antena siga firme** en el conector chiquito de la C5. Se arranca fácil si tirás de él.

Desenchufá siempre antes de soldar. Después de cada cable, comprobá con el multímetro que sus dos puntas pitan entre sí, y que no pitan con el pin de al lado.

## 4. Antes de darle corriente

Se hace dos veces: antes de la demo y al terminar de soldar. Con todo desenchufado y el multímetro en continuidad (el que pita):

- [ ] Entre **5 V y GND**: no queda pitando
- [ ] Entre **3,3 V y GND**: no queda pitando
- [ ] Entre **5 V y 3,3 V**: no queda pitando
- [ ] La antena está puesta, y en la C5

Enchufá **solo el USB de la S3**. Con ese se alimenta todo. Cuando termines de soldar, enchufala una vez con el botón apretado: la demo tiene que **sonar**. Así probás también el botón y el buzzer antes de cerrar.

| Lo que ves | Significa |
|---|---|
| **«Escuchando»** | Las dos placas se hablan. Está listo |
| **«Sin radio»** hasta 20 segundos | Normal: está arrancando |
| **«Sin radio»** más tiempo | La S3 anda, pero no escucha a la C5: revisá D6 y D7 |
| Nada, o **algo quema** | Desenchufá ya y revisá los empalmes |

## 5. Cerrar

**En la tapa.** Nada encaja a presión: fijá cada placa con cinta doble faz **fina**. La de espuma las levanta y el USB no entra en su ranura. Tampoco dejes estaño asomando por debajo.

<p align="center"><img src="../img/tapa.svg" alt="La tapa por dentro: GPS arriba con la antena cerámica hacia arriba, conector de antena al centro, buzzer a la izquierda, C5 en el estante de arriba de las placas y S3 en el de abajo" width="640"></p>

1. **S3**, en el estante de más abajo. **C5**, en el siguiente. El USB de cada una apunta a su ranura.
2. **GPS**, arriba, entre los dos topes. El chip plateado va hacia **abajo** y la antena cerámica (el cuadradito claro), hacia el cielo. Si la antena vino suelta con su cablecito, pegala centrada en la cara de atrás de la placa.
3. **Buzzer**, dentro del anillo de la tapa, con su agujero hacia los agujeritos.
4. **Conector de la antena:** desenroscá la antena y pasalo desde adentro, con la arandela y la tuerca por afuera. Sostenelo de adentro con la pinza mientras apretás.
5. **El cable de la antena** recorre unos 3 cm, así que sobra: uno de 15 también entra. Enrollá el resto en un óvalo suelto entre la C5 y el GPS, sin dobleces cerrados.

**En la carcasa**, donde ya está el botón:

6. **La pantalla de 45 mm** entra derecha desde atrás, con los pines **arriba**, del lado contrario al pie. El aro la aprieta por el borde, con dos M2 × 4 a la carcasa. Si baila, pegá una tirita de cinta en el aro. La de **40 mm** lleva seis M2 × 4: cuatro del aro a la pantalla y dos del aro a la carcasa.

<p align="center"><img src="../img/pantalla-45.png" alt="La pantalla de 45 mm vista desde atrás: entra con los pines arriba y el aro la aprieta por el borde" width="720"></p>

**Al final:**

7. Acercá la tapa mirando que ningún cable quede apretado, sobre todo el de la antena.
8. Poné los cuatro M2 × 5 fresados. Ajustá suave.
9. Deslizá el pie desde atrás, pegale la almohadilla abajo y enroscá la antena.
10. **Tapá con cinta la ranura de arriba**, la de la C5. El cable va siempre en la **de abajo**, la más cercana al pie: es la S3.

## 6. Si va en un auto

Primero leé [para qué no es](../README.md#para-qué-no-es): en algunos lugares llevarlo puede traer una multa.

- **Lejos de los airbags** y sin tapar la vista. Que nada quede suelto en un choque.
- La antena, en alto y afuera: adentro escucha peor.
- El GPS necesita ver el cielo por el parabrisas.
- **No lo dejes al sol con el auto estacionado.** El tablero puede pasar los 70 °C, y Seeed da 65 °C como máximo para la S3 Plus.
- Se prueba con acompañante. El que maneja no lo mira.

**Para reprogramar una placa ya armada:** la ranura de abajo es la S3 y la de arriba, la C5. Desenchufá siempre la otra: **nunca las dos a la vez**.
