#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Desensambla vm.app (CSR BlueLab, 'BIGvmApp'). Codificacion XAP2 segun github.com/SamL98/xap2 (xap2.slaspec, Apache 2.0).
Uso: xapdis.py vm.app > vm.lst   |  como modulo: carga(ruta), dis(codigo)"""
import struct, sys
R4 = ["ah", "al", "x", "y"]
LD = {5: "flags", 6: "xl", 7: "y", 0xE: "xh"}; ST = {1: "flags", 2: "xl", 3: "y", 0xA: "xh"}
OPS = {1: "ld", 2: "st", 3: "add", 4: "addc", 5: "sub", 6: "subc", 7: "nadd", 8: "cmp", 0xB: "or", 0xC: "and", 0xD: "xor"}

def carga(ruta):
    b = open(ruta, "rb").read(); w = struct.unpack("<%dH" % (len(b)//2), b)
    hdr, cod, con = w[4], w[5] << 16 | w[6], w[7]      # palabras: cabecera, codigo, constantes
    assert w[:4] == (0x4249, 0x4776, 0x6D41, 0x7070) and hdr + cod + con == len(w)
    return w, w[hdr:hdr+cod], w[hdr+cod:]

def dis(c, base=0):
    """[(dir, largo, mnem, modo, valor, texto)]; los prefijos se funden con su instruccion."""
    out, i = [], 0
    while i < len(c):
        ini, ext, uns = i, 0, False
        while i < len(c) - 1 and c[i] & 0xFF == 0 and c[i] != 0:
            ext = ((ext << 8) + (c[i] >> 8) - (0x100 if c[i] & 0x8000 else 0)); i += 1
        if i > ini and c[i] == 0: pass
        x = c[i]; op, reg, m, lo = x >> 4 & 15, x >> 2 & 3, x & 3, x & 15
        s = (x >> 8) - (0x100 if x & 0x8000 else 0)
        v, sv = (ext << 8) + s & 0xFFFF, (ext << 8) + s
        opnd = ["#0x%04x" % v, "@0x%04x" % ((ext << 8) + (x >> 8) & 0xFFFF), "@(%d,x)" % sv, "@(%d,y)" % sv][m]
        if m == 1: v = (ext << 8) + (x >> 8) & 0xFFFF
        rel = (i + sv + base) & 0xFFFFFF
        salto = ["0x%05x" % rel, "@0x%04x" % v, "x+%d" % sv, "@(%d,y)" % sv][m]
        mn, t, val = None, "", v
        if x == 0: mn = "nop"
        elif op == 0:
            if x == 0x0009: mn = "unsigned"
            elif lo == 9: mn = {0xFF: "bc", 0xFD: "bc2", 0xFE: "brxl"}.get(x >> 8, "trap_%02x" % (x >> 8))
            elif lo in LD: mn = "ld"; t = LD[lo] + ", " + (["#0x%04x" % v, "@0x%04x" % v, "@(%d,x)" % sv, "@(%d,y)" % sv][m])
            elif lo in ST: mn = "st"; t = ST[lo] + ", " + opnd
            elif lo == 0xB: mn, t, val = "enterl", str(sv), sv
            elif lo == 0xF: mn, t, val = "leavel", str(sv), sv
            elif lo == 0xD: mn = "rti"
            else: mn = {4: "brk", 8: "sleep", 0xC: "sif"}.get(lo, "?") + "_%02x" % (x >> 8)
            if lo in (5, 6, 7, 0xE, 1, 2, 3, 0xA) and False: pass
        elif op == 2 and m == 0: mn, t, val = ["bgt", "bge", "ble", "bcz"][reg], salto, rel
        elif op == 9: 
            mn = ["mult", "div", "tst", "bsr"][reg]; t = salto if reg == 3 else opnd
            if reg == 3 and m == 0: val = rel
        elif op == 10: mn, t = ["asl", "asr", "asr2", "?a3"][reg], opnd
        elif x == 0x00E2: mn = "rts"
        elif op == 14: mn, t = ["bra", "blt", "bpl", "bmi"][reg], salto; val = rel if m == 0 else v
        elif op == 15: mn, t = ["bne", "beq", "bcc", "bcs"][reg], salto; val = rel if m == 0 else v
        else: mn, t = OPS[op], R4[reg] + ", " + opnd
        out.append((ini + base, i - ini + 1, mn, m, val, t)); i += 1
    return out

if __name__ == "__main__":
    w, cod, con = carga(sys.argv[1])
    for d, n, mn, m, v, t in dis(cod):
        print("%05x  %-20s %-7s %s" % (d, " ".join("%04x" % z for z in cod[d:d+n]), mn, t))
