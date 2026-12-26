#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Cancela un «aprender» en el Gear4 de verdad y mira que el chip quede sano. No escribe ni guarda nada. Uso: probar_cancelar.py"""
import serial, termios, time
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = '/dev/ttyUSB0', 115200, 0.1, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
t0 = time.time()
def oye(seg, hasta=()):
    f = time.time() + seg
    while time.time() < f:
        l = s.readline().decode(errors='replace').strip()
        if l.startswith(('OK', 'FALLO', 'AVISO', 'ESTADO', 'MQTT', 'LISTO')): print('%6.1f  %s' % (time.time() - t0, l[:90]), flush=True)
        if hasta and l.startswith(hasta): return l
    return ''
def manda(o): print('%6.1f > %s' % (time.time() - t0, o), flush=True); s.write(o.encode() + b'\n')
for _ in range(12):
    manda('estado')
    if ', listo' in oye(3, ('ESTADO',)): break
    time.sleep(2)
else: raise SystemExit('el Gear4 no esta conectado')
for espera in (4, 1):
    manda('aprender'); oye(espera); manda('cancelar'); oye(5, ('FALLO', 'OK'))
    for o in ('version', 'bateria'): manda(o); oye(10, ('FALLO', 'OK'))
oye(3)
