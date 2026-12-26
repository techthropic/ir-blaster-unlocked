#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Autoapagado y horario del Gear4, con el ESP32 apagado (en reset por USB). ESCRIBE: autoapagado a 3 min; al final hay que correr «restaurar».
Uso: probar_apagado.py control | horario | restaurar | espera SEGUNDOS   («espera» no escribe nada)"""
import serial, sys, termios, time
modo = sys.argv[1]; assert modo in ('control', 'horario', 'restaurar', 'espera'); seg = int(sys.argv[2]) if modo == 'espera' else 280
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = '/dev/ttyUSB0', 115200, 0.2, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
def di(*a): print(time.strftime('%T'), *a, flush=True)
def pide(o, seg=10):
    s.reset_input_buffer(); s.write(o.encode() + b'\n'); f = time.time() + seg
    while time.time() < f:
        l = s.readline().decode(errors='replace').strip()
        if l.startswith(('OK', 'FALLO', 'ESTADO', 'ordenes')): di(o, '->', l[:70]); return l
    di(o, '-> sin respuesta'); return ''
def fija(o, lee, espera):
    if not pide(o).startswith('OK') or pide(lee) != 'OK datos ' + espera: pide(o); assert pide(lee) == 'OK datos ' + espera, 'no quedo escrito'
f = time.time() + 60
while ', listo' not in pide('estado'):
    assert time.time() < f, 'el Gear4 no esta conectado'; time.sleep(3)
if modo == 'restaurar':
    fija('guardar 61 00 00 00 00 01', 'leer 62', '0000000000'); fija('guardar 55 FD 20', 'leer 56', 'fd20')
    for o in ('leer 52', 'leer 54', 'leer 60', 'leer 64', 'bateria'): pide(o)
    sys.exit()
if modo == 'horario': fija('guardar 61 01 14 1E 14 15', 'leer 62', '01141e1415')
elif modo == 'control': fija('guardar 61 00 00 00 00 01', 'leer 62', '0000000000')
if modo == 'espera': pide('leer 56'); pide('leer 54'); pide('leer 60')
else: fija('guardar 55 00 B4', 'leer 56', '00b4')
s.dtr = False; di('ESP32 apagado; %d s' % seg); time.sleep(seg); s.dtr = True; t = time.time(); di('ESP32 encendido')
q = 0; mudas = 0
while time.time() - t < 150:
    if time.time() - q > 4: s.write(b'estado\n'); q = time.time()
    l = s.readline().decode(errors='replace').strip()
    if 'conn complete' in l:
        if 'st 0x4' in l: mudas += 1
        else: di('contesta la radio:', l[-40:])
    if 'ESTADO' in l and ', listo' in l: di('VOLVIO a los %d s de encender el ESP32' % (time.time() - t)); break
else: di('NO volvio en 150 s; llamadas sin respuesta:', mudas)
