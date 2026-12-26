#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Carga en el ESP32 la red y el broker desde un archivo que no va en git. No muestra ningun valor. Uso: configurar.py [red.env] [-p PUERTO]
El archivo, una linea por campo: ssid= wifi= mqtt=mqtt://HOST:1883 usuario= clave= ota="""
import argparse, os, termios, time
import serial
ap = argparse.ArgumentParser(description=__doc__); ap.add_argument("archivo", nargs="?", default=os.path.join(os.path.dirname(os.path.abspath(__file__)), "red.env")); ap.add_argument("-p", default="/dev/ttyUSB0"); a = ap.parse_args()
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = a.p, 115200, 0.2, True, True; s.open()
t = termios.tcgetattr(s.fd); t[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, t); time.sleep(0.3)
for l in open(a.archivo):
    k, _, v = l.rstrip("\n").partition("=")
    if k not in ("ssid", "wifi", "mqtt", "usuario", "clave", "ota"): continue
    s.reset_input_buffer(); s.write(("red %s %s\n" % (k, v)).encode()); fin = time.time() + 3; r = "sin respuesta"
    while time.time() < fin:
        x = s.readline().decode(errors="replace").strip()
        if x.startswith(("OK red", "FALLO red")): r = x[:12]; break
    print(k, "->", r)
