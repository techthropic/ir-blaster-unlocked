#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Rehace toda la biblioteca de fabrica y la rectifica. Solo lee. Uso: GEAR4_ESP=/dev/ttyUSB0 rectificar.py   (unas 6 h; si se corta, se vuelve a lanzar)
1. Pasada «a»: los 65.536 numeros, desde cero.  2. Pasada «b»: los tipos sin barrido anterior completo (5 B C D E F).
3. Compara «a» con «b» y con el barrido viejo, y pregunta otras 3 veces cada numero en que difieran.
Deja ../capturas/rectificacion.json y .tsv. No cambia equipos-de-fabrica.tsv: eso se hace al revisar las diferencias."""
import json, os, subprocess, sys, time, termios, serial
import gear4_ctl as g
AQUI = os.path.dirname(os.path.abspath(__file__)); RAPIDO = sys.argv[1:]          # para la prueba simulada: TIPOS_A TIPOS_B ULTIMO
A, B, ULT = RAPIDO if RAPIDO else ("0123456789ABCDEF", "5BCDEF", "FFF")
ruta = lambda n: os.path.join(g.CAP, "barrido%s.json" % n)
def pasada(n, tipos):
    for i in range(20):                                    # el barrido sale tras 60 fallas; sigue donde iba
        r = subprocess.run([sys.executable, "-u", os.path.join(AQUI, "barrer_equipos.py"), tipos, ULT], env={**os.environ, "GEAR4_PASADA": n})
        if r.returncode == 0: return
        print(time.strftime("%T"), "pasada %s cortada; sigue en 2 min" % n, flush=True); time.sleep(120)
    sys.exit("pasada %s: no termino" % n)
print(time.strftime("%T"), "pasada a", flush=True); pasada("a", A)
print(time.strftime("%T"), "pasada b", flush=True); pasada("b", B)
a, b, v = (json.load(open(ruta(n))) for n in ("-a", "-b", ""))
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = os.environ["GEAR4_ESP"], 115200, 0.5, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m); time.sleep(0.3)
def pide(e):
    for i in range(8):
        s.reset_input_buffer(); s.write(("mapa %s\n" % e).encode()); fin = time.time() + 45; l = ""
        while time.time() < fin and not l.startswith(("OK", "FALLO")): l = s.readline().decode(errors="replace").strip()
        if l.startswith("OK"): d = l[8:].strip(); return bytes.fromhex(d[2:]).hex(" ") if l.startswith("OK datos") else ""
        if l in ("FALLO mapa: equipo invalido", "FALLO mapa: tipo invalido"): return ""
        time.sleep(5)
    return None
dif = {}
for t in A:
    for n in range(int(ULT, 16) + 1):
        e = "%s%03X" % (t, n); w = [a["equipos"].get(e, "")]
        if t in B: w.append(b["equipos"].get(e, ""))
        if n <= v["hecho"].get(t, -1): w.append(v["equipos"].get(e, ""))
        if len(set(w)) > 1: dif[e] = w
print(time.strftime("%T"), "%d diferencias" % len(dif), flush=True)
if len(dif) > 500: sys.exit("demasiadas diferencias: revisar antes de repreguntar")
fin, dudas = dict(a["equipos"]), []
for e, w in dif.items():
    x = [pide(e) for i in range(3)]; ok = None not in x and len(set(x)) == 1
    print("%s antes %s | ahora %s | %s" % (e, [len(i.split()) for i in w], [None if i is None else len(i.split()) for i in x], "resuelto" if ok else "DUDA"), flush=True)
    if not ok: dudas.append(e)
    elif x[0]: fin[e] = x[0]
    else: fin.pop(e, None)
json.dump({"equipos": fin, "diferencias": dif, "dudas": dudas}, open(os.path.join(g.CAP, "rectificacion.json"), "w"))
print(time.strftime("%T"), "TERMINADO: %d equipos (antes %d), %d diferencias, %d dudas" % (len(fin), len(v["equipos"]), len(dif), len(dudas)), flush=True)
