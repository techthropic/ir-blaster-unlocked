# SPDX-License-Identifier: GPL-3.0-or-later
"""Desensambla vm.app por función y resuelve las tablas de saltos. Uso (desde la carpeta que contiene exploracion/): python3 exploracion/xapfunciones.py INICIO FIN ..."""
import sys; sys.path.insert(0,'exploracion'); sys.dont_write_bytecode=True
from xapdis import *
w,c,k=carga('decompilado/vm.app'); L=dis(c)
ini=set([0])|{x[4] for x in L if x[2]=='bsr' and x[3]==0}|{x[0] for x in L if x[2]=='enterl'}
tgt={x[4] for x in L if x[3]==0 and x[2][0]=='b' and x[2] not in('bsr','bc','bc2','brxl')}
def f(a,b):
    out=[]
    for x in L:
        if not(a<=x[0]<b): continue
        t=x[5].replace('0x0000','0').replace('#0x00','#').replace('#0x0','#').replace('0x0','')
        for a_,r_ in(('@0e0','AH'),('@0e1','AL'),('@0e2','X'),('@0e3','Y'),('@0f8','T8')): t=t.replace(a_,r_)
        s=x[2]+' '+t
        if x[2]=='brxl':
            i=L.index(x); n=None; K=None
            for p in L[max(0,i-8):i][::-1]:
                if p[2]=='ld' and p[5].startswith('x, @(') and K is None: K=int(p[5][5:].split(',')[0])
                if p[2]=='cmp' and p[3]==0 and n is None: n=p[4]
            if K is not None and n is not None and n<200:
                nx=x[0]+x[1]; s+=' [tabla %04x: '%K+' '.join('%x>%05x'%(j,nx+k[K-0x7400+j]) for j in range(n))+']'
        if x[0] in ini: out.append('\n== %05x'%x[0])
        lab=('%05x: '%x[0]) if (x[0] in tgt or x[0] in ini) else ''
        out.append(lab+s.strip())
    txt=''; line=''
    for o in out:
        if o.startswith('\n=='):
            if line: txt+=line+'\n'; line=''
            txt+=o+'\n'; continue
        if len(line)+len(o)>170 or (o[:5].isalnum() and o[5:6]==':' and len(line)>120):
            txt+=line+'\n'; line=''
        line+=(' ; ' if line else '')+o
    print(txt+line)
R=[int(x,16) for x in sys.argv[1:]]
for a,b in zip(R[::2],R[1::2]): f(a,b)
