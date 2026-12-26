#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Lista los equipos que el chip IR trae de fabrica: pregunta las teclas de cada numero (orden 02, solo lee; ~0,24 s cada uno).
Uso: barrer_equipos.py TIPOS [ULTIMO]    p. ej. barrer_equipos.py 0123 0FFF
     GEAR4_ESP=/dev/ttyUSB0 barrer_equipos.py TIPOS    a traves del puente ESP32 (impl/esp32), sin el Bluetooth del PC
     GEAR4_PASADA=nombre    empieza de cero en ../capturas/barrido-nombre.json y .tsv, sin tocar lo anterior (rectificar.py)
Guarda ../equipos-de-fabrica.tsv (equipo, codigo UEI, teclas) y sigue donde iba (../capturas/barrido.json)."""
import json, os, re, sys, time
import gear4_ctl as g
LETRA = dict(zip("0123456789ABCDEF", ["T", "C", "N", "S", "V", "Y+", "Y", "R/M", "A", "D", "H", "T+", "C+", "N+", "S+", "M/A+"]))   # chip-uei.md
AVANCE = os.path.join(g.CAP, "barrido.json"); SALIDA = os.path.join(g.AQUI, "..", "equipos-de-fabrica.tsv")
if os.environ.get("GEAR4_PASADA"): AVANCE = os.path.join(g.CAP, "barrido-%s.json" % os.environ["GEAR4_PASADA"]); SALIDA = AVANCE[:-4] + "tsv"
av = json.load(open(AVANCE)) if os.path.exists(AVANCE) else {"hecho": {}, "equipos": {}}
def guardar():
    json.dump(av, open(AVANCE + ".tmp", "w")); os.replace(AVANCE + ".tmp", AVANCE)
    with open(SALIDA, "w") as f:
        f.write("equipo\tcodigo\tteclas\n")
        for e, t in sorted(av["equipos"].items()):
            n = int(e[1:], 16); mas = LETRA[e[0]].endswith("+")
            f.write("%s\t%s%04d\t%s\n" % (e, LETRA[e[0]].rstrip("+"), n + 4096 * mas, t))
ult = int(sys.argv[2], 16) if len(sys.argv) > 2 else 0xFFF
def por_esp(puerto, tipos):
    import serial, termios
    s = serial.Serial(); s.port, s.baudrate, s.timeout, s.dtr, s.rts = puerto, 115200, 0.5, True, True; s.open()     # abrir no reinicia la placa
    m = termios.tcgetattr(s.fd); m[2] &= ~termios.HUPCL; termios.tcsetattr(s.fd, termios.TCSANOW, m); time.sleep(0.3); s.reset_input_buffer()
    def pide(o, seg):
        s.reset_input_buffer(); s.write(o.encode() + b"\n"); fin = time.time() + seg
        while time.time() < fin:
            l = s.readline().decode(errors="replace").strip()
            if l.startswith(("OK", "FALLO")): return l
        return "sin respuesta del ESP32"
    for t in tipos:
        fallas = 0
        while av["hecho"].get(t, -1) < ult:
            n = av["hecho"].get(t, -1) + 1; r = pide("mapa %s%03X" % (t, n), 45)
            if r.startswith("OK datos") or r == "OK mapa":
                d = r[8:].strip() if r.startswith("OK datos") else ""
                if d[2:]: av["equipos"]["%s%03X" % (t, n)] = bytes.fromhex(d[2:]).hex(" ")
            elif r == "FALLO ocupado": time.sleep(1); continue                 # Home Assistant lo esta usando
            elif r == "FALLO mapa: tipo invalido": av.setdefault("tipo_invalido", {})[t] = av.get("tipo_invalido", {}).get(t, 0) + 1     # lo dice el chip: ese tipo no existe
            elif r != "FALLO mapa: equipo invalido":
                fallas += 1; print(time.strftime("%T"), "tipo %s, %03X: %s" % (t, n, r), flush=True); guardar(); time.sleep(5)
                if fallas > 60: sys.exit("demasiadas fallas")
                continue
            av["hecho"][t] = n
            if n % 32 == 31: guardar()
        guardar(); print("%s tipo %s (%s): %d equipos, %d fallas. %s" % (time.strftime("%T"), t, LETRA[t], sum(e[0] == t for e in av["equipos"]), fallas, pide("bateria", 45)), flush=True)
if os.environ.get("GEAR4_ESP"): por_esp(os.environ["GEAR4_ESP"], sys.argv[1].upper()); sys.exit()
for t in sys.argv[1].upper():
    while av["hecho"].get(t, -1) < ult:
        if not g.viva(): g.abrir("3600")
        a = av["hecho"].get(t, -1) + 1; b = min(a + 127, ult); n = len(g.leer())
        open(g.CTL, "a").write("barrer %s%03X %s%03X\n" % (t, a, t, b)); visto = 0; fin = time.time() + 15
        while time.time() < fin and g.viva() and "barrido %s%03X" % (t, b) not in g.leer()[n:]:
            time.sleep(0.3)
            if len(g.leer()) > visto: visto = len(g.leer()); fin = time.time() + 15      # 15 s sin nada nuevo: se corto
        for e, est, r in re.findall(r"barrido (\w{4}) estado (\d+) ([0-9a-f ]*)\n", g.leer()[n:]):
            r = r.split()
            if est != "0" or len(r) < 2: break                         # el chip no contesto: se repite desde aqui
            if r[1] == "00" and len(r) > 2: av["equipos"][e] = " ".join(r[2:])
            av["hecho"][t] = int(e[1:], 16)
        guardar()
        if av["hecho"].get(t, -1) < b: print("tipo %s: corte en %03X" % (t, av["hecho"].get(t, -1) + 1), flush=True); g.main(["cerrar"]); time.sleep(3)
    print("tipo %s (%s): %d equipos" % (t, LETRA[t], sum(e[0] == t for e in av["equipos"])), flush=True)
