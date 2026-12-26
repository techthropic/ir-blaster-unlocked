#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""«aprender» y «cancelar» por MQTT contra el puente real. No emite ni guarda. Lee red.env. Uso: cancelar_mqtt.py"""
import json, os, time
import paho.mqtt.client as mqtt
from urllib.parse import urlparse
v = dict(l.rstrip("\n").split("=", 1) for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../red.env")) if "=" in l)
u = urlparse(v["mqtt"]); rs = {}; caps = []; t0 = time.time()
def llega(c, _, m):
    if m.topic.endswith("/resultado"):
        j = json.loads(m.payload); rs[j["id"]] = j; print("%5.1f  %s" % (time.time() - t0, {k: x for k, x in j.items() if k != "datos"}), flush=True)
    elif m.topic.endswith("/capturas"): caps.append(json.loads(m.payload))
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2); c.username_pw_set(v["usuario"], v["clave"]); c.on_message = llega
c.on_connect = lambda c, *_: c.subscribe("ir/gear4/#", 1)
c.connect(u.hostname, u.port or 1883); c.loop_start(); time.sleep(3)
antes = caps[-1]; x = "canc%d" % t0; a, b = x + "a", x + "b"
def manda(**o): c.publish("ir/gear4/orden", json.dumps(o), 1); print("%5.1f > %s" % (time.time() - t0, o["accion"]), flush=True)
manda(id=a, accion="aprender", captura="prueba-cancelar", vence_ms=60000); time.sleep(3); manda(id=b, accion="cancelar")
f = time.time() + 10
while time.time() < f and not (a in rs and b in rs): time.sleep(0.1)
time.sleep(1); c.loop_stop()
assert rs[b]["ok"] and rs[a].get("error") == "cancelada" and caps[-1] == antes, "algo no salio como se esperaba"
print("bien; siguen las mismas %d capturas" % len(antes))
