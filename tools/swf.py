import zlib,struct
class BR:
    def __init__(s,b,p=0): s.b=b;s.p=p;s.n=0
    def al(s):
        if s.n: s.p+=1;s.n=0
    def ub(s,c):
        v=0
        for _ in range(c):
            v=v<<1|(s.b[s.p]>>(7-s.n)&1); s.n+=1
            if s.n==8: s.n=0;s.p+=1
        return v
    def sb(s,c):
        v=s.ub(c); return v-(1<<c) if c and v>>(c-1) else v
    def u8(s): s.al(); v=s.b[s.p]; s.p+=1; return v
    def u16(s): s.al(); v=struct.unpack_from('<H',s.b,s.p)[0]; s.p+=2; return v
    def s16(s): s.al(); v=struct.unpack_from('<h',s.b,s.p)[0]; s.p+=2; return v
    def u32(s): s.al(); v=struct.unpack_from('<I',s.b,s.p)[0]; s.p+=4; return v
    def st(s): s.al(); e=s.b.index(0,s.p); v=s.b[s.p:e]; s.p=e+1; return v.decode('latin1')
    def rect(s): s.al(); n=s.ub(5); r=[s.sb(n) for _ in range(4)]; s.al(); return r
    def mat(s):
        s.al(); a=d=1.0;b=c=0.0
        if s.ub(1): n=s.ub(5); a=s.sb(n)/65536; d=s.sb(n)/65536
        if s.ub(1): n=s.ub(5); b=s.sb(n)/65536; c=s.sb(n)/65536
        n=s.ub(5); x=s.sb(n); y=s.sb(n); s.al(); return (a,b,c,d,x,y)
    def cx(s,alpha=True):
        s.al(); ha=s.ub(1); hm=s.ub(1); n=s.ub(4); k=4 if alpha else 3; m=[256]*4; a=[0]*4
        if hm:
            for i in range(k): m[i]=s.sb(n)
        if ha:
            for i in range(k): a[i]=s.sb(n)
        s.al(); return m,a
def tags(b,p,e=None):
    e=e or len(b)
    while p<e:
        h=struct.unpack_from('<H',b,p)[0]; p+=2; c=h>>6; l=h&63
        if l==63: l=struct.unpack_from('<I',b,p)[0]; p+=4
        yield c,p,l; p+=l
        if c==0: return
def load(f):
    d=open(f,'rb').read()
    if d[:3]==b'CWS': d=d[:8]+zlib.decompress(d[8:])
    r=BR(d,8); rc=r.rect(); fps=r.u16()/256; nf=r.u16(); return d,r.p,rc,fps,nf
def filters(r):
    b=r.b
    fl=[]
    for _ in range(r.u8()):
        t=r.u8(); q=r.p
        if t in(0,2): v=(r.u32(),)+(((r.u32()/65536,r.u32()/65536,r.u32()/65536,r.u16()/256) ) if t==0 else (r.u32()/65536,r.u32()/65536,r.u16()/256))+(r.u8(),)
        elif t==1: v=(r.u32()/65536,r.u32()/65536,r.u8())
        elif t==3: v=(r.u32(),r.u32())+tuple(r.u32()/65536 for _ in range(4))+(r.u16()/256,r.u8())
        elif t==6: v=struct.unpack_from('<20f',b,r.p); r.p+=80
        elif t in(4,7): n=r.u8(); r.p+=n*5+16+2+1; v=()
        else: raise Exception(t)
        fl.append((t,v))
    return fl
def place(b,c,p,l,ver):
    r=BR(b,p); o={}
    f=r.u8(); f2=r.u8() if c==70 else 0; o['f']=f; o['depth']=r.u16(); o['move']=f&1
    if f2&8 or (f2&16 and f&2 and False): o['cls']=r.st()
    if f&2:o['id']=r.u16()
    if f&4:o['m']=r.mat()
    if f&8:o['cx']=r.cx()
    if f&16:o['ratio']=r.u16()
    if f&32:o['name']=r.st()
    if f&64:o['clip']=r.u16()
    if f2&1:
        fl=filters(r)
        o['filt']=fl
    if f2&2:o['blend']=r.u8()
    if f2&4:o['cache']=r.u8()
    if f&128:
        r.u16(); w=(lambda:r.u32()) if ver>=6 else (lambda:r.u16()); w(); ca=[]
        while 1:
            e=w()
            if not e:break
            n=r.u32(); k=None
            if e&0x20000: k=r.u8(); n-=1
            ca.append((e,k,r.p,n)); r.p+=n
        o['ca']=ca
    return o
