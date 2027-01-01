"""El modo de captura de punta a punta, sin placa: lo que manda la C5 inventada llega igual a los
archivos aunque se pierdan y se ensucien líneas. Lo corre rapidas.sh. Uso: python t_captura.py carpeta_temporal"""
import array, glob, json, os, pty, subprocess, sys, threading, tty

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = sys.argv[1]
H = R + "/herramientas/captura/"
M = R + "/firmware/c5/main/"
bien = mal = 0


def t(que, ok):
    global bien, mal
    print("ok   " if ok else "FALLA", que, flush=True)
    bien, mal = bien + bool(ok), mal + (not ok)


def leer(p):
    return open(p, encoding="utf-8").read()


W = ["gcc", "-g", "-O2", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-I" + M, "-I" + R + "/pruebas"]
subprocess.run(W + ["-DCAPTURA", R + "/pruebas/t_captura.c", M + "sens.c", M + "sens_fast.c", "-lm", "-o", D + "/placa"], check=True)
subprocess.run(W + [H + "repasar.c", M + "sens.c", "-lm", "-o", D + "/repasar"], check=True)
subprocess.run(W + [R + "/pruebas/t_captura.c", M + "sens.c", M + "sens_fast.c", "-lm", "-o", D + "/normal"], check=True)
os.mkdir(D + "/verdad")
normal = subprocess.run([D + "/normal", D + "/verdad"], stdout=subprocess.PIPE, check=True).stdout.decode().split("\r\n")
pres = [json.loads(x[5:]) for x in normal if x.startswith("PRES ")]
t("sin captura: 15 vueltas de los 8 canales en 22,5 s, con cada señal donde está",
  [(d["ch_mhz"], d["scs_khz"]) for d in pres] == [(2459.5, 15), (5776.5, 30)] * 15 and abs(int(normal[-2].split()[1]) - 22500) < 200)
salida = subprocess.run([D + "/placa", D + "/verdad"], stdout=subprocess.PIPE, check=True).stdout
lineas = salida.split(b"\n")
t("ninguna línea pasa de 110 caracteres", max(map(len, lineas)) <= 110)
nums = [json.loads(x[4:]) for x in lineas if x.startswith(b"IQB ")]
avisos = [d["ms"] for d in nums if d["found"]]
t("no manda más de una captura por segundo", all(b["ms"] - a["ms"] >= 1000 for a, b in zip(nums, nums[1:])))
t("manda los ocho canales", len({d["ch_mhz"] for d in nums}) == 8)

# a una captura le falta una línea, a otra se le cambia una letra y otra se corta; entre medio, líneas del programa normal
falta, cambia, corta = malas = [d["num"] for d in nums[1:] if d["ch_mhz"] != 2414.5][:3]  # la de 2414 es la saturada: se usa más abajo
suc, num = [], 0
for x in lineas:
    if x.startswith(b"IQB "):
        num = json.loads(x[4:])["num"]
    if num == falta and x.startswith(b"IQD 100 ") or num == corta and x.startswith((b"IQD 5", b"IQE")):
        continue
    if num == cambia and x.startswith(b"IQD 200 "):
        x = x[:20] + (b"A" if x[20:21] != b"A" else b"B") + x[21:]
    suc.append(x)
    if x.startswith(b"IQD 300 "):
        suc.append(b'STAT {"up":1}\r')

os.mkdir(D + "/py")
open(D + "/py/serial.py", "w").write('''import os, select
class SerialException(Exception): pass
class Serial:
    def __init__(self, p, b, timeout): self.f, self.t = os.open(p, os.O_RDWR | os.O_NOCTTY), timeout
    def write(self, b): os.write(self.f, b)
    def read(self, n): return os.read(self.f, n) if select.select([self.f], [], [], self.t)[0] else b""
''')
maestro, esclavo = pty.openpty()
tty.setraw(maestro)
tty.setraw(esclavo)


def mandar():
    os.read(maestro, 100)  # espera a que el programa hable
    b = b"\n".join(suc)
    while b:
        b = b[os.write(maestro, b[:4096]):]


threading.Thread(target=mandar, daemon=True).start()
buenas = len(nums) - len(malas)
r = subprocess.run([sys.executable, H + "capturar.py", os.ttyname(esclavo), "--carpeta", D + "/cap", "--nota", "prueba ñ", "--hasta", str(buenas)],
                   env=dict(os.environ, PYTHONPATH=D + "/py", PYTHONIOENCODING="utf-8"), stdout=subprocess.PIPE, timeout=120)
txt = r.stdout.decode()
datos = sorted(glob.glob(D + "/cap/*.sigmf-data"))
t("guarda las %d buenas y descarta las 3 rotas" % buenas, len(datos) == buenas and txt.count("descartada") == 3)
iguales = 0
for p in datos:
    g = json.loads(leer(p[:-4] + "meta"))["global"]
    if g["radar:num"] in malas:
        continue
    w, iq = array.array("I"), array.array("h")
    w.frombytes(open(D + "/verdad/%d" % g["radar:ms"], "rb").read())
    iq.frombytes(open(p, "rb").read())
    s10 = lambda x: (x & 1023) - (1024 if x & 512 else 0)
    iguales += iq == array.array("h", [y for x in w for y in (s10(x), s10(x >> 10))])
t("cada archivo tiene exactamente lo que captó la placa", iguales == buenas)
t("avisa si está saturada", "2414.5 MHz  sin aviso   SATURADA" in txt and txt.count("SATURADA") < buenas / 2)
rep = subprocess.run([D + "/repasar"] + datos, stdout=subprocess.PIPE, check=True).stdout.decode()
t("el detector en la PC dice lo mismo que en la placa", all(
    ("SEÑAL DJI" in l) == bool(json.loads(leer(p[:-4] + "meta"))["global"]["radar:found"]) for p, l in zip(datos, rep.split("\n"))) and "SEÑAL" in rep and "nada" in rep)
os.mkdir(D + "/dos")
for p in datos[:2]:
    for f in (p, p[:-4] + "meta"):
        os.link(f, D + "/dos/" + os.path.basename(f))
v = subprocess.run([sys.executable, H + "ver.py", D + "/dos"], stdout=subprocess.PIPE)
t("dibuja las capturas", v.returncode == 0 and len(glob.glob(D + "/dos/*.png")) == 2)
print("%d bien, %d mal" % (bien, mal))
sys.exit(mal != 0)
