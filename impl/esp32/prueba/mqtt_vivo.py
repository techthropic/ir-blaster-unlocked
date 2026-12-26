#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""El contrato contra el puente real, por MQTT. Lee red.env. EMITE la tecla indicada solo con --emitir EQUIPO TECLA. Uso: mqtt_vivo.py [--emitir T0812 vol+ | --aprender NOMBRE | --repetir NOMBRE]
--aprender espera el control 31 s y guarda la tecla; --repetir la EMITE una vez."""
import json, os, sys, time, statistics
import paho.mqtt.client as mqtt
from urllib.parse import urlparse
v = dict(l.rstrip("\n").split("=", 1) for l in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../red.env")) if "=" in l)
u = urlparse(v["mqtt"]); rs = {}; est = {}
def llega(c, _, m):
    t = m.topic.split("/")[-1]; d = m.payload.decode()
    if t == "resultado": j = json.loads(d); rs[j["id"]] = (time.time(), j)
    elif t != "orden": est[t] = d; print("  ", t, d, "(retenido)" if m.retain else "", flush=True)
c = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2); c.username_pw_set(v["usuario"], v["clave"]); c.on_message = llega
c.on_connect = lambda c, *_: c.subscribe("ir/gear4/#", 1)
c.connect(u.hostname, u.port or 1883); c.loop_start(); fin = time.time() + 45
while time.time() < fin and not ("lista" in est.get("estado", "")): time.sleep(0.1)
def pide(seg=20, **o):
    o.setdefault("id", "p%d" % time.time_ns()); t = time.time(); c.publish("ir/gear4/orden", json.dumps(o), 1)
    while time.time() - t < seg:
        if o["id"] in rs: return rs[o["id"]][0] - t, rs[o["id"]][1]
        time.sleep(0.005)
    return None, None
def di(que, ok, x=""): print("bien" if ok else "MAL ", que, x, flush=True)
di("publica disponible y estado", est.get("disponible") == "online" and "lista" in est.get("estado", ""))
if "--aprender" in sys.argv:
    print("APRENDIENDO: presiona la tecla ahora", flush=True); d, r = pide(45, accion="aprender", captura=sys.argv[-1], vence_ms=10000); print(r, "%.1f s" % d if d else ""); sys.exit()
if "--repetir" in sys.argv: print(pide(accion="emitir_captura", captura=sys.argv[-1], vence_ms=10000)); sys.exit()
_, r = pide(accion="borrar", vence_ms=1000); di("accion desconocida rechazada", r and not r["ok"], r)
_, r = pide(accion="emitir", equipo="T0812", tecla="vol+"); di("sin vence_ms rechazada", r and not r["ok"], r)
n = [pide(accion="emitir_captura", captura="no-existe", vence_ms=2000)[0] for _ in range(20)]; di("20 viajes de red", None not in n, "mediana %.0f ms, peor %.0f ms" % (statistics.median(n) * 1000, max(n) * 1000) if None not in n else n)
d, r = pide(accion="guardar_captura", captura="prueba", datos="0000014e00ff"); di("guardar_captura", r and r["ok"], "%.0f ms" % (d * 1000) if d else "")
if "--emitir" in sys.argv:
    i = sys.argv.index("--emitir")
    for _ in range(3): d, r = pide(accion="emitir", equipo=sys.argv[i + 1], tecla=sys.argv[i + 2], vence_ms=5000); di("emitir", r and r["ok"], "%.0f ms %s" % (d * 1000, r) if d else ""); time.sleep(1)
