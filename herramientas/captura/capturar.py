#!/usr/bin/env python3
"""Guarda en la computadora lo que capta la C5, con el programa de captura cargado. Uso, con ESP-IDF activado:
    python capturar.py /dev/ttyACM0            (en Windows: COM3)
    python capturar.py /dev/ttyACM0 --nota "mi drone a 20 m, prendido"
    --solo-avisos    guarda sólo las capturas en las que el detector encontró algo
    --canal 2429     guarda sólo ese canal
    --hasta 50       corta después de guardar 50
Cada captura son dos archivos en capturas/: la señal (.sigmf-data) y sus datos (.sigmf-meta). Se corta con Ctrl+C.
No las publiques sin mirarlas: pueden tener el número de serie y la ubicación de un drone, tuyo o ajeno."""
import argparse, array, base64, binascii, json, os, re, sys, time

try:
    import serial
except ImportError:
    sys.exit("Falta pyserial. Activá ESP-IDF en esta terminal:  . ~/esp-idf/export.sh")

N, POR_LINEA, BYTES = 16380, 24, 60
LINEAS = -(-N // POR_LINEA)
IQD = re.compile(r"IQD (\d{3}) ([A-Za-z0-9+/]{80}) ([0-9a-f]{4})")


def crc(datos, inicio=0xFFFF):
    return binascii.crc_hqx(datos, inicio)


class Armador:
    """Junta las líneas de una captura. linea() devuelve (datos, bytes) cuando una llegó entera, o None."""

    def __init__(self):
        self.datos, self.partes, self.rotas = None, {}, 0

    def linea(self, t):
        if t.startswith("IQB {"):
            self.rotas += self.datos is not None  # la anterior nunca terminó
            self.partes = {}
            try:
                self.datos = json.loads(t[4:])
            except ValueError:
                self.datos, self.rotas = None, self.rotas + 1
        elif self.datos is None:
            return None
        elif t.startswith("IQS {"):
            try:
                self.datos.update(json.loads(t[4:]))
            except ValueError:
                pass
        elif t.startswith("IQD "):
            m = IQD.fullmatch(t)
            if m:
                k, b = int(m.group(1)), base64.b64decode(m.group(2))
                if crc(b, k) == int(m.group(3), 16):
                    self.partes[k] = b
        elif t.startswith("IQE "):
            d, self.datos = self.datos, None
            todo = b"".join(self.partes.get(k, b"") for k in range(LINEAS))
            if t == "IQE %d %04x" % (d.get("num", -1), crc(todo)) and len(todo) == LINEAS * BYTES:
                return d, todo
            self.rotas += 1  # con un hueco la señal ya no sirve: se descarta entera
        return None


def muestras(todo):
    """De 20 bits por muestra a I, Q, I, Q... en enteros de 16 bits."""
    sal = array.array("h")
    for k in range(0, len(todo), 5):
        v = int.from_bytes(todo[k:k + 5], "little")
        for c in range(4):
            x = v >> 10 * c & 1023
            sal.append(x - 1024 if x > 511 else x)
    return sal[:2 * N]


def guardar(carpeta, d, iq, nota):
    base = "%s_%s_%s_%04d" % (time.strftime("%Y%m%d-%H%M%S"), int(d["ch_mhz"]), "aviso" if d["found"] else "fondo", d["num"])
    if sys.byteorder == "big":
        iq = array.array("h", iq)
        iq.byteswap()
    with open(os.path.join(carpeta, base + ".sigmf-data"), "wb") as f:
        f.write(iq.tobytes())
    meta = {
        "global": {
            "core:datatype": "ci16_le", "core:sample_rate": 20000000, "core:version": "1.0.0",
            "core:hw": "ESP32-C5, 10 bits", "core:description": nota,
            "core:extensions": [{"name": "radar", "version": "1.0.0", "optional": True}],
            **{"radar:" + k: v for k, v in d.items()},
        },
        "captures": [{"core:sample_start": 0, "core:frequency": d["ch_mhz"] * 1e6,
                      "core:datetime": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())}],
        "annotations": [],
    }
    with open(os.path.join(carpeta, base + ".sigmf-meta"), "w", encoding="utf-8") as f:
        json.dump(meta, f, ensure_ascii=False, indent=1)
    return base


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("puerto")
    p.add_argument("--carpeta", default="capturas")
    p.add_argument("--nota", default="")
    p.add_argument("--solo-avisos", action="store_true")
    p.add_argument("--canal", type=int)
    p.add_argument("--hasta", type=int)
    a = p.parse_args()
    os.makedirs(a.carpeta, exist_ok=True)
    arm, puerto, resto, n, rotas, oido, aviso = Armador(), None, b"", 0, 0, False, time.time()
    pedido = 0.0
    print("Escuchando %s. Guarda en %s. Ctrl+C para salir." % (a.puerto, a.carpeta), flush=True)
    while True:
        try:
            if puerto is None:
                puerto, resto = serial.Serial(a.puerto, 115200, timeout=0.2), b""
                arm.datos = None
            if not oido and time.time() - pedido > 3:  # se repite: la placa puede estar arrancando
                puerto.write(b"CFG out=all stat=1\n")
                pedido = time.time()
            resto += puerto.read(16384)
            *lineas, resto = resto.split(b"\n")
        except (serial.SerialException, OSError) as e:
            if "ermission" in str(e):
                sys.exit("Sin permiso para usar el puerto:  sudo usermod -aG dialout $USER   y reiniciá la sesión.")
            print(time.strftime("%H:%M:%S"), "no encuentro la placa en", a.puerto, "- reintento", flush=True)
            puerto = None
            time.sleep(2)
            continue
        for b in lineas:
            t = b.decode("ascii", "replace").strip()
            oido = oido or t.startswith("IQB {")
            r = arm.linea(t)
            if arm.rotas != rotas:
                rotas = arm.rotas
                print(time.strftime("%H:%M:%S"), "captura incompleta, descartada (van %d)" % rotas, flush=True)
            if not r:
                continue
            d, todo = r
            if (a.solo_avisos and not d["found"]) or (a.canal and int(d["ch_mhz"]) != a.canal):
                continue
            iq = muestras(todo)
            guardar(a.carpeta, d, iq, a.nota)
            n += 1
            tope = sum(1 for x in iq if x in (-512, 511))
            print("%s  %d  canal %s MHz  %s%s" % (
                time.strftime("%H:%M:%S"), n, d["ch_mhz"], "SEÑAL DJI" if d["found"] else "sin aviso",
                "   SATURADA: alejá el drone" if tope > N * 2 / 100 else ""), flush=True)
            if a.hasta and n >= a.hasta:
                return
        if not oido and time.time() - aviso > 30:
            aviso = time.time()
            print("Hace 30 s que no llega ninguna captura. ¿Cargaste el programa de captura, y no el del aparato? ¿Es el puerto correcto?", flush=True)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nListo.")
