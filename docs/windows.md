# Windows: preparar la PC

Windows 11 puede correr Ubuntu adentro (se llama WSL2) y pasarle el USB de la placa. Después usás los mismos comandos que en Linux.

> Sale de la documentación de [Microsoft](https://learn.microsoft.com/es-es/windows/wsl/connect-usb) y [Espressif](https://docs.espressif.com/projects/vscode-esp-idf-extension/en/latest/additionalfeatures/wsl.html). **No lo probamos en una PC con Windows.** Si algo no coincide, abrí un *issue*.

## Una sola vez

**1.** Abrí **PowerShell como administrador** e instalá Ubuntu. Reiniciá si te lo pide y elegí usuario y contraseña:

```powershell
wsl --install -d Ubuntu-24.04
```

**2.** En la misma PowerShell, instalá el programa que comparte el USB. Cerrala y volvé a abrirla:

```powershell
winget install --interactive --exact dorssel.usbipd-win
```

**3.** Abrí **Ubuntu** desde el menú Inicio y bajá este repo ahí adentro:

```bash
cd ~
git clone https://github.com/marce1994/radar-de-drones
cd radar-de-drones
```

**4.** Hacé el paso 1 de [Cargar los programas](../README.md#cargar-los-programas), dentro de Ubuntu. Donde dice cerrar sesión, corré `wsl --shutdown` en PowerShell y abrí Ubuntu de nuevo.

## Cada vez que enchufás una placa

Dejá la ventana de Ubuntu abierta. En PowerShell **como administrador**:

```powershell
usbipd list
```

Buscá la línea que aparece al enchufar la placa (suele decir *USB JTAG/serial debug unit*, con `303a:1001`) y anotá su BUSID, por ejemplo `2-1`:

```powershell
usbipd bind --busid 2-1
usbipd attach --wsl --busid 2-1
```

En Ubuntu tiene que aparecer el puerto:

```bash
ls /dev/ttyACM*
```

Listo: seguí con el paso 2 de [Cargar los programas](../README.md#cargar-los-programas).

## Si algo falla

| Qué pasa | Qué hacer |
|---|---|
| Desaparece `/dev/ttyACM0` después de cargar o de reenchufar | Repetí `usbipd attach …`. El `bind` se hace una sola vez por placa y conector |
| `usbipd` no se reconoce | Cerrá PowerShell y abrila de nuevo |
| No aparece en `usbipd list` | Cable de solo carga, o entrá en modo carga: mantené **BOOT** mientras enchufás |
| Dice que no hay una distribución WSL 2 abierta | Abrí Ubuntu y dejala abierta |
| Tenés Windows 10 | Actualizá con `wsl --update`. Microsoft dice que puede andar, sin asegurarlo |
