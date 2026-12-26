# SPDX-License-Identifier: GPL-3.0-or-later
"""Quién lee y escribe cada variable de vm.app. Uso (desde la carpeta que contiene exploracion/): python3 exploracion/xapvariables.py"""
import sys; sys.path.insert(0,'exploracion'); sys.dont_write_bytecode=True
from xapdis import *
w,c,k=carga('decompilado/vm.app'); L=dis(c)
import collections
R=collections.defaultdict(list)
for i,x in enumerate(L):
    if x[3]==1 and x[2] in('ld','st','add','sub','cmp','or','and','xor','tst','addc','subc','mult','div','nadd'):
        R[x[4]].append((x[0],x[2],x[5], L[i+1][2]+' '+L[i+1][5] if x[2]=='ld' else ''))
    if x[3]==0 and x[2] in('ld','add') and 0x400<=x[4]<0x480:
        R[x[4]].append((x[0],'&'+x[2],x[5],''))
for a in sorted(R):
    if (len(sys.argv)>1 and a in [int(z,16) for z in sys.argv[1:]]) or (len(sys.argv)==1 and 0x400<=a<0x500):
        print('%04x:'%a,' | '.join('%05x %s %s%s'%(p,m,t.split(',')[0], (' ['+n+']') if n and ('and' in n or 'asr' in n or 'or ' in n) else '') for p,m,t,n in R[a]))
