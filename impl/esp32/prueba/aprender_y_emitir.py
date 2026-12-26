#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""¿El chip guarda lo que aprende con 12? Aprende una tecla (hasta 10 min de espera) y le pide emitir la memoria 0001 enseguida, y otra vez tras 30 s
sin uso (el Gear4 le corta la corriente a los 20). No usa ordenes de guardar ni de borrar."""
import serial, termios, time
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = '/dev/ttyUSB0', 115200, 0.3, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
def pide(o, seg=12):
    s.reset_input_buffer(); s.write(o.encode() + b'\n'); t = time.time()
    while time.time() - t < seg:
        l = s.readline().decode(errors='replace').strip()
        if l.startswith(('OK', 'FALLO', 'ESTADO')): print('%s %s -> %s' % (time.strftime('%T'), o, l), flush=True); return l
    print(time.strftime('%T'), o, '-> sin respuesta', flush=True); return ''
assert ', listo' in pide('estado', 3), 'el Gear4 no esta conectado'
fin = time.time() + 600; ok = False
while time.time() < fin and not ok:
    ok = pide('aprender', 40).startswith('OK'); time.sleep(0 if ok else 1)
if ok:
    a = pide('memoria 0001'); time.sleep(4); pide('memoria 0001')
    if a.startswith('OK'): time.sleep(30); pide('memoria 0001')
pide('version')
