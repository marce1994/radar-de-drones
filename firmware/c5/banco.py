#!/usr/bin/env python3
"""Mide la velocidad real de la C5 por USB. Uso, con ESP-IDF activado:
    python banco.py /dev/ttyACM0            (en Windows: COM3)
Tarda unos minutos y guarda todo en banco-<fecha>.txt. Sin drones cerca sirve igual: mide los tiempos, el cambio de canal
y el Wi-Fi real del lugar. La C5 tiene que estar desconectada de la S3."""
import re, sys, time

try:
    import serial
except ImportError:
    sys.exit("Falta pyserial. Activá ESP-IDF en esta terminal:  . ~/esp-idf/export.sh")

PRUEBAS = [("T 64", 60), ("T 64", 60), ("D 300", 240), ("R 2", 90), ("P 50", 60)]  # comando y segundos como mucho
# ciclos que esperamos a 240 MHz con ruido solo: contados en la PC con las instrucciones de la C5
PREVISTO = {"captura": 223000, "busqueda_exacta": 547000, "busqueda_rapida": 64000, "debil_exacto": 1723000, "debil_rapido_15": 190000,
            "debil_rapido_15_30": 268000, "copia": 6070000, "decodificar": 31370000}


def correr(puerto, log, cmd, tope):
    """Manda una prueba y junta sus líneas. Devuelve (líneas, terminó bien)."""
    puerto.reset_input_buffer()
    puerto.write(("BENCH %s\n" % cmd).encode())
    lineas, resto, fin = [], b"", time.time() + tope
    while time.time() < fin:
        *nuevas, resto = (resto + puerto.read(4096)).split(b"\n")
        for b in nuevas:
            l = b.decode("ascii", "replace").strip()
            if "BENCH" not in l:
                continue
            print(l, flush=True)
            log.write(l + "\n")
            lineas.append(l)
            if l.startswith("ERR") or l.endswith("FIN"):
                return lineas, l.endswith("FIN")
    return lineas, False


def main():
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__)
    nombre = time.strftime("banco-%Y%m%d-%H%M%S.txt")
    todo, malas = [], []
    try:
        with serial.Serial(sys.argv[1], 115200, timeout=0.2) as puerto, open(nombre, "w", encoding="utf-8") as log:
            try:
                for cmd, tope in PRUEBAS:
                    print("--- BENCH", cmd)
                    log.write("--- BENCH %s\n" % cmd)
                    lineas, bien = correr(puerto, log, cmd, tope)
                    todo += lineas
                    if not bien:
                        malas.append(cmd)
                    time.sleep(0.5)
            finally:
                puerto.write(b"DRONEID\n")  # las pruebas la sacan del modo escucha: que vuelva, también si se corta con Ctrl+C
                puerto.flush()
    except (serial.SerialException, OSError) as e:
        if "ermission" in str(e):
            sys.exit("Sin permiso para usar el puerto:  sudo usermod -aG dialout $USER   y reiniciá la sesión.")
        sys.exit("No pude usar %s: %s" % (sys.argv[1], e))
    print("\n%-20s %11s %11s %17s %15s" % ("etapa", "medido", "previsto", "medido/previsto", "ms a 240 MHz"))
    medido = {}
    for l in todo:
        m = re.match(r"BENCH T (\w+) n=(\d+) primera=\d+ min=(\d+)", l)
        if m and int(m[2]):
            medido[m[1]] = int(m[3])
    for k, v in medido.items():
        p = PREVISTO.get(k)
        print("%-20s %11d %11s %17s %15.3f" % (k, v, p or "", "%.2f" % (v / p) if p else "", v / 240000))
    print("\nGuardado en", nombre)
    if malas:
        sys.exit("No terminaron bien: %s. ¿Cargaste el programa? ¿Está desconectada de la S3?" % ", ".join(malas))


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nCortado.")
