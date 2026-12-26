#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Llama al Gear4 desde el PC (RFCOMM 1) una y otra vez y dice que contesta. Uso: llamar.py [SEGUNDOS]. No manda datos."""
import os, re, socket, sys, time
env = dict(re.findall(r"^(\w+)=(\S+)", open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".env")).read(), re.M))
t0 = time.time()
while time.time() - t0 < float(sys.argv[1] if len(sys.argv) > 1 else 50):
    t = time.time(); s = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM); s.bind((env["GEAR4_ADAPTADOR"], 0)); s.settimeout(12)
    try:
        s.connect((env["GEAR4_MAC"], 1)); r = "CONTESTO"; s.settimeout(3)
        try: r += " y mando " + s.recv(64).hex(" ")
        except OSError as e: r += " sin datos (%s)" % e
    except OSError as e: r = str(e)
    s.close(); print("%5.1f  +%.1f s  %s" % (t - t0, time.time() - t, r), flush=True); time.sleep(1.5)
