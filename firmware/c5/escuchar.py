#!/usr/bin/env python3
"""Escucha la C5 por USB y traduce lo que dice. Uso, con ESP-IDF activado:
    python escuchar.py /dev/ttyACM0            (en Windows: COM3)
    python escuchar.py /dev/ttyACM0 --crudo    muestra además las líneas originales, con ID y ubicación
Se corta con Ctrl+C. No hace falta un drone para saber si la placa anda: tiene que aparecer "la C5 está viva"."""
import re, sys, time

try:
    import serial
except ImportError:
    sys.exit("Falta pyserial. Activá ESP-IDF en esta terminal:  . ~/esp-idf/export.sh")

HEX = re.compile(r"[0-9a-f]{40,}")


def dato(linea, clave):
    m = re.search(r'"%s":"?(-?[0-9a-zA-Z.]+)' % clave, linea)
    return m.group(1) if m else "?"


def traducir(linea):
    """Texto para la persona, o None si la línea no dice nada útil."""
    if linea.startswith("PRES {"):
        return "SEÑAL DJI, sin identificar   canal %s MHz, %s de %s capturas" % (dato(linea, "ch_mhz"), dato(linea, "hit"), dato(linea, "n"))
    if linea.startswith("DET {") and dato(linea, "status") == "0":
        return "DRONE IDENTIFICADO           ID ****%s, señal %s dB" % (dato(linea, "id4")[-2:], dato(linea, "snr_db"))
    if linea.startswith("STAT {"):
        return "la C5 está viva"
    return None


def main():
    crudo = "--crudo" in sys.argv
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if len(args) != 1:
        sys.exit(__doc__)
    puerto, viva, pedido, avisado = None, False, 0.0, time.time()
    print("Escuchando %s. Ctrl+C para salir." % args[0])
    while True:
        try:
            if puerto is None:
                puerto, resto = serial.Serial(args[0], 115200, timeout=0.5), b""
            if not viva and time.time() - pedido > 3:  # se repite: la placa puede estar arrancando
                puerto.write(b"CFG out=all stat=1\n")
                pedido = time.time()
            resto += puerto.read(4096)
            *lineas, resto = resto.split(b"\n")
            if not viva and any(b.startswith(b"CFG {") and b'"rx":0' in b for b in lineas):  # quedó en modo comandos: que vuelva a escuchar
                puerto.write(b"DRONEID\n")
        except (serial.SerialException, OSError) as e:
            if "ermission" in str(e):
                sys.exit("Sin permiso para usar el puerto:  sudo usermod -aG dialout $USER   y reiniciá la sesión.")
            print(time.strftime("%H:%M:%S"), "no encuentro la placa en", args[0], "- reintento")
            puerto, viva = None, False
            time.sleep(2)
            continue
        for b in lineas:
            linea = b.decode("ascii", "replace").strip()
            texto = traducir(linea)
            if texto or HEX.fullmatch(linea):
                viva = True
            if texto:
                print(time.strftime("%H:%M:%S"), texto, flush=True)
            if crudo and linea:
                print("         ", linea, flush=True)
        if not viva and time.time() - avisado > 30:
            avisado = time.time()
            print("Hace 30 s que no dice nada. ¿Cargaste el programa? ¿Es el puerto correcto? ¿Está desconectada de la S3?")


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nListo.")
