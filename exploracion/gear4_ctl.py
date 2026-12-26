#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Maneja el Gear4 UnityRemote sin la app. Prototipo: deja una sesion en segundo plano y le manda ordenes.

  gear4_ctl.py abrir [SEGUNDOS]        busca al Gear4 (debe estar encendido) y deja la sesion abierta (900 s)
  gear4_ctl.py aprender NOMBRE         escucha un control hasta 30 s y guarda ../capturas/ir/NOMBRE.hex. Ctrl+C lo cancela
  gear4_ctl.py emitir NOMBRE [VECES]   emite una captura
  gear4_ctl.py tecla T0812 vol+ [VECES]     un toque de una tecla de fabrica, por equipo y nombre o numero (tambien 032C 06)
  gear4_ctl.py mantener T0812 vol+ [MS]     la mantiene oprimida, de 100 a 6000 ms (1000)
  gear4_ctl.py secuencia T0812 1 2 ok       varias teclas seguidas, por ejemplo un canal
  gear4_ctl.py orden "mapa 0000"       otra orden: version, equipos, mapa EEEE, pulso EEEE TT MSMS, 5D... (gear4_ordenes.py)
  gear4_ctl.py bateria                 voltios de las 3 pilas
  gear4_ctl.py descansar               cuelga y lo deja callado 10 min, disponible para la proxima
  gear4_ctl.py cerrar                  cuelga; el Gear4 sigue llamando, cada vez mas espaciado
