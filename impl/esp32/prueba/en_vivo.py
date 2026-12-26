#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Pruebas contra un Gear4 emparejado y encendido. No emite infrarrojo. Uso: en_vivo.py ritmo|descanso|reinicio|ahorro ... [-p PUERTO]"""
import argparse, termios, time
import serial
ap = argparse.ArgumentParser(); ap.add_argument("-p", default="/dev/ttyUSB0"); ap.add_argument("que", nargs="+"); a = ap.parse_args()
s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = a.p, 115200, 0.1, True, True; s.open()
t = termios.tcgetattr(s.fd); t[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, t); t0 = time.time(); visto = []
def linea():
    l = s.readline().decode(errors="replace").strip()
    if l: visto.append(l)
    if l and not l.startswith(("OK datos", "I (")) or "gear4:" in l: print("   %6.1f %s" % (time.time() - t0, l[:110]), flush=True)
    return l
def pide(o): s.write(o.encode() + b"\n")
def espera(pre, seg):
    i = time.time()
    while time.time() - i < seg:
        if linea().startswith(pre): return time.time() - i
def di(que, d): print("%s  %s" % ("MAL " if d is None else "bien", que + ("" if d is None else ": %.1f s" % d)), flush=True)
time.sleep(0.3); s.reset_input_buffer(); pide("estado"); espera(("ESTADO",), 2)
for q in a.que:
    print("==", q, flush=True)
    if q == "ritmo":
        ok = 0; i = time.time()
        for k in range(40): pide("mapa %04X" % (0x90 + k)); ok += espera(("OK", "FALLO mapa: equipo invalido"), 10) is not None
        di("40 consultas al chip, %d contestadas" % ok, time.time() - i if ok == 40 else None)
    elif q == "descanso":
        pide("descansar"); di("cuelga tras descansar", espera(("I (",), 12)); fin = time.time() + 20; n = len(visto)
        while time.time() < fin: linea()
        di("20 s sin llamarlo ni reconectar", None if any("CONECTADO" in x for x in visto[n:]) else 20); pide("bateria"); di("orden que lo despierta", espera(("OK bateria",), 45))
    elif q == "reinicio":
        pide("mapa 0000"); time.sleep(0.05); s.dtr = False; time.sleep(0.1); s.dtr = True      # corte brusco con una consulta a medias
        time.sleep(1); pide("bateria"); di("vuelve y contesta tras el corte", espera(("OK bateria",), 40))
    elif q == "ahorro":
        pide("modo ahorro"); di("descansa solo a los 60 s", espera(("OK descansar",), 75)); pide("modo siempre"); di("y reconecta en modo siempre", espera(("LISTO",), 40))
