#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Repite conversaciones grabadas por iap_saludo.py y exige que iap.c conteste lo mismo, byte por byte (menos el reto, que es al azar).
Uso: repetir.py REGISTRO.log ...   Los registros llevan el numero de serie: no se publican, y aqui no se imprime su contenido."""
import os, re, subprocess, sys
D = os.path.dirname(os.path.abspath(__file__)); B = os.path.join(D, "repetir")
subprocess.check_call(["cc", "-Wall", "-Wextra", "-fsanitize=address,undefined", "-o", B, B + ".c", os.path.join(D, "../main/iap.c")])
def sin_reto(h):
    b = bytes.fromhex(h); return b[:7] if b[4] == 0x17 else b
mal = 0
for f in sys.argv[1:]:
    ent, esp = [], []
    for l in open(f):
        m = re.match(r"\s*[\d.]+ (RX|TX) ([0-9a-f ]+)$", l)
        if not m: continue
        q, h = m.groups(); b = bytes.fromhex(h)
        if q == "RX": ent.append("RX " + h)
        else:
            esp.append(sin_reto(h))
            if b[4] == 0x43: ent.append("G4 " + b[12:-2].hex(" "))       # FF 55 L 0 43 tid(2) sesion(2) AA 55 len | cmd datos | xor suma
    r = subprocess.run([B], input="\n".join(ent) + "\n", capture_output=True, text=True)
    sal = [sin_reto(l[3:]) for l in r.stdout.splitlines() if l.startswith("TX")]
    ok = r.returncode == 0 and sal == esp; mal += not ok
    print("%s: %s (%d tramas)" % (os.path.basename(f), "igual" if ok else "DISTINTO en la %d" % next((k for k, (x, y) in enumerate(zip(sal, esp)) if x != y), min(len(sal), len(esp))), len(esp)))
    if r.stderr: print(r.stderr[:600])
sys.exit(mal > 0)