Si no hay sesion, las ordenes la abren solas.
"""
import os, re, subprocess, sys, time
import ir_uei
from gear4_ordenes import equipo, incompleta, tecla
AQUI = os.path.dirname(os.path.abspath(__file__)); CAP = os.path.join(AQUI, "..", "capturas")
CTL, SAL, PID = (os.path.join(CAP, "sesion." + x) for x in ("ordenes", "salida", "pid"))
os.makedirs(os.path.join(CAP, "ir"), mode=0o700, exist_ok=True)
ESTADO = ["bien", "equipo invalido", "tipo invalido", "tecla invalida", "FDRA invalido", "sin memoria", "tiempo agotado al aprender",
          "formato invalido", "ya cargado", "voltaje bajo", "memoria de aprendizaje invalida"]
leer = lambda: open(SAL).read() if os.path.exists(SAL) else ""

def viva():
    try:
        p = int(open(PID).read())
        try: os.waitpid(p, os.WNOHANG)       # si es hija nuestra y ya murio, sin esto queda zombi y parece viva
        except ChildProcessError: pass
        os.killpg(p, 0); return True
    except (OSError, ValueError): return False

def tramas(texto):
    """Respuestas AA 55 del Gear4 en un trozo de registro."""
    return [bytes.fromhex(m) for m in re.findall(r"\*\*\* DATOS sesion \w+ \| (aa 55 [0-9a-f ]+?) \|", texto)]

def final(texto):
    """Primera respuesta 20 que no sea «en curso» (6) ni «ocupado» (7), que iap_saludo.py repite solo."""
    return next((t for t in tramas(texto) if t[3] == 0x20 and t[5] not in (6, 7)), None)

def corte(texto):
    m = re.findall(r"DESPEDIDA: (\w+)", texto); return "se corto la conexion: " + (m[-1] if m else "sin aviso del Gear4")

def pedir(o, espera=12):
    """Para lo que termina despues de varias respuestas: espera el RESULTADO que da iap_saludo.py."""
    if not viva(): abrir()
    n = len(leer())
    with open(CTL, "a") as f: f.write(o + "\n")
    fin = time.time() + espera
    while time.time() < fin:
        x = re.search(r"RESULTADO " + re.escape(o) + ": (.*)", leer()[n:])
        if x: return x[1]
        if not viva(): return corte(leer()[n:])
        time.sleep(0.05)
    return "sin respuesta"

def orden(o, espera=9):
    if not viva(): abrir()
    n = len(leer())
    with open(CTL, "a") as f: f.write(o + "\n")
    fin = time.time() + espera
    while time.time() < fin and viva():
        if "orden no permitida" in leer()[n:]: sys.exit("orden no permitida")
        t = final(leer()[n:])
        if t: return t
        time.sleep(0.2)
    sys.exit("sin respuesta a " + o if viva() else corte(leer()[n:]))

def chip(t):
    """Respuesta del chip IR (desde el estado), o termina con el error."""
    if t[5]: sys.exit("Gear4: estado %d" % t[5])
    c = t[7:-1]
    if c[0] & 15: sys.exit("chip IR: " + (ESTADO + ["?"] * 5)[c[0] & 15])
    return c

def abrir(seg="900"):
    if viva(): return print("ya hay una sesion")
    for x in (CTL, SAL): open(x, "w").close()
    p = subprocess.Popen(["./gear4_sesion.sh", "--sesion", "--control", CTL], cwd=AQUI, stdin=subprocess.DEVNULL, start_new_session=True,
                         stdout=open(SAL, "w"), stderr=subprocess.STDOUT, env={**os.environ, "ESPERA": "540", "SEGUNDOS": seg})
    open(PID, "w").write(str(p.pid)); print("buscando al Gear4 (si estaba apagado, enciendelo)", flush=True)
    while p.poll() is None:
        if "estado 00 a cmd 3f" in leer(): time.sleep(5); return print("sesion abierta")   # antes de ~4 s el chip IR no contesta
        time.sleep(0.5)
    sys.exit("no conecto; ver " + SAL)

def main(a):
    MIN = {"abrir": 1, "aprender": 2, "emitir": 2, "tecla": 3, "mantener": 3, "secuencia": 3, "orden": 2, "bateria": 1, "descansar": 1, "cerrar": 1}
    if not a or a[0] not in MIN or len(a) < MIN[a[0]]: sys.exit(__doc__)
    if a[0] in ("aprender", "emitir") and not re.fullmatch(r"[a-z0-9-]+", a[1]): sys.exit("nombre: minusculas, numeros y guiones")
    if a[0] == "abrir": abrir(*a[1:2])
    elif a[0] in ("cerrar", "descansar"):
        if a[0] == "descansar": orden("descansar"); time.sleep(1)
        if viva() and a[0] == "cerrar":      # cortar con una consulta a medias lo dejo mudo una vez (2026-12-25)
            with open(CTL, "a") as f: f.write("parar\n")
            time.sleep(2.5)
        viva() and os.killpg(int(open(PID).read()), 15); print("cerrada")
    elif a[0] == "orden": t = orden(a[1]); print("estado %d" % t[5], t[6:-1].hex(" "))
    elif a[0] == "bateria":
        v = orden("5E")[6] / 10      # umbrales del firmware (00401): 3,6 y 3,3 avisa, 3,0 se apaga
        print("%.1f V: %s" % (v, "bien" if v >= 3.6 else "baja" if v >= 3.3 else "muy baja" if v >= 3.0 else "se apaga sola"))
    elif a[0] == "aprender":
        f = os.path.join(CAP, "ir", a[1] + ".hex")
        if os.path.exists(f): sys.exit("ya existe " + f)
        viva() or abrir(); print("ahora: presiona el boton medio segundo, junto al LED rojo", flush=True); 
        try: d = chip(orden("aprender", 36))
        except KeyboardInterrupt:
            with open(CTL, "a") as g: g.write("cancelar\n")
            time.sleep(3.5); sys.exit("cancelada; no se guardo nada")
        if incompleta(d): sys.exit("senal incompleta: acerca el control, de frente, y repite. No se guardo")
        os.makedirs(os.path.dirname(f), exist_ok=True); open(f, "w").write(d.hex() + "\n")
        p, pares, idx = ir_uei.leer(d); print("guardado: %.1f kHz, Samsung %s" % (p / 1000, ir_uei.samsung(pares, idx)))
    elif a[0] in ("tecla", "mantener", "secuencia"):
        e, ts = equipo(a[1]), [tecla(x) for x in (a[2:] if a[0] == "secuencia" else a[2:3])]
        if e is None: sys.exit("equipo: como T0812 o 032C")
        if None in ts: sys.exit("tecla desconocida")
        x = int(a[3]) if len(a) > 3 and a[0] != "secuencia" else 1000 if a[0] == "mantener" else 1
        if a[0] == "mantener" and not 100 <= x <= 6000: sys.exit("de 100 a 6000 ms")
        for i, t in enumerate(ts * x if a[0] == "tecla" else ts):
            if i: time.sleep(0.3)
            r = pedir("sostener %04X %02X %04X" % (e, t, x) if a[0] == "mantener" else "pulso %04X %02X 0064" % (e, t))
            if r != "ok": sys.exit("%s: %s" % (a[2 + i] if a[0] == "secuencia" else a[2], r))
        print("emitida")
    else:
        if not os.path.exists(os.path.join(CAP, "ir", a[1] + ".hex")): sys.exit("no existe esa captura")
        for i in range(int(a[2]) if len(a) > 2 else 1): time.sleep(1 if i else 0); chip(orden("captura " + a[1])); print("emitida")

if __name__ == "__main__": main(sys.argv[1:])
