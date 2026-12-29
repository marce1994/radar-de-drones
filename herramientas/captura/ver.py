#!/usr/bin/env python3
"""Dibuja las capturas: tiempo de izquierda a derecha (0,8 ms), frecuencia de abajo a arriba (20 MHz). Uso:
    python ver.py capturas/                    todas las de la carpeta
    python ver.py capturas/XXX.sigmf-data      una
Deja un .png al lado de cada una. El video de un DJI se ve como una banda ancha y pareja, de 9 a 18 MHz, a lo largo de
toda la imagen o en tramos; el Wi-Fi, como bloques sueltos; el Bluetooth, como rayitas finas. No necesita instalar nada."""
import array, cmath, glob, json, math, os, struct, sys, zlib

F, ALTO = 256, 2


def fft(x):
    n = len(x)
    if n == 1:
        return x
    a, b = fft(x[::2]), fft(x[1::2])
    b = [cmath.exp(-2j * math.pi * k / n) * b[k] for k in range(n // 2)]
    return [a[k] + b[k] for k in range(n // 2)] + [a[k] - b[k] for k in range(n // 2)]


def leer(ruta):
    iq = array.array("h")
    with open(ruta, "rb") as f:
        iq.frombytes(f.read())
    if sys.byteorder == "big":
        iq.byteswap()
    return [complex(iq[k], iq[k + 1]) for k in range(0, len(iq) - 1, 2)]


def espectro(x):
    """Columnas de tiempo, cada una con F niveles en dB, de la frecuencia más baja a la más alta."""
    media = sum(x) / len(x)
    v = [0.5 - 0.5 * math.cos(2 * math.pi * k / F) for k in range(F)]
    cols = []
    for t in range(0, len(x) - F + 1, F // 2):
        y = fft([(x[t + k] - media) * v[k] for k in range(F)])
        cols.append([10 * math.log10(abs(z) ** 2 + 1e-3) for z in y[F // 2:] + y[:F // 2]])
    return cols


def png(ruta, cols):
    todos = sorted(z for c in cols for z in c)
    lo, hi = todos[len(todos) // 10], todos[-len(todos) // 500 or -1]
    esc = 255 / max(hi - lo, 12)  # una captura de ruido parejo no se exagera
    pix = [[max(0, min(255, int((z - lo) * esc))) for z in c] for c in cols]
    filas = b""
    for f in range(F - 1, -1, -1):
        filas += (b"\0" + b"".join(bytes([c[f]]) * 4 for c in pix)) * ALTO

    def trozo(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))

    with open(ruta, "wb") as s:
        s.write(b"\x89PNG\r\n\x1a\n" + trozo(b"IHDR", struct.pack(">IIBBBBB", len(cols) * 4, F * ALTO, 8, 0, 0, 0, 0)) +
                trozo(b"IDAT", zlib.compress(filas)) + trozo(b"IEND", b""))


def main():
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__)
    r = sys.argv[1]
    rutas = sorted(glob.glob(os.path.join(r, "*.sigmf-data"))) if os.path.isdir(r) else [r]
    if not rutas:
        sys.exit("No hay capturas en " + r)
    for ruta in rutas:
        x = leer(ruta)
        base = ruta[:-len(".sigmf-data")]
        with open(base + ".sigmf-meta", encoding="utf-8") as f:
            g = json.load(f)["global"]
        nivel = 20 * math.log10(math.sqrt(sum(abs(z) ** 2 for z in x) / len(x)) / 512 + 1e-6)
        tope = 100 * sum(1 for z in x if {z.real, z.imag} & {-512, 511}) / len(x)
        png(base + ".png", espectro(x))
        print("%s  %s  nivel %.0f dB  saturada %.1f %%" % (os.path.basename(base), "SEÑAL DJI" if g.get("radar:found") else "sin aviso", nivel, tope))


if __name__ == "__main__":
    main()
