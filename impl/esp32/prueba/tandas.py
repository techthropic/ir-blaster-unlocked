#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""EMITE infrarrojo: volumen + tres veces y volumen - tres veces, por tandas. Uso: tandas.py EEEE|ARCHIVO_MAS,ARCHIVO_MENOS ... [-p PUERTO]"""
import argparse, termios, time
import serial
ap = argparse.ArgumentParser(); ap.add_argument("-p", default="/dev/ttyUSB0"); ap.add_argument("tanda", nargs="+"); a = ap.parse_args()
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = a.p, 115200, 0.2, True, True; s.open()
t = termios.tcgetattr(s.fd); t[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, t); time.sleep(0.5); s.reset_input_buffer()
def pide(o):
    s.write(o.encode() + b"\n"); fin = time.time() + 40
    while time.time() < fin:
        l = s.readline().decode(errors="replace").strip()
        if l.startswith(("OK", "FALLO")): return l
    return "sin respuesta"
print(pide("bateria"))
for n, x in enumerate(a.tanda, 1):
    mas, menos = ["captura " + open(f).read().strip() for f in x.split(",")] if "," in x else ["tecla %s 06" % x, "tecla %s 07" % x]
    print("%s tanda %d %s" % (time.strftime("%T"), n, x.split("/")[-1]), flush=True)
    for o in (mas, menos):
        for _ in range(3): print("   ", o[:14], pide(o), flush=True); time.sleep(0.6)
        time.sleep(2)
    time.sleep(5)
