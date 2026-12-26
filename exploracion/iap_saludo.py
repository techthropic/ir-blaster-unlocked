#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Hace de iPhone ante el Gear4 UnityRemote (iAP1): identificación, autenticación y sesión de datos.

Abre RFCOMM canal 1, registra todo y contesta únicamente lo que pide la identificación.
Con --sesion pide además el certificado y la firma del accesorio (no los valida) y abre la sesión
de datos del protocolo 1: sin --leer ni --control solo escucha. Para uso normal, gear4_ctl.py.
Uso: iap_saludo.py MAC_GEAR4 MAC_ADAPTADOR [--pasivo] [--sesion] [--entrante] [--leer 5D] [--espera N] [--segundos N]
"""
import re, argparse, os, socket, struct, sys, threading, time
from gear4_ordenes import DESPEDIDA, armar, chip, gear4

ap = argparse.ArgumentParser()
ap.add_argument("mac"); ap.add_argument("adaptador")
ap.add_argument("--pasivo", action="store_true"); ap.add_argument("--sesion", action="store_true"); ap.add_argument("--segundos", type=int, default=30)
ap.add_argument("--leer", choices=["52", "54", "56", "59", "5B", "5D", "5E", "60", "62", "64"], help="un comando Gear4 de solo lectura")
ap.add_argument("--control", help="archivo del que leer ordenes con la sesion abierta, una por linea: ver ORDENES")
ap.add_argument("--entrante", action="store_true", help="esperar a que llame el Gear4 (ya emparejado)")
ap.add_argument("--ambos", action="store_true", help="esperar su llamada y ademas llamarlo: contesta en las pausas entre sus intentos")
ap.add_argument("--espera", type=int, default=60, help="segundos reintentando la conexion")
a = ap.parse_args()
cap = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "capturas",
                   time.strftime("iap-%Y%m%d-%H%M%S.log"))
os.makedirs(os.path.dirname(cap), mode=0o700, exist_ok=True)
f = open(os.open(cap, os.O_CREAT | os.O_WRONLY, 0o600), "w")
t0 = time.time()
def log(*x):
    s = f"{time.time()-t0:8.3f} " + " ".join(map(str, x)); print(s, flush=True); f.write(s + "\n"); f.flush()

def trama(lingo, cmd, datos=b"", tid=None):
    p = bytes([lingo, cmd]) + (struct.pack(">H", tid) if tid is not None else b"") + datos
    c = (bytes([len(p)]) if len(p) < 253 else b"\0" + struct.pack(">H", len(p))) + p
    return b"\xff\x55" + c + bytes([-sum(c) & 255])

def partir(buf):
    out = []
    while True:
        i = buf.find(b"\x55")
        if i < 0: return out, b""
        buf = buf[i:]
        if len(buf) < 2: return out, buf
        h, n = 2, buf[1]
        if n == 0:
            if len(buf) < 4: return out, buf
            h, n = 4, struct.unpack(">H", buf[2:4])[0]
        if len(buf) < h + n + 1: return out, buf
        if n < 2 or sum(buf[1:h+n+1]) & 255: buf = buf[1:]; continue
        out.append(buf[h:h+n]); buf = buf[h+n+1:]

INFO = {1: "nombre", 4: "version firmware", 5: "version hardware", 6: "fabricante", 7: "modelo", 8: "serie"}
def tokens(d):
    """Registra los FID tokens y devuelve los acuses."""
    n, d, ack = d[0], d[1:], b""
    for _ in range(n):
        L = d[0]; t = d[1:1+L]; d = d[1+L:]; ty, sub, v = t[0], t[1], t[2:]
        extra = b""
        if (ty, sub) == (0, 0): log("   Identify lingos/opciones", v.hex(" "))
        elif (ty, sub) == (0, 1): log("   AccCaps", v.hex(" "))
        elif (ty, sub) == (0, 2):
            x = v[1:]; extra = v[:1]
            log("   AccInfo", INFO.get(v[0], v[0]), x.rstrip(b"\0").decode("latin1") if v[0] in (1, 6, 7, 8) else x.hex("."))
        elif (ty, sub) == (0, 4): extra = v[:1]; log("   EAProtocol indice", v[0], v[1:].rstrip(b"\0").decode("latin1"))
        elif (ty, sub) == (0, 5): log("   BundleSeedID", v.rstrip(b"\0").decode("latin1"))
        else: log("   token", ty, sub, v.hex(" "))
        ack += bytes([3 + len(extra), ty, sub, 0]) + extra
    return bytes([n]) + ack

def servidor(espera):
    """Ofrece el servicio que tienen los iPhone (...cacafe) y espera a que el Gear4 llame.
    Ya emparejado, es el quien llama; el canal 1 suyo solo contesta recien puesto a emparejar."""
    import dbus, dbus.service, dbus.mainloop.glib
    from gi.repository import GLib
    dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
    bus, hallado = dbus.SystemBus(), []
    class Perfil(dbus.service.Object):
        @dbus.service.method("org.bluez.Profile1", in_signature="oha{sv}", out_signature="")
        def NewConnection(self, disp, fd, prop):
            n = fd.take()
            if str(disp).endswith(a.mac.upper().replace(":", "_")): hallado.append(n)
            else: log("rechazado", disp); os.close(n)
        @dbus.service.method("org.bluez.Profile1", in_signature="o", out_signature="")
        def RequestDisconnection(self, disp): log("BlueZ pide desconectar")
        @dbus.service.method("org.bluez.Profile1", in_signature="", out_signature="")
        def Release(self): pass
    servidor.vivo = Perfil(bus, "/gear4/iap")
    dbus.Interface(bus.get_object("org.bluez", "/org/bluez"), "org.bluez.ProfileManager1").RegisterProfile(
        "/gear4/iap", "00000000-deca-fade-deca-deafdecacafe", {"Name": "Wireless iAP", "Role": "server",
        "Channel": dbus.UInt16(12), "RequireAuthentication": True, "RequireAuthorization": False})
    log("servicio de iPhone publicado; esperando la llamada")
    ctx, fin = GLib.MainContext.default(), time.time() + espera
    def llamar():                                    # estado 4 del firmware: disponible 20 s despues de cada intento suyo
        while time.time() < fin:
            if hallado: time.sleep(0.2); continue
            c = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM); c.bind((a.adaptador, 0)); c.settimeout(12)
            try: c.connect((a.mac, 1))
            except OSError: c.close(); time.sleep(1); continue
            if hallado: c.close()
            else: servidor.quien = "llamo el PC"; hallado.append(c.detach())
    servidor.quien = "llamo el Gear4"
    if a.ambos: threading.Thread(target=llamar, daemon=True).start()
    while True:
        while ctx.pending(): ctx.iteration(False)
        if time.time() > fin: sys.exit("no llamo")
        if not hallado: time.sleep(0.05); continue
        c = socket.socket(fileno=hallado[0]); c.settimeout(8)
        try:                                         # solo vale si llega el saludo: si las dos llamadas se cruzan, se cortan
            if c.recv(1, socket.MSG_PEEK): return c
        except OSError as e: log("cortada antes del saludo (%s): %s" % (servidor.quien, e))
        c.close(); time.sleep(1); servidor.quien = "llamo el Gear4"; hallado.clear()

fin = time.time() + a.espera; s = servidor(a.espera) if a.entrante or a.ambos else None
while s is None:
    s = socket.socket(socket.AF_BLUETOOTH, socket.SOCK_STREAM, socket.BTPROTO_RFCOMM)
    s.bind((a.adaptador, 0)); s.settimeout(20)
    try: s.connect((a.mac, 1)); break
    except OSError as e:
        s.close(); s = None; log("conexion:", e)
        if time.time() > fin: sys.exit("no conecto")
        time.sleep(3 if e.errno in (12, 13) else 2)
log("CONECTADO", "(%s)" % servidor.quien if a.entrante or a.ambos else "a RFCOMM 1"); s.settimeout(0.1)

def enviar(cmd, datos, tid):
    b = trama(0, cmd, datos, tid); log("TX", b.hex(" ")); s.sendall(b)

_tid = [0x100]
def propio(cmd, datos=b""):
    _tid[0] += 1; enviar(cmd, datos, _tid[0])

abierta = [False]
def abrir():                             # sesion 1, protocolo 1; una sola vez
    if not abierta[0]: abierta[0] = True; propio(0x3F, b"\0\1\1")

sesion, hechas = [False], 0
barrido = [0, -1]                        # siguiente equipo y ultimo: "barrer EEEE EEEE" pregunta las teclas de cada uno (solo lee)
def barrer():
    if barrido[0] <= barrido[1]:
        propio(0x43, b"\0\1" + gear4(1, chip(b"\x02" + struct.pack(">H", barrido[0])))); barrido[0] += 1
guardada = lambda n: bytes.fromhex(open(os.path.join(os.path.dirname(cap), "ir", n + ".hex")).read())
cur = {}                                 # la orden en curso: o, cmd, t (trama), t0, y si aplica vence, repetir, soltar, fin
def mandar(o, cmd, datos=b""): t = gear4(cmd, datos); log("   >>> Gear4", o, t.hex(" ")); propio(0x43, b"\0\1" + t); return t
def resultado(x): log("   RESULTADO", cur["o"] + ":", x); cur.clear()
def control():
    """Manda la siguiente orden nueva del archivo de control; solo las de gear4_ordenes.py. Ninguna borra ni carga equipos."""
    global hechas
    if not (a.control and sesion[0] and os.path.exists(a.control)): return
    ls = open(a.control).read().split("\n")[:-1]
    if hechas >= len(ls): return
    o = ls[hechas].strip()
    if cur and o not in ("cancelar", "parar"): return           # una a la vez
    hechas += 1
    if re.fullmatch(r"barrer [0-9A-F]{4} [0-9A-F]{4}", o): barrido[:] = [int(o[7:11], 16), int(o[12:], 16)]; barrer(); return
    if o == "parar":                                            # deja de barrer (la consulta en curso termina) o suelta lo que se sostiene
        barrido[:] = [0, -1]
        if cur.get("soltar"): cur["soltar"] = time.time()
        return
    if o == "cancelar":
        if cur.get("o") == "aprender": mandar(o, 4); cur.update(cancelada=True, vence=time.time() + 3)
        else: log("no se esta aprendiendo")
        return
    try: x = armar(o, guardada)
    except OSError: x = None
    if not x: log("orden no permitida:", o); return
    n, t = o.split()[0], time.time()
    cur.update(o=o, cmd=x[0], datos=x[1], t0=t, vence=t + {"pulso": 3, "aprender": 34}.get(n, 9)); mandar(o, *x)
    if n == "sigue": cur.clear()                                # no termina sola: se deja pasar la orden que la detiene
    if n == "sostener": cur["soltar"] = t + int(o.split()[3], 16) / 1000

def parar(): cur["cmd"], cur["datos"] = armar("parar"); mandar("parar", cur["cmd"], cur["datos"])
def reloj():
    """Repite si el Gear4 estaba ocupado, suelta lo sostenido y vence lo que no contesta. True = hay que colgar."""
    t = time.time()
    if not cur: return False
    if cur.get("repetir") and t >= cur["repetir"]:
        cur["repetir"] = None; mandar(cur["o"], cur["cmd"], cur["datos"])
        if cur.get("soltar"): cur["soltar"] = t + int(cur["o"].split()[3], 16) / 1000
    elif cur.get("soltar") and t >= cur["soltar"]:              # si el chip ya contesto a la 02, el Gear4 esta libre y basta «parar»; si no, solo atiende el 04
        libre = cur.get("contesto") or cur.get("repetir"); cur.update(soltar=None, repetir=None, fin=True, vence=t + 3)
        if libre: parar()
        else: mandar("soltar", 4)
    elif t >= cur["vence"] and not (cur.get("soltar") and cur.get("contesto")):
        emite = cur["o"].split()[0] in ("pulso", "sostener")    # al colgar, el Gear4 le corta la corriente al chip: es la forma segura de parar
        resultado("cancelada" if cur.get("cancelada") else "sin respuesta" + (": cuelgo para que deje de emitir" if emite else "")); return emite
    return False

def respuesta(v):
    """v: trama AA 55 del Gear4."""
    if v[3] == 0xA2 and len(v) >= 6: log("   DESPEDIDA:", DESPEDIDA.get(v[4], "otro")); return
    if v[3] != 0x20 or len(v) < 7 or not cur or v[5] == 6: return
    if cur.get("cancelada") and v[4] == 4: cur["vence"] = time.time() + 1.5; return
    if v[4] != cur["cmd"]: return
    if v[5] == 7 and (cur["cmd"] == 1 or not cur.get("fin")):
        if cur.get("fin") or time.time() - cur["t0"] < 9: cur["repetir"] = time.time() + 0.5
        else: resultado("ocupado")
        return
    ir = v[4] < 4; malo = v[5] or (ir and len(v) > 8 and v[7] & 0x8F)
    if cur.get("fin"):                                          # soltada: falta que el chip atienda un «parar», y ese si lo contesta
        if v[4] == 2: cur["vence"] = time.time() + 3; parar(); return
        if malo: cur["vence"] = 0; return                        # reloj() cuelga
        return resultado("ok")
    if "soltar" in cur and not malo: cur["contesto"] = True; return
    if cur.get("cancelada") and malo: return resultado("cancelada")
    resultado("ok" if not malo else "Gear4 %d" % v[5] if v[5] else "chip %d" % (v[7] & 0x8F))

buf, fin = b"", time.time() + a.segundos
while time.time() < fin:
    control()
    if reloj(): break
    try: d = s.recv(1024)
    except socket.timeout: continue
    except OSError as e: log("fin:", e); break
    if not d: log("el equipo cerro"); break
    log("RX", d.hex(" ")); ps, buf = partir(buf + d)
    for p in ps:
        lingo, cmd = p[0], p[1]; tid = struct.unpack(">H", p[2:4])[0] if len(p) >= 4 else None; v = p[4:]
        log(f"  << lingo {lingo:02x} cmd {cmd:02x} tid {tid} datos {v.hex(' ')}")
        if a.pasivo or lingo: continue
        if cmd == 0x38: enviar(0x02, b"\0\x38", tid)                         # StartIDPS
        elif cmd == 0x11: enviar(0x12, struct.pack(">H", 1000), tid)          # tamano maximo
        elif cmd == 0x4B:                                                     # opciones: general = apps externas
            enviar(0x4C, v[:1] + (struct.pack(">Q", 1 << 9) if v[:1] == b"\0" else bytes(8)), tid)
        elif cmd == 0x39: enviar(0x3A, tokens(v), tid)                        # FID tokens
        elif cmd == 0x3B: log("   EndIDPS estado", v.hex()); enviar(0x3C, b"\0", tid); a.sesion and propio(0x14)
        elif cmd == 0x15 and a.sesion:                                        # certificado, por secciones
            log("   certificado v", v[:2].hex("."), "seccion", v[2:4].hex("/"))
            if len(v) < 4 or v[2] >= v[3]:
                # 0x16, 0x17 y 0x19 repiten el tid del 0x14: con uno nuevo el firmware los descarta (filtro en
                # 0x671c). Sin 0x19 no llega al estado 0x74 y no contesta datos, aunque acepte abrir la sesion.
                enviar(0x16, b"\0", tid); enviar(0x17, os.urandom(20 if v[0] >= 2 else 16) + b"\1", tid)
            else: enviar(0x02, b"\0\x15", tid)
        elif cmd == 0x18 and a.sesion:                                        # firma del reto: aceptada sin validar
            enviar(0x19, b"\0", tid); abrir()
        elif cmd == 0x41: 
            log("   ACK del accesorio: estado", v[:1].hex(), "a cmd", v[1:2].hex())
            if v[:2] == b"\0\x3f": sesion[0] = True
            if v[:2] == b"\0\x3f" and a.leer:
                t = gear4(int(a.leer, 16))
                log("   >>> Gear4", t.hex(" ")); propio(0x43, b"\0\1" + t)
        elif cmd == 0x42:
            log("   *** DATOS sesion", v[:2].hex(), "|", v[2:].hex(" "), "|", ascii(v[2:].decode("latin1")))
            enviar(0x02, b"\0\x42", tid)
            if v[2:4] == b"\xaa\x55" and len(v) > 7: respuesta(v[2:])
            if v[2:4] == b"\xaa\x55" and v[5:7] == b"\x20\x01" and v[7] != 6:
                if barrido[1] >= 0: log("   barrido %04X estado %d %s" % (barrido[0] - 1, v[7], v[8:-1].hex(" ")))
                barrer()
        elif cmd == 0x13: log("   IdentifyDeviceLingoes (iAP antiguo)")
s.close(); log("cerrado; registro en", os.path.realpath(cap))
