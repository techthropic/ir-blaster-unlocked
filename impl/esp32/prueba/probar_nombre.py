#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""ESCRIBE el nombre Bluetooth (orden 5A), reconecta con el puesto y vuelve al de fabrica. Uso: probar_nombre.py NOMBRE"""
import serial, sys, termios, time
nuevo = sys.argv[1].encode('ascii'); assert 1 <= len(nuevo) <= 20
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = '/dev/ttyUSB0', 115200, 0.2, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
def pide(o, seg=10):
    s.reset_input_buffer(); s.write(o.encode() + b'\n'); f = time.time() + seg
    while time.time() < f:
        l = s.readline().decode(errors='replace').strip()
        if l.startswith(('OK', 'FALLO', 'ESTADO', 'ordenes')): print(time.strftime('%T'), o, '->', l[:90], flush=True); return l
    print(o, '-> sin respuesta', flush=True); return ''
def listo(seg=60):
    f = time.time() + seg
    while ', listo' not in pide('estado'):
        assert time.time() < f, 'el Gear4 no esta conectado'; time.sleep(3)
def nombre():
    l = pide('leer 5B'); return bytes.fromhex(l[9:])[1:].rstrip(b'\0') if l.startswith('OK datos ') else None
listo(); antes = nombre(); assert antes, 'no se leyo el nombre'
try:
    pide('guardar 5A %02X %s' % (len(nuevo), nuevo.hex(' '))); puesto = nombre()
    pide('descansar'); time.sleep(5); pide('conectar'); listo(); tras = nombre()
finally:
    pide('guardar 5A 00'); fin = nombre(); print('con largo 0:', fin)
    if fin != antes: pide('guardar 5A %02X %s' % (len(antes), antes.hex(' '))); fin = nombre()
print('puesto:', puesto, '| tras reconectar:', tras, '| al final:', fin, '| igual que antes:', fin == antes)
