#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Decodifica lo que devuelve la orden 12 (aprender) del chip UEI. Uso: ir_uei.py ARCHIVO.hex | ir_uei.py --samsung E0E0E01F SALIDA.hex
Archivo: respuesta del chip en hexadecimal, sin el byte de largo: estado, memoria (2), largo, periodo (2), n, n pares marca/espacio, cuenta, indices.
Unidades deducidas de una captura Samsung: periodo en 1/8 us, tiempos en 2 us."""
import sys

def leer(b):
    assert b[0] == 0 and b[3] == len(b) - 4, "estado o largo inesperado"
    f = 8e6 / int.from_bytes(b[4:6], "big"); n = b[6]
    t = [(2 * int.from_bytes(b[i:i+2], "big"), 2 * int.from_bytes(b[i+2:i+4], "big")) for i in range(7, 7 + 4*n, 4)]
    k = 7 + 4*n; idx = [int(c, 16) for c in b[k+1:].hex()][:b[k]]
    return f, t, idx

def samsung(t, idx):
    """32 bits tras una cabecera 4,5/4,5 ms, o None."""
    m, e = t[idx[0]]
    if not (4000 < m < 5000 and 4000 < e < 5000) or len(idx) < 33: return None
    return "%08X" % int("".join("1" if t[i][1] > 1100 else "0" for i in idx[1:33]), 2)

def construir(hz, sec):
    """Al reves de leer(): de (marca, espacio) en us a los bytes de una captura. Hasta 16 pares distintos."""
    pares = list(dict.fromkeys(sec)); assert len(pares) <= 16 and len(sec) < 256
    ix = "".join("%x" % pares.index(p) for p in sec); ix += "0" * (len(ix) % 2); W = lambda v: round(v).to_bytes(2, "big")
    c = W(8e6 / hz) + bytes([len(pares)]) + b"".join(W(m / 2) + W(e / 2) for m, e in pares) + bytes([len(sec)]) + bytes.fromhex(ix)
    return b"\0\0\1" + bytes([len(c)]) + c

def hacer_samsung(codigo):
    """Una trama de Samsung de 32 bits (como E0E0E01F) y su repeticion a los 108 ms."""
    bits = [(560, 1690) if b == "1" else (560, 560) for b in "{:032b}".format(int(codigo, 16))]
    t = [(4500, 4500)] + bits; pausa = 108000 - sum(m + e for m, e in t) - 560
    return construir(38000, (t + [(560, pausa)]) * 2)

if __name__ == "__main__":
    if sys.argv[1] == "--samsung":
        d = hacer_samsung(sys.argv[2]); assert samsung(*leer(d)[1:]) == sys.argv[2].upper(); open(sys.argv[3], "x").write(d.hex() + "\n"); sys.exit()
    f, t, idx = leer(bytes.fromhex(open(sys.argv[1]).read()))
    print("portadora %.1f kHz" % (f / 1000)); [print(i, "%d/%d us" % p) for i, p in enumerate(t)]
    print("indices", "".join("%x" % i for i in idx)); print("Samsung", samsung(t, idx))
