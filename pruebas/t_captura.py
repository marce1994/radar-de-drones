"""El modo de captura de punta a punta, sin placa: los parches encajan, y lo que manda la C5 inventada llega igual a los
archivos aunque se pierdan y se ensucien líneas. Lo corre rapidas.sh. Uso: python t_captura.py carpeta_temporal"""
import array, glob, json, os, pty, re, subprocess, sys, threading, tty

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
D = sys.argv[1]
H = R + "/herramientas/captura/"
bien = mal = 0


def t(que, ok):
    global bien, mal
    print("ok   " if ok else "FALLA", que, flush=True)
    bien, mal = bien + bool(ok), mal + (not ok)


def leer(p):
    return open(p, encoding="utf-8").read()


arbol = D + "/arbol"
os.mkdir(arbol)
subprocess.run([sys.executable, R + "/pruebas/arbol_falso.py", R + "/firmware/c5/presencia-xiao-c5.patch", arbol], check=True)
subprocess.run(["git", "init", "-q", arbol], check=True)
ok = all(subprocess.run(["git", "-C", arbol, "apply", p]).returncode == 0
         for p in (R + "/firmware/c5/presencia-xiao-c5.patch", H + "captura-c5.patch"))
t("el parche de captura encaja encima del de presencia", ok)
if not ok:
    sys.exit(1)
M = arbol + "/firmware/esp32c5/main/"
t("captura.h suelto es igual al del parche", leer(M + "captura.h") == leer(H + "captura.h"))
t("el programa del aparato no lleva nada de captura", "IQ_BUFFER, k_did" not in leer(R + "/firmware/c5/presencia-xiao-c5.patch")
  and "captura" not in leer(R + "/firmware/c5/presencia-xiao-c5.patch"))
s = leer(M + "droneid_app.inc")
open(D + "/paso.inc", "w").write(s[s.index("/* ---- Presence mode"):s.index("/* Detect (and")])
W = ["gcc", "-g", "-O2", "-Wall", "-Wextra", "-Werror", "-fsanitize=address,undefined", "-fno-sanitize-recover=all", "-I" + M]
subprocess.run(W + ["-I" + D, "-I" + R + "/pruebas", R + "/pruebas/t_captura.c", M + "sens.c", "-lm", "-o", D + "/placa"], check=True)
subprocess.run(W + [H + "repasar.c", M + "sens.c", "-lm", "-o", D + "/repasar"], check=True)
os.mkdir(D + "/verdad")
salida = subprocess.run([D + "/placa", D + "/verdad"], stdout=subprocess.PIPE, check=True).stdout
lineas = salida.split(b"\n")
t("ninguna línea pasa de 110 caracteres", max(map(len, lineas)) <= 110)
nums = [json.loads(x[4:]) for x in lineas if x.startswith(b"IQB ")]
avisos = [d["ms"] for d in nums if d["found"]]
t("no manda más de una captura por segundo", all(b["ms"] - a["ms"] >= 1000 for a, b in zip(nums, nums[1:])))
t("manda los ocho canales", len({d["ch_mhz"] for d in nums}) == 8)

# a la captura 2 le falta una línea, a la 4 se le cambia una letra y la 6 se corta; entre medio, líneas del programa normal
suc, num = [], 0
for x in lineas:
    if x.startswith(b"IQB "):
        num = json.loads(x[4:])["num"]
    if num == 2 and x.startswith(b"IQD 100 ") or num == 6 and x.startswith((b"IQD 5", b"IQE")):
        continue
    if num == 4 and x.startswith(b"IQD 200 "):
        x = x[:20] + (b"A" if x[20:21] != b"A" else b"B") + x[21:]
    suc.append(x)
    if x.startswith(b"IQD 300 "):
        suc.append(b'STAT {"up":1}\r')
malas = {2, 4, 6}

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
