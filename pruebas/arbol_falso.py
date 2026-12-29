"""Arma un ESP32-DroneID de mentira con lo único que se ve de él en un parche: las líneas de contexto, en su lugar.
Sirve para comprobar que los parches encajan sin bajar nada. Uso: python arbol_falso.py el.parche carpeta"""
import os, re, sys

arch, viejo = None, {}
for l in open(sys.argv[1], encoding="utf-8").read().split("\n"):
    if l.startswith("--- "):
        arch = None if l[4:] == "/dev/null" else l[6:]
        if arch:
            viejo[arch] = []
    elif l.startswith("@@") and arch:
        n = int(re.match(r"@@ -(\d+)", l).group(1))
        viejo[arch] += ["/* relleno %d */" % k for k in range(len(viejo[arch]) + 1, n)]
    elif arch and l[:1] in (" ", "-") and not l.startswith("---"):
        viejo[arch].append(l[1:])
for a, ls in viejo.items():
    os.makedirs(os.path.join(sys.argv[2], os.path.dirname(a)), exist_ok=True)
    open(os.path.join(sys.argv[2], a), "w", encoding="utf-8").write("\n".join(ls) + "\n/* fin */\n")
