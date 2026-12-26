#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Copia el firmware del Gear4 por DFU. SOLO LECTURA: no implementa DNLOAD ni DETACH.

El chip CSR ya en modo DFU sigue anunciando protocolo 0 y dfu-util 0.11 lo toma por "run-time".
Requiere que ya este en modo DFU (una sola interfaz). Uso: sudo python3 dfu_leer.py SALIDA.bin [segundos]
"""
import ctypes, fcntl, glob, os, struct, sys, time

CONTROL, CLAIM = 0xC0185500, 0x8004550F
UPLOAD, GETSTATUS, CLRSTATUS, GETSTATE, ABORT = 2, 3, 4, 5, 6      # 0=DETACH y 1=DNLOAD: a proposito, no estan
IDLE, UPIDLE, ERROR = 2, 9, 10

def buscar():
    for d in glob.glob("/sys/bus/usb/devices/*"):
        try: v = [open(f"{d}/{x}").read().strip() for x in ("idVendor", "idProduct", "bNumInterfaces", "busnum", "devnum")]
        except OSError: continue
        if v[:2] == ["22a2", "0002"]:
            if v[2] != "1": sys.exit("no esta en modo DFU (tiene %s interfaces)" % v[2])
            return "/dev/bus/usb/%03d/%03d" % (int(v[3]), int(v[4]))
    sys.exit("no aparece 22a2:0002")

fd = os.open(buscar(), os.O_RDWR); fcntl.ioctl(fd, CLAIM, struct.pack("I", 0))

def leer(req, valor, n):
    b = ctypes.create_string_buffer(max(n, 1))
    r = fcntl.ioctl(fd, CONTROL, bytearray(struct.pack("BBHHHIP", 0xA1, req, valor, 0, n, 5000, ctypes.addressof(b))))  # bytearray: devuelve el largo
    return b.raw[:r]
def orden(req): fcntl.ioctl(fd, CONTROL, struct.pack("BBHHHIP", 0x21, req, 0, 0, 0, 5000, 0))

est = leer(GETSTATE, 0, 1)[0]; print("estado inicial", est)
if est == ERROR: orden(CLRSTATUS)
elif est == UPIDLE: orden(ABORT)
if leer(GETSTATE, 0, 1)[0] != IDLE: sys.exit("no quedo en dfuIDLE; no sigo")

t0, tope, tot, n, fin = time.time(), float(sys.argv[2]) if len(sys.argv) > 2 else 90, 0, 0, "tiempo agotado: COPIA INCOMPLETA"
with open(sys.argv[1], "wb") as f:
    while time.time() - t0 < tope:
        try: b = leer(UPLOAD, n & 0xFFFF, 1023)
        except OSError as e:
            fin = f"error en el bloque {n}: {e}"
            try: fin += " | GETSTATUS " + leer(GETSTATUS, 0, 6).hex(" ")
            except OSError: pass
            break
        f.write(b); tot += len(b); n += 1
        if len(b) < 1023: fin = "fin normal (bloque corto)"; break
print(f"{tot} bytes, {n} bloques, {time.time()-t0:.1f} s: {fin}")
st = leer(GETSTATE, 0, 1)[0]
if st == UPIDLE: orden(ABORT)
print("estado final", leer(GETSTATE, 0, 1)[0])
