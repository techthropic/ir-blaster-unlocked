# SPDX-License-Identifier: GPL-3.0-or-later
"""Imprime tramos de vm.app desensamblados. Uso (desde la carpeta que contiene exploracion/): python3 exploracion/xapver.py INICIO FIN [INICIO FIN ...], en hexadecimal."""
import sys; sys.path.insert(0,'exploracion'); sys.dont_write_bytecode=True
from xapdis import *
w,c,k=carga('decompilado/vm.app'); L=dis(c)
def f(a,b): print('== %05x'%a); print(' ; '.join(('%05x '%x[0] if x[0]%8==0 or x[2][0]=='b' else '')+x[2]+' '+x[5].replace('0x0000','0').replace('#0x000','#') for x in L if a<=x[0]<b))
R=[int(x,16) for x in sys.argv[1:]]
for a,b in zip(R[::2],R[1::2]): f(a,b)
