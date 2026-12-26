#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Espera la conexion y ESCRIBE «reintentar sin pausas» = 0 (orden 63); la placa no llama, solo escucha,
para no cruzarse con las llamadas del Gear4. Uso: volver_a_cero.py SEGUNDOS [log]"""
import serial, sys, termios, time
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = '/dev/ttyUSB0', 115200, 0.5, True, True; s.open()
m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m)
s.dtr = False; time.sleep(0.2); s.dtr = True; time.sleep(2.5); s.write(b'descansar\n')      # reinicia la placa y la calla antes de su primera llamada
t0 = q = time.time(); s.write(b'estado\n'); log = open(sys.argv[2], 'w') if len(sys.argv) > 2 else None
while time.time() - t0 < float(sys.argv[1]):
    l = s.readline().decode(errors='replace').strip()
    if l and log: log.write('%.1f %s\n' % (time.time() - t0, l)); log.flush()
    if 'ESTADO' in l and 'desconectado' in l and 'en descanso' not in l: s.write(b'descansar\n')
    if 'CONECTADO' in l: print(time.strftime('%T'), l[-30:], flush=True); s.write(b'guardar 63 00\n')       # en cola: sale antes que el descanso
    if l.startswith('OK guardar') or ('ESTADO' in l and ', listo' in l): s.write(b'leer 64\n')
    if l == 'OK datos 00': print(time.strftime('%T'), 'quedo en 0 a los %.0f s' % (time.time() - t0)); s.write(b'conectar\n'); break
    if time.time() - q > 2: s.write(b'estado\n'); q = time.time()
else: print(time.strftime('%T'), 'sin conexion todavia'); sys.exit(1)
