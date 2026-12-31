# SWF character table: shapes, sprites, buttons, bounds
from swf import *
SHAPE={2,22,32,83}; MORPH={46,84}
class Swf:
    def __init__(s,f):
        s.d,s.p,s.rc,s.fps,s.nf=load(f); s.ver=s.d[3]; s.c={}; s.exp={}; s.root=[]; s.init=[]
        for c,q,l in tags(s.d,s.p):
            if c in SHAPE or c in MORPH or c in(11,33,37,20,36,21,35,90,34,14,10,48,75,39,7):
                i=struct.unpack_from('<H',s.d,q)[0]; s.c[i]=(c,q,l)
            if c==56:
                r=BR(s.d,q)
                for _ in range(r.u16()): i=r.u16(); s.exp[r.st()]=i
            s.root.append((c,q,l))
    def sub(s,i): 
        c,q,l=s.c[i]; return list(tags(s.d,q+4,q+l))
    def places(s,tl):
        for c,q,l in tl:
            if c in(26,70): yield place(s.d,c,q,l,s.ver)
    def bounds(s,i):
        c,q,l=s.c[i]; r=BR(s.d,q+2)
        if c==46 or c==84: a=r.rect(); b=r.rect(); return [min(a[0],b[0]),max(a[1],b[1]),min(a[2],b[2]),max(a[3],b[3])]
        return r.rect()
    def buttons(s,i):
        c,q,l=s.c[i]; r=BR(s.d,q+2); r.u8(); ao=r.p; off=r.u16(); recs=[]
        while 1:
            f=r.u8()
            if not f:break
            id=r.u16(); dep=r.u16(); m=r.mat(); cx=r.cx()
            fl=filters(r) if f&16 else []
            if f&32: r.u8()
            recs.append((f&15,id,dep,m,cx,fl))
            r.al()
        acts=[]
        if off:
            p=ao+off
            while 1:
                sz,cond=struct.unpack_from('<HH',s.d,p); acts.append((cond,p+4,(sz-4) if sz else q+l-p-4))
                if not sz:break
                p+=sz
        return recs,acts
