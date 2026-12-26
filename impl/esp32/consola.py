#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Manda ordenes al puente ESP32 y muestra lo que contesta. Uso: consola.py [-p PUERTO] [-s SEGUNDOS] [ORDEN ...]   (sin ordenes, solo escucha)"""
import argparse, termios, time
import serial
ap = argparse.ArgumentParser(description=__doc__); ap.add_argument("-p", default="/dev/ttyUSB0"); ap.add_argument("-s", type=float, default=4)
ap.add_argument("-r", action="store_true", help="reiniciar la placa antes"); ap.add_argument("orden", nargs="*"); a = ap.parse_args()
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = a.p, 115200, 0.2, True, True; s.open()      # los dos a la vez: abrir no reinicia
t = termios.tcgetattr(s.fd); t[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, t)               # ni cerrar
if a.r: s.dtr = False; time.sleep(0.1); s.dtr = True; time.sleep(1.5)
def leer(seg):
    fin = time.time() + seg
    while time.time() < fin:
        l = s.readline().decode(errors="replace").rstrip()
        if l: print(l, flush=True)
if not a.orden: leer(a.s)
for o in a.orden: print(">", o[:70], flush=True); s.write(o.encode() + b"\n"); leer(a.s)
