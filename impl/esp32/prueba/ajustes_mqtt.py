#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Contrato 2 contra el puente real, sin emitir: estado, leer_ajustes, reescribir el mismo autoapagado y los rechazos. Lee red.env. Uso: ajustes_mqtt.py"""
import json, os, time
import paho.mqtt.client as mqtt
from urllib.parse import urlparse
v = dict(l.rstrip("\n").split("=", 1) for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../red.env")) if "=" in l)
u = urlparse(v["mqtt"]); rs = {}; ult = {}; t0 = time.time(); k = 0
def llega(c, _, m):
    t = m.topic.split("/")[-1]
    if t == "resultado": j = json.loads(m.payload); rs[j["id"]] = j
    elif t in ("estado", "ajustes", "capturas"): ult[t] = json.loads(m.payload)
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2); c.username_pw_set(v["usuario"], v["clave"]); c.on_message = llega
c.on_connect = lambda c, *_: c.subscribe("ir/gear4/#", 1)
c.connect(u.hostname, u.port or 1883); c.loop_start(); time.sleep(2)
def pide(bien, **o):
    global k; k += 1; i = "aj%d-%d" % (t0, k); c.publish("ir/gear4/orden", json.dumps({"id": i, **o}), 1); f = time.time() + 15
    while time.time() < f and i not in rs: time.sleep(0.05)
    r = rs.get(i); print("%5.1f %s -> %s" % (time.time() - t0, o, {x: y for x, y in (r or {}).items() if x != "id"}), flush=True)
    assert r and r["ok"] == bien, "no salio como se esperaba"
print("estado", ult.get("estado")); print("capturas", len(ult.get("capturas", [])))
pide(True, accion="leer_ajustes"); time.sleep(0.5); a = ult["ajustes"]; print("ajustes", a)
pide(True, accion="escribir_ajustes", autoapagado_min=a["autoapagado_min"], vence_ms=10000); time.sleep(0.5); assert ult["ajustes"] == a
pide(False, accion="escribir_ajustes", autoapagado_min=60); pide(False, accion="escribir_ajustes", horario={"activo": True}); pide(False, accion="escribir_ajustes", nombre="")
pide(True, accion="soltar"); pide(False, accion="secuencia", equipo="T0812", teclas=[], pausa_ms=300, vence_ms=5000)
c.loop_stop(); print("bien")
