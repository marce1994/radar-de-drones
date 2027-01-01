#!/usr/bin/env python3
"""Corre el banco de pruebas en la C5 y guarda todo.  Uso: python3 banco.py /dev/ttyACM0 [--oc]   (pip install pyserial)
Sin drones cerca sirve igual: mide tiempos, resintonia, captura por registros y el Wi-Fi real del lugar."""
import sys, time, re, serial
puerto = sys.argv[1]; oc = '--oc' in sys.argv
PRUEBAS = [('T 64', 60), ('T 64', 60), ('D 300', 240), ('R 2', 90), ('P 50', 60)] + ([('O 1', 30)] if oc else [])
# ciclos previstos por el contador RISC-V en PC, a 240 MHz (ruido solo)
PREV = {'captura': 223000, 'busqueda_exacta': 547000, 'busqueda_rapida': 64000, 'debil_exacto': 1723000, 'debil_rapido_15': 190000, 'debil_rapido_15_30': 268000, 'copia': 6070000, 'decodificar': 31370000}
nombre = time.strftime('banco-%Y%m%d-%H%M%S.txt'); log = open(nombre, 'w'); res = []; malas = []
s = serial.Serial(puerto, 115200, timeout=0.2)
def correr(cmd, tope):
    s.reset_input_buffer(); s.write(f'BENCH {cmd}\n'.encode()); fin = time.time() + tope; b = b''
    while time.time() < fin:
        b += s.read(4096)
        while b'\n' in b:
            l, b = b.split(b'\n', 1); l = l.decode(errors='replace').strip()
            if 'BENCH' not in l: continue
            print(l); log.write(l + '\n'); log.flush(); res.append(l)
            if l.startswith('ERR') or l.endswith('FIN'): return not l.startswith('ERR')
    return False
for c, t in PRUEBAS:
    print(f'--- BENCH {c}'); log.write(f'--- BENCH {c}\n')
    if not correr(c, t): malas.append(c); print(f'*** BENCH {c}: no termino o dio error')
    time.sleep(.5)
print('\netapa                 medido min    previsto   medido/previsto   ms a 240 MHz')
visto = {}
for l in res:
    m = re.match(r'BENCH T (\w+) n=(\d+) primera=\d+ min=(\d+)', l)
    if m and int(m[2]): visto[m[1]] = int(m[3])
for k, v in visto.items(): print(f'{k:20s} {v:11d} {PREV.get(k, 0):11d}   {v / PREV[k] if k in PREV else 0:8.2f}          {v / 240000:8.3f}')
print(f'\nGuardado en {nombre}' + (f'. Fallaron: {malas}' if malas else ''))
