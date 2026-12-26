# SPDX-License-Identifier: GPL-3.0-or-later
"""Arma las ordenes para el Gear4 desde el PC, sin Bluetooth ni archivos abiertos. Hace lo mismo que uei.c, sesion.c y contrato.c del ESP32: si
cambia alla, cambia aqui. prueba_ordenes.py lo compara. Ninguna borra ni carga: 05, 06, 09, 0C y 22 del chip no estan a proposito."""
import re

LECTURA = ["52", "54", "56", "59", "5B", "5D", "5E", "60", "62", "64"]
TECLAS = {"power": 1, "encender": 2, "apagar": 3, "canal+": 4, "canal-": 5, "vol+": 6, "vol-": 7, "silencio": 8, **{str(i): 8 + i for i in range(1, 10)}, "0": 0x12,
          "entrada": 0x16, "menu": 0x21, "guia": 0x23, "salir": 0x24, "atras": 0x25, "arriba": 0x26, "abajo": 0x27, "izquierda": 0x28, "derecha": 0x29, "ok": 0x2A,
          "info": 0x2E, "hdmi1": 0x49, "hdmi2": 0x4A, "hdmi3": 0x4B, "hdmi4": 0x4C}
DESPEDIDA = {1: "bateria", 2: "apagado", 3: "descanso"}
PULSO, SOSTENER = (10, 1000), (100, 6000)                    # ms

def equipo(x):
    """«T0812», como en las listas publicas, o «032C», como lo pide el chip; None si no vale."""
    if re.fullmatch(r"[TCNSVYRMADH][0-9]{4}", x):
        i, v = "TCNSVYRMADH".index(x[0]), int(x[1:]); t = ("0123467789A" if v < 4096 else "BCDE-5FFF--")[i]
        return None if t == "-" else int(t, 16) << 12 | v & 0xFFF
    return int(x, 16) if re.fullmatch(r"[0-9A-Fa-f]{4}", x) else None

def tecla(x): return TECLAS[x] if x in TECLAS else int(x, 16) if re.fullmatch(r"[0-9A-Fa-f]{2}", x) else None

def gear4(cmd, datos=b""):
    """AA 55 | LEN | CMD | datos | XOR desde LEN."""
    p = bytes([len(datos) + 2, cmd]) + datos; x = 0
    for b in p: x ^= b
    return b"\xaa\x55" + p + bytes([x])

def chip(x): return b"UIB1" + bytes([len(x)]) + x            # orden y datos, sin suma

def armar(o, captura=None):
    """De una orden escrita a (comando Gear4, datos), o None. captura(NOMBRE) da los bytes de una guardada."""
    p = o.split(); n = p[0] if p else ""; h = [bytes.fromhex(x) if re.fullmatch(r"([0-9A-F]{2})+", x) else b"" for x in p[1:]]; largos = [len(x) for x in h]
    if len(p) == 1:
        if n in ("version", "parar"): return 1, chip(b"\x0B")   # el aparato manda un 00 antes de cada orden: eso es lo que detiene
        if n == "equipos": return 1, chip(b"\x11")
        if n == "aprender": return 2, chip(b"\x12\0\1")         # comando 02: espera hasta 31,5 s
        if n == "cancelar": return 4, b""
        if n == "descansar": return 7, b""
        if n in LECTURA: return int(n, 16), b""
    if n == "mapa" and largos == [2]: return 1, chip(b"\2" + h[0])
    if n in ("tecla", "sigue") and largos == [2, 1]: return 1, chip(b"\1" + h[0] + h[1] + (b"\x80" if n == "tecla" else b"\0") + b"\0\0")
    if n in ("pulso", "sostener") and largos == [2, 1, 2]:
        a, b = PULSO if n == "pulso" else SOSTENER; c = chip(b"\1" + h[0] + h[1] + b"\0\0\0")
        if a <= int(p[3], 16) <= b: return (3, h[2] + c) if n == "pulso" else (2, c)
    if n == "captura" and len(p) == 2 and re.fullmatch(r"[a-z0-9-]+", p[1]) and captura:
        d = captura(p[1])
        if 4 < len(d) < 220 and not d[0]: return 1, chip(b"\x10\0\1\x90" + d[1:])
    return None

def incompleta(d):
    """¿Llego cortada la primera marca? Con el control lejos o de lado pasa, y ningun equipo la obedece."""
    if len(d) < 8 or d[0]: return True
    p = d[6]; k = 7 + 4 * p
    if not 0 < p <= 16 or len(d) <= k + 1 or d[k] < 2 or len(d) < k + 1 + (d[k] + 1) // 2: return True
    ix = [d[k + 1 + i // 2] >> (0 if i % 2 else 4) & 15 for i in range(d[k])]
    if max(ix) >= p: return True
    m = [d[7 + 4 * i] << 8 | d[8 + 4 * i] for i in range(p)]; usual = max(range(p), key=ix.count)
    return m[ix[0]] * 10 < m[usual] * 7
