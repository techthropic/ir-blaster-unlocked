#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""EMITE por MQTT contra el puente real: 3 toques de «vol-» y luego «vol+» mantenido y soltado a los 0,9 s. Lee red.env. Uso: toque_y_mantener_mqtt.py [EQUIPO]"""
import json, os, sys, time
import paho.mqtt.client as mqtt
from urllib.parse import urlparse
v = dict(l.rstrip("\n").split("=", 1) for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../red.env")) if "=" in l)
u = urlparse(v["mqtt"]); rs = {}; est = {}; e = sys.argv[1] if len(sys.argv) > 1 else "T0812"; x = "toq%d" % time.time()
def llega(c, _, m):
    if m.topic.endswith("/resultado"): j = json.loads(m.payload); rs[j["id"]] = (time.time(), j)
    elif m.topic.endswith("/estado"): est.update(json.loads(m.payload))
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2); c.username_pw_set(v["usuario"], v["clave"]); c.on_message = llega
c.on_connect = lambda c, *_: c.subscribe("ir/gear4/#", 1)
c.connect(u.hostname, u.port or 1883); c.loop_start(); time.sleep(1.5)
print("anuncia:", est.get("capacidades")); assert "mantener" in est["capacidades"]
def manda(i, **o): c.publish("ir/gear4/orden", json.dumps(dict(id=x + i, **o)), 1); return time.time()
def espera(i, t):
    while x + i not in rs and time.time() - t < 12: time.sleep(0.01)
    r = rs.get(x + i); print("%-10s %s" % (i, "%4d ms %s" % ((r[0] - t) * 1000, {k: q for k, q in r[1].items() if k != "id"}) if r else "SIN RESPUESTA"), flush=True); assert r and r[1]["ok"]
for i in "123": espera("toque" + i, manda("toque" + i, accion="emitir", equipo=e, tecla="vol-", vence_ms=5000)); time.sleep(1)
time.sleep(2); a = manda("mantener", accion="mantener", equipo=e, tecla="vol+", tope_ms=1500, vence_ms=3000); time.sleep(0.9); b = manda("soltar", accion="soltar"); espera("soltar", b); espera("mantener", a)
assert rs[x + "mantener"][1]["fin"] == "soltada"; print("desde soltar hasta que el chip confirma: %d ms" % ((rs[x + "mantener"][0] - b) * 1000)); c.loop_stop()
