#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Reinicia la placa N veces en momentos distintos y mide cuanto tarda en quedar lista; cuenta enlaces fantasma. Uso: arranques.py [N] [PUERTO]"""
import sys, termios, time
import serial
n = int(sys.argv[1]) if len(sys.argv) > 1 else 5; s = serial.Serial()
s.port, s.baudrate, s.timeout, s.dtr, s.rts = (sys.argv[2] if len(sys.argv) > 2 else "/dev/ttyUSB0"), 115200, 0.2, True, True; s.open()
t = termios.tcgetattr(s.fd); t[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, t)
for i in range(n):
    s.dtr = False; time.sleep(0.1); s.dtr = True; t0 = time.time(); doble = rein = 0; ok = None
    while time.time() - t0 < 90 and ok is None:
        l = s.readline().decode(errors="replace")
        doble += "bad state" in l; rein += "fantasma" in l
        if l.startswith("LISTO"): ok = time.time() - t0
    print("arranque %d: %s, enlaces dobles %d, reinicios por fantasma %d" % (i + 1, "listo en %.0f s" % ok if ok else "MAL, no quedo listo en 90 s", doble, rein), flush=True)
    time.sleep(1 + i % 4)
