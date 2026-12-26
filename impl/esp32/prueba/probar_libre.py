#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ESCRIBE en el valor libre 15 (orden 57), lo lee y lo devuelve a cero. No sigue si no estaba en cero. Uso: probar_libre.py"""
import serial, termios, time
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = '/dev/ttyUSB0', 115200, 0.2, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
def pide(o, seg=10):
    s.reset_input_buffer(); s.write(o.encode() + b'\n'); f = time.time() + seg
    while time.time() < f:
        l = s.readline().decode(errors='replace').strip()
        if l.startswith(('OK', 'FALLO', 'ESTADO', 'ordenes')): print(time.strftime('%T'), o, '->', l[:90], flush=True); return l
    print(o, '-> sin respuesta', flush=True); return ''
f = time.time() + 60
while ', listo' not in pide('estado'):
    assert time.time() < f, 'el Gear4 no esta conectado'; time.sleep(3)
antes = pide('leer 59'); assert antes.startswith('OK datos ') and len(antes) == 9 + 64 and antes.endswith('0000'), 'no estaba en cero, o no se leyo'
try:
    pide('guardar 57 0F 12 34'); con = pide('leer 59')
finally:
    for _ in range(3):
        pide('guardar 57 0F 00 00'); fin = pide('leer 59')
        if fin == antes: break
print('quedo escrito y solo cambio ese:', con == antes[:-4] + '1234', '| devuelto igual que antes:', fin == antes)
