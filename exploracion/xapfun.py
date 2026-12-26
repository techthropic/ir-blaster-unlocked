#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Mapa de funciones de vm.app: llamadas, traps y constantes. Uso: xapfun.py vm.app"""
import sys, collections; sys.dont_write_bytecode = True
from xapdis import carga, dis
K = 0x7400                                      # direccion donde el arranque ve las constantes
w, c, k = carga(sys.argv[1]); d = dis(c)
ini = sorted({0} | {v for _, _, m, md, v, _ in d if m == "bsr" and md == 0} | {a for a, _, m, *_ in d if m == "enterl"})
def cad(a):
    s = ""
    while 0 <= a - K < len(k) and 32 <= k[a-K] < 127: s += chr(k[a-K]); a += 1
    return s
F = collections.OrderedDict(); j = 0
for a, n, m, md, v, t in d:
    while j + 1 < len(ini) and a >= ini[j+1]: j += 1
    F.setdefault(ini[j], []).append((a, n, m, md, v, t))
envol = {f: x[0][2] for f, x in F.items() if x[0][2].startswith("trap") and len(x) > 1 and x[1][2] == "rts"}
quien = collections.defaultdict(set)
for f, x in F.items():
    for i in x:
        if i[2] == "bsr" and i[3] == 0: quien[i[4]].add(f)
if __name__ == "__main__":
    for f, x in F.items():
        lla = [envol.get(i[4], "%05x" % i[4]) for i in x if i[2] == "bsr" and i[3] == 0] 
        tr = [i[2] for i in x if i[2].startswith("trap")]
        cs = [("%04x" % i[4]) + (":" + cad(i[4]) if len(cad(i[4])) > 2 else "") for i in x if i[3] == 0 and i[2] in ("ld", "add") and K <= i[4] < K + len(k)]
        ult = x[-1]; print("%05x %4d  <-%-3d %s%s%s" % (f, ult[0] + ult[1] - f, len(quien[f]), ("T[" + " ".join(tr) + "] ").replace("trap_", "") if tr else "", ("L[" + " ".join(lla) + "] ").replace("trap_", "t") if lla else "", "K[" + " ".join(cs) + "]" if cs else ""))
