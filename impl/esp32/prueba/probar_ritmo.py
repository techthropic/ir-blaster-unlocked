#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ESCRIBE la pausa maxima de reconexion (orden 5F) de 40 a 41 s y la devuelve. No sigue si los valores no son los de siempre. Uso: probar_ritmo.py"""
import serial, termios, time
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = '/dev/ttyUSB0', 115200, 0.2, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
def pide(o, seg=10):
    s.reset_input_buffer(); s.write(o.encode() + b'\n'); f = time.time() + seg
    while time.time() < f:
        l = s.readline().decode(errors='replace').strip()
        if l.startswith(('OK', 'FALLO', 'ESTADO', 'ordenes')): print(time.strftime('%T'), o, '->', l[:90], flush=True); return l
    print(o, '-> sin respuesta', flush=True); return ''
f = time.time() + 40
while ', listo' not in pide('estado'):
    assert time.time() < f, 'el Gear4 no esta conectado'; time.sleep(3)
antes = 'OK datos 2812010201'; assert pide('leer 60') == antes, 'no son los valores de siempre'
try: pide('guardar 5F 29 12 01 02 01'); con = pide('leer 60')
finally:
    for _ in range(3):
        pide('guardar 5F 28 12 01 02 01'); fin = pide('leer 60')
        if fin == antes: break
otros = [pide('leer ' + o) for o in ('52', '54', '56', '62', '64', '5B')]
print('quedo en 41:', con == 'OK datos 2912010201', '| devuelto a 40:', fin == antes)
