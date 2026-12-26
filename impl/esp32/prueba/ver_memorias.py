#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pide al chip que EMITA memorias aprendidas, para saber cuales existen. No escribe. Uso: ver_memorias.py MMMM ..."""
import serial, sys, termios, time
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = '/dev/ttyUSB0', 115200, 0.5, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
def pide(o, seg=12):
    s.reset_input_buffer(); s.write(o.encode() + b'\n'); t = time.time()
    while time.time() - t < seg:
        l = s.readline().decode(errors='replace').strip()
        if l.startswith(('OK', 'FALLO', 'ESTADO', 'ordenes')): print('%s %s -> %s (%.2f s)' % (time.strftime('%T'), o, l[:80], time.time() - t), flush=True); return l
    print(o, '-> sin respuesta', flush=True); return ''
f = time.time() + 90
while ', listo' not in pide('estado', 3):
    assert time.time() < f, 'el Gear4 no esta conectado'; time.sleep(4)
time.sleep(3)
for x in sys.argv[1:]:
    pide('memoria ' + x); time.sleep(1)
pide('version')
