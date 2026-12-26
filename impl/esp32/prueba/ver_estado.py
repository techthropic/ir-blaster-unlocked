#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Muestra lo que publica el puente real, con la hora. Solo escucha. Lee red.env. Uso: ver_estado.py [SEGUNDOS]"""
import json, os, sys, time
import paho.mqtt.client as mqtt
from urllib.parse import urlparse
v = dict(l.rstrip("\n").split("=", 1) for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../red.env")) if "=" in l)
u = urlparse(v["mqtt"])
def llega(c, _, m):
    t = m.topic.rsplit("/", 1)[1]; x = m.payload.decode()
    if t == "estado": x = {k: d for k, d in json.loads(x).items() if k != "capacidades"}
    elif t == "capturas": x = "%d capturas" % len(json.loads(x))
    elif t == "resultado": x = {k: d for k, d in json.loads(x).items() if k != "datos"}
    print(time.strftime("%H:%M:%S"), "(retenido)" if m.retain else "", t, x, flush=True)
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2); c.username_pw_set(v["usuario"], v["clave"]); c.on_message = llega
c.on_connect = lambda c, *_: c.subscribe("ir/gear4/#", 1)
c.connect(u.hostname, u.port or 1883); c.loop_start(); time.sleep(float(sys.argv[1]) if len(sys.argv) > 1 else 5); c.loop_stop()
