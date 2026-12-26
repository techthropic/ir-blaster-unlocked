#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Prueba el cliente de Linux sin Bluetooth ni Gear4: compara gear4_ordenes.py con el uei.c del ESP32, y corre iap_saludo.py contra un Gear4 de mentira."""
import ctypes, os, pathlib, runpy, socket, subprocess, sys, tempfile, threading, time, unittest
A = pathlib.Path(__file__).resolve().parent; sys.path.insert(0, str(A)); sys.dont_write_bytecode = True
import gear4_ordenes as g
S = b"\0\0\1\x10\0\xd2\2\x08\xd1\x08\xd8\1\x20\1\x14\4\0\x11"        # captura inventada: estado, memoria, largo, periodo, 2 pares, 4 indices
UIB = lambda x: b"UIB1" + bytes([len(x)]) + x

class Ordenes(unittest.TestCase):
    def test_igual_que_el_esp32(s):
        with tempfile.TemporaryDirectory() as d:
            subprocess.run(["cc", "-shared", "-fPIC", "-o", d + "/u.so", A / "../impl/esp32/main/uei.c"], check=True); f = ctypes.CDLL(d + "/u.so").uei_orden
            for o, n, a in (("version", "version", b""), ("parar", "parar", b""), ("equipos", "equipos", b""), ("aprender", "aprender", b""), ("mapa 032C", "mapa", b"\3\x2c"),
                            ("tecla 032C 06", "tecla", b"\3\x2c\6"), ("sigue 032C 06", "sigue", b"\3\x2c\6"), ("captura x", "captura", S)):
                b, k = ctypes.create_string_buffer(300), ctypes.c_size_t(); f(n.encode(), a, ctypes.c_size_t(len(a)), b, ctypes.byref(k))
                s.assertEqual(g.armar(o, lambda _: S)[1], b.raw[:k.value], o)
    def test_pulso_y_sostener(s):
        s.assertEqual(g.armar("pulso 032C 06 0064"), (3, b"\0\x64" + UIB(b"\1\3\x2c\6\0\0\0"))); s.assertEqual(g.armar("sostener 032C 06 07D0"), (2, UIB(b"\1\3\x2c\6\0\0\0")))
        for o in ("pulso 032C 06 0009", "pulso 032C 06 03E9", "sostener 032C 06 1771", "sostener 032C 06", "05", "50", "7A", "06", "", "captura ../x", "tecla 32C 06", "leer 05"): s.assertIsNone(g.armar(o, lambda _: S), o)
    def test_nombres(s):
        s.assertEqual([g.equipo(x) for x in ("T0812", "032c", "C0000", "V5000", "x", "T81")], [0x32C, 0x32C, 0x1000, None, None, None]); s.assertEqual([g.tecla(x) for x in ("vol+", "0", "9", "2A", "nada")], [6, 0x12, 0x11, 0x2A, None])
    def test_incompleta(s):
        s.assertFalse(g.incompleta(S)); s.assertTrue(g.incompleta(S[:17])); s.assertTrue(g.incompleta(b"\6" + S[1:]))
        c = lambda primera: b"\0\0\1\0\0\xd2\3" + primera + b"\1\x20\1\x20" * 2 + b"\6\x01\x11\x11"
        s.assertTrue(g.incompleta(c(b"\0\x40\1\x20"))); s.assertFalse(g.incompleta(c(b"\1\x10\1\x20")))

class Falso:
    """Un Gear4 al otro lado de un socketpair. contesta(cmd, datos, veces que ha llegado) -> lista de (estado, datos del chip) o None para callar."""
    def __init__(s, ordenes, contesta, seg=3, despide=None, luego=()):
        s.a, s.b = socket.socketpair(); s.vistos = []; s.contesta = contesta; s.d = tempfile.TemporaryDirectory(); s.ctl = s.d.name + "/ctl"; s.salida = []
        pathlib.Path(s.ctl).write_text("".join(o + "\n" for o in ordenes)); s.despide = despide; s.luego = luego; s.seg = seg
    def trama(s, cmd, d): p = b"\0" + bytes([cmd]) + b"\0\1" + d; return b"\xff\x55" + bytes([len(p)]) + p + bytes([-(len(p) + sum(p)) & 255])
    def gear4(s, cmd, d): s.b.sendall(s.trama(0x42, b"\0\1" + g.gear4(cmd, d)))
    def atiende(s):
        s.b.sendall(s.trama(0x41, b"\0\x3f")); buf = b""
        while True:
            try: x = s.b.recv(999)
            except OSError: return
            if not x: s.colgo = time.time(); return
            buf += x
            while len(buf) > 3 and len(buf) >= buf[2] + 4:
                p, buf = buf[3:3 + buf[2]], buf[buf[2] + 4:]
                if p[1] != 0x43: continue
                t = p[6:]; s.vistos.append((time.time(), t[3], t[4:-1]))
                for e, d in s.contesta(t[3], t[4:-1], sum(v[1] == t[3] for v in s.vistos)) or (): s.gear4(0x20, bytes([t[3], e]) + d)
    def corre(s):
        real, args, salida = socket.socket, sys.argv, sys.stdout
        class Envuelto:
            def bind(e, *_): pass
            def connect(e, *_): pass
            def __getattr__(e, n): return getattr(s.a, n)
        threading.Thread(target=s.atiende, daemon=True).start()
        for espera, o in s.luego: threading.Timer(espera, lambda o=o: open(s.ctl, "a").write(o + "\n")).start()
        if s.despide: threading.Timer(0.5, lambda: (s.gear4(0xA2, bytes([s.despide])), time.sleep(0.1), s.b.close())).start()
        lee, escribe = os.pipe(); viejo = os.dup(1); os.dup2(escribe, 1)
        try:
            socket.socket = lambda *_, **__: Envuelto(); sys.argv = ["iap_saludo.py", "x", "y", "--sesion", "--control", s.ctl, "--segundos", str(s.seg)]
            sys.stdout = open(1, "w", closefd=False); runpy.run_path(str(s.d_copia()), run_name="__main__")
        finally: sys.stdout.flush(); socket.socket, sys.argv, sys.stdout = real, args, salida; os.dup2(viejo, 1); os.close(escribe); os.close(viejo)
        s.texto = open(lee).read(); return s
    def d_copia(s):                                          # corre desde una copia, para que su registro quede en la carpeta temporal
        c = pathlib.Path(s.d.name) / "exploracion"; c.mkdir(); (c / "iap_saludo.py").write_bytes((A / "iap_saludo.py").read_bytes()); return c / "iap_saludo.py"
    cmds = property(lambda s: [c for _, c, _ in s.vistos])

