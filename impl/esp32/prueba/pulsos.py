#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""EMITE: manda N veces «pulso EEEE TT MSMS» por USB, con 2 s entre toques, y muestra que contesta el chip y cuanto tarda. Se detiene a la primera falla.
Uso: pulsos.py EQUIPO TECLA MS [N]     p. ej. pulsos.py 032C 06 100 5     MS = 0: la orden normal, «tecla»"""
import serial, sys, termios, time
e, k, ms, n = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]) if len(sys.argv) > 4 else 5
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = "/dev/ttyUSB0", 115200, 0.2, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m); time.sleep(0.3)
o = "pulso %s %s %04X" % (e, k, ms) if ms else "tecla %s %s" % (e, k)
for i in range(n):
    s.reset_input_buffer(); t = time.time(); s.write((o + "\n").encode()); r = ""
    while time.time() - t < 12 and not r.startswith(("OK", "FALLO", "ordenes")):
        r = s.readline().decode(errors="replace").strip()
        if r.startswith("AVISO"): print("   ", r)
    print("%s  toque %d: %-28s %4d ms" % (o, i + 1, r or "sin respuesta", (time.time() - t) * 1000), flush=True)
    if not r.startswith("OK"): sys.exit(1)
    time.sleep(max(0, 2 - (time.time() - t)))
