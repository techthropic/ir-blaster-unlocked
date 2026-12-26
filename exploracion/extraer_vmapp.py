#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Saca vm.app (programa de Gear4) de la copia DFU. Uso: extraer_vmapp.py COPIA.bin SALIDA"""
import struct, sys, zlib
b = open(sys.argv[1], "rb").read()
assert b[:8] == b"CSR-dfu2" and struct.unpack("<I", b[10:14])[0] == len(b), "no es una copia completa"
assert zlib.crc32(b[:-4]) ^ 0xFFFFFFFF == struct.unpack("<I", b[-4:])[0], "CRC malo"
a = b.index(b"iFel\0\0")                       # 'File' con los bytes de cada palabra al reves
pal = lambda i: struct.unpack("<H", b[a + 2*i:a + 2*i + 2])[0]
u32 = lambda i: pal(i) << 16 | pal(i + 1)
off, largo = u32(0x0D), u32(0x0F)              # palabras desde 'File'; largo en bytes
nombre = "".join(chr(pal(0x12 + k)) for k in range(pal(0x11)))
v = b[a + 2*off:a + 2*off + largo]
assert nombre == "vm.app" and v[:8] == struct.pack("<4H", 0x4249, 0x4776, 0x6D41, 0x7070), "formato inesperado"  # BIGvmApp
open(sys.argv[2], "wb").write(v); print(nombre, len(v), "bytes, desde", hex(a + 2*off))