BIEN = (0, b"\1\0")
class Sesion(unittest.TestCase):
    def test_pulso(s): f = Falso(["pulso 032C 06 0064"], lambda *_: [(6, b""), BIEN], 1).corre(); s.assertIn("RESULTADO pulso 032C 06 0064: ok", f.texto); s.assertEqual(f.cmds, [3])
    def test_pulso_sin_respuesta_cuelga(s): f = Falso(["pulso 032C 06 0064"], lambda *_: None, 9); t = time.time(); f.corre(); s.assertIn("cuelgo", f.texto); s.assertLess(time.time() - t, 4)
    def test_ocupado_repite(s): f = Falso(["pulso 032C 06 0064"], lambda c, d, n: [(7, b"")] if n < 3 else [BIEN], 3).corre(); s.assertIn(": ok", f.texto); s.assertEqual(f.cmds, [3, 3, 3])
    def test_error_del_chip(s): s.assertIn("RESULTADO pulso FFFF 06 0064: chip 1", Falso(["pulso FFFF 06 0064"], lambda *_: [(0, b"\1\1")], 1).corre().texto)
    def test_sostener_chip_contesta(s):
        f = Falso(["sostener 032C 06 01F4"], lambda *_: [BIEN], 2).corre(); s.assertIn(": ok", f.texto); s.assertEqual(f.cmds, [2, 1]); s.assertAlmostEqual(f.vistos[1][0] - f.vistos[0][0], 0.5, delta=0.2)
    def test_sostener_chip_callado(s):                       # solo el 04 lo suelta, y despues un «parar» confirmado
        f = Falso(["sostener 032C 06 01F4"], lambda c, d, n: [(0, b"")] if c == 4 else [BIEN] if c == 1 else None, 3)
        q = f.contesta; f.contesta = lambda c, d, n: (f.gear4(0x20, b"\2\0\1\6"), None)[1] if c == 4 else q(c, d, n); f.corre(); s.assertIn(": ok", f.texto); s.assertEqual(f.cmds, [2, 4, 1])
    def test_sostener_no_para_cuelga(s): f = Falso(["sostener 032C 06 01F4"], lambda c, d, n: [BIEN] if c == 2 else None, 9); t = time.time(); f.corre(); s.assertIn("cuelgo", f.texto); s.assertLess(time.time() - t, 5)
    def test_parar_ocupado_insiste(s): f = Falso(["sostener 032C 06 01F4"], lambda c, d, n: [(7, b"")] if c == 1 and n < 3 else [BIEN], 4).corre(); s.assertIn(": ok", f.texto); s.assertEqual(f.cmds, [2, 1, 1, 1])
    def test_cancelar(s): f = Falso(["aprender"], lambda c, d, n: [(0, b"")] if c == 4 else None, 4, luego=[(0.5, "cancelar")]).corre(); s.assertIn("RESULTADO aprender: cancelada", f.texto); s.assertEqual(f.cmds, [2, 4])
    def test_una_a_la_vez(s): f = Falso(["5E", "version"], lambda c, d, n: [(0, b"\x28")] if c == 0x5E else [BIEN], 1).corre(); s.assertEqual(f.cmds, [0x5E, 1]); s.assertEqual(f.texto.count(": ok"), 2)
    def test_despedida(s): s.assertIn("DESPEDIDA: apagado", Falso([], lambda *_: None, 3, despide=2).corre().texto)
    def test_no_permitidas(s): f = Falso(["05", "50", "7A", "borrar"], lambda *_: None, 1).corre(); s.assertEqual(f.cmds, []); s.assertIn("orden no permitida", f.texto)

if __name__ == "__main__":                                   # cada prueba en su proceso, a la vez: casi todo es esperar
    if len(sys.argv) > 1: unittest.main(warnings="ignore")
    n = [k.__name__ + "." + x for k in (Ordenes, Sesion) for x in unittest.TestLoader().getTestCaseNames(k)]
    ps = [(x, subprocess.Popen([sys.executable, __file__, x], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)) for x in n]; malas = 0
    for x, p in ps:
        t = p.communicate()[0]; malas += p.returncode != 0; print("bien " if not p.returncode else "MAL  ", x + ("" if not p.returncode else "\n" + t))
    print(malas, "mal"); sys.exit(malas > 0)
