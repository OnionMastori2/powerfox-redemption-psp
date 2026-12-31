# Powerfox 2, 3 and 4 (SWF) -> game.dat, tex.dat, snd.dat and src/gen.h
import sys,os,math,struct,zlib,subprocess,hashlib
from paths import WORK,SRC,FFDEC
sys.setrecursionlimit(20000)
from chars import *; from avm import *; import numpy as np
from collections import defaultdict
from PIL import Image
import imagequant
VIEW=2/3
GAMES=[('pf4',0,False),('pf2',6000,True),('pf3',8000,True)]
class Conv:
    def __init__(s,games,out,hook=None,view=None):
        s.games=games; s.out=out; s.hook=hook; s.st=Strs(); s.cc=Compiler(s.st); s.tex=[]; s.tid={}; s.chars={}; s.exports={}; s.texblob=bytearray(); s.sndblob=bytearray(); s.snds=[]
        s.view=view or {}
        os.makedirs(out,exist_ok=True)
        s.sw={g:Swf(f'{WORK}/swf/{g}.swf') for g,_,_ in games}
    # ---------- scale propagation
    def scales(s,g):
        sw=s.sw[g]; par=defaultdict(list)
        def add(src,tl):
            ids={}
            for o in sw.places(tl):
                if 'id' in o: ids[o['depth']]=o['id']
                i=ids.get(o['depth']); m=o.get('m')
                if i is None: continue
                if not m and 'id' in o: m=(1,0,0,1,0,0)
                if m: par[i].append((src,max(math.hypot(m[0],m[1]),math.hypot(m[2],m[3]))))
        add(0,sw.root)
        for i,(c,q,l) in sw.c.items():
            if c==39: add(i,sw.sub(i))
            if c in(34,7):
                if c==7: continue
                for r in sw.buttons(i)[0]: m=r[3]; par[r[1]].append((i,max(math.hypot(m[0],m[1]),math.hypot(m[2],m[3]))))
        for v in sw.exp.values(): par[v].append((0,1.0))
        memo={0:1.0}
        def sc(i):
            if i in memo: return memo[i]
            memo[i]=0; memo[i]=max([sc(p)*k for p,k in par[i]] or [0]); return memo[i]
        return sc
    # ---------- filters: append flattened wrapper sprites to an augmented swf
    def static(s,sw,i):
        if i not in sw.c: return False
        c=sw.c[i][0]
        if c==39:
            if struct.unpack_from('<H',sw.d,sw.c[i][1]+2)[0]!=1: return False
            return all(s.static(sw,o['id']) and 'ca' not in o and 'clip' not in o for o in sw.places(sw.sub(i)) if 'id' in o)
        return c not in(37,34,7)
    def fullbounds(s,sw,i):
        c=sw.c[i][0]
        if c==39:
            r=None
            for o in sw.places(sw.sub(i)):
                if 'id' not in o or o['id'] not in sw.c: continue
                b=s.fullbounds(sw,o['id']); m=o.get('m',(1,0,0,1,0,0))
                if not b: continue
                xs=[m[0]*x+m[2]*y+m[4] for x in b[:2] for y in b[2:]]; ys=[m[1]*x+m[3]*y+m[5] for x in b[:2] for y in b[2:]]
                b=[min(xs),max(xs),min(ys),max(ys)]; r=b if not r else [min(r[0],b[0]),max(r[1],b[1]),min(r[2],b[2]),max(r[3],b[3])]
            return r
        return sw.bounds(i) if c not in(34,7,14,48,75,10,20,21,35,36,90) else None
    # ---------- raster jobs
    def job(s,g,id,ratio,scale,b,key):
        pad=2/scale*20; x0=b[0]-pad; y0=b[2]-pad; w=int(math.ceil((b[1]-b[0]+2*pad)/20*scale)); h=int(math.ceil((b[3]-b[2]+2*pad)/20*scale))
        s.jobs[g].append((id,ratio,0,scale,x0,y0,w,h)); s.jobkeys[g].append(key)
    def run(s):
        s.jobs=defaultdict(list); s.jobkeys=defaultdict(list); s.fx={}; s.extra=defaultdict(bytearray); s.nextid=defaultdict(lambda:40000); import merge; [merge.prune(s,g) for g in s.sw if g!='pf4']; s.over=merge.overrides(s); s.sc={g:s.scales(g) for g in s.sw}
        s.fonts={}
        for g,off,low in s.games: s.scan(g)
        # morph/shape jobs
        for g,off,low in s.games:
            sw=s.sw[g]
            for i,(c,q,l) in sw.c.items():
                if (g,i) in s.over: continue
                if c in SHAPE or c in(11,33):
                    k=min(s.sc[g](i),1.35)*VIEW*s.view.get(g,1)
                    if k<=0: continue
                    b=sw.bounds(i); big=max(b[1]-b[0],b[3]-b[2])/20*k
                    if big>1400: k*=1400/big
                    if big<2: k*=2/max(big,.1)
                    s.job(g,i,0,k,b,('c',g,i))
                if c in MORPH:
                    k=min(s.sc[g](i),1.35)*VIEW*s.view.get(g,1)
                    rs=sorted(s.ratios.get((g,i),{0})); 
                    if len(rs)>12: rs=[rs[int(j*(len(rs)-1)/11)] for j in range(12)]
                    for r in rs: s.job(g,i,r,k or .1,sw.bounds(i),('m',g,i,r))
        for g in s.sw: s.render(g)
        import art
        for (g,i),v in s.over.items():
            if v:
                fn,b=v; k=max(.2,min(s.sc[g](i) or 1,1.35)*VIEW*s.view.get(g,1)*1.15); a,x,y=art.render(fn,b,k); s.addtex(('c',g,i),a,k,x,y)
        s.build()
    def scan(s,g):
        sw=s.sw[g]; s.ratios=getattr(s,'ratios',{}); s.nonstatic=getattr(s,'nonstatic',set())
        def tl(t):
            ids={}; mats={}
            for o in sw.places(t):
                d=o['depth']
                if 'id' in o: ids[d]=o['id']
                if 'm' in o: mats[d]=o['m']
                i=ids.get(d)
                if i is None: continue
                if sw.c.get(i,(0,))[0] in MORPH: s.ratios.setdefault((g,i),set()).add(o.get('ratio',0))
                if o.get('filt'):
                    s.addfx(g,i,o['filt'],mats.get(d,(1,0,0,1,0,0)))
        s.font_scan(g)
        tl(sw.root)
        for i,(c,q,l) in list(sw.c.items()):
            if c==39: tl(sw.sub(i))
            if c==34:
                for r in sw.buttons(i)[0]:
                    if r[5]: s.addfx(g,r[1],r[5],r[3])
    def hasover(s,sw,g,i):
        if (g,i) in s.over: return True
        return i in sw.c and sw.c[i][0]==39 and any(s.hasover(sw,g,o['id']) for o in sw.places(sw.sub(i)) if 'id' in o)
    def addfx(s,g,i,fl,m):
        sw=s.sw[g]; ms=max((math.hypot(m[0],m[1])+math.hypot(m[2],m[3]))/2,.05); key=(g,i,repr(fl),round(ms,1))
        if key in s.fx: return
        if s.hasover(sw,g,i): s.fx[key]=None; return
        if not s.static(sw,i): s.nonstatic.add((g,i)); s.fx[key]=None; return
        b=s.fullbounds(sw,i)
        if not b: s.fx[key]=None; return
        # wrapper sprite: one frame, PlaceObject3 with scaled filters
        id=s.nextid[g]; s.nextid[g]+=1; f=b''; ext=0
        for t,v in fl:
            if t==0: f+=struct.pack('<BIIIIIHB',0,v[0],int(v[1]/ms*65536),int(v[2]/ms*65536),int(v[3]*65536),int(v[4]/ms*65536)&0xffffffff,0 if 0 else int(v[5]*256),v[6]) if len(v)==7 else b''
            elif t==2: f+=struct.pack('<BIIIHB',2,v[0],int(v[1]/ms*65536),int(v[2]/ms*65536),int(v[3]*256),v[4]); ext=max(ext,v[1]/ms*1.6,v[2]/ms*1.6)
            elif t==1: f+=struct.pack('<BIIB',1,int(v[0]/ms*65536),int(v[1]/ms*65536),v[2]); ext=max(ext,v[0]/ms*1.6,v[1]/ms*1.6)
            elif t==3: f+=struct.pack('<BIIIIIIHB',3,v[0],v[1],int(v[2]/ms*65536),int(v[3]/ms*65536),int(v[4]*65536),int(v[5]/ms*65536)&0xffffffff,int(v[6]*256),v[7]); ext=max(ext,v[2]/ms*1.6)
            elif t==6: f+=struct.pack('<B20f',6,*v)
            if t==0 and len(v)==7: ext=max(ext,(v[1]+v[4])/ms*1.6)
        po=struct.pack('<BBHH',2|4,1,1,i)+b'\0'+bytes([len(fl)])+f
        body=struct.pack('<HH',id,1)+struct.pack('<HI',70<<6|63,len(po))+po+struct.pack('<HH',1<<6,0)
        s.extra[g]+=struct.pack('<HI',39<<6|63,len(body))+body
        e=ext*20; k=max(min(s.sc[g](i),1.35),.05)*VIEW*s.view.get(g,1); b=[b[0]-e,b[1]+e,b[2]-e,b[3]+e]
        s.fx[key]=('x',g,id); s.fxblur=getattr(s,'fxblur',{})
        blur=max([max(v[0],v[1])/ms for t,v in fl if t==1] or [0])
        if blur>12: k*=.5
        s.job(g,id,0,k,b,('x',g,id))
    def font_scan(s,g):
        sw=s.sw[g]; s.edits=getattr(s,'edits',{})
        for i,(c,q,l) in list(sw.c.items()):
            if c!=37: continue
            r=BR(sw.d,q+2); b=r.rect(); f=r.u8(); f2=r.u8(); font=r.u16() if f&1 else 0
            h=r.u16() if f&1 else 0; col=r.u32() if f&4 else 0xff000000
            if f&2: r.u16()
            al=0
            if f2&32: al=r.u8(); r.p+=8
            v=r.st(); t=r.st() if f&128 else ''
            k=max(.5,min(4,s.sc[g](i) or 1)); k=min(k,48/max(h/20,1)); fk=(g,font,h,col,round(k,1)); s.edits[(g,i)]=(b,fk,al,v,t.rstrip('\r'))
            if fk in s.fonts: continue
            adv=s.fontadv(sw,font); gl={}
            for ch,(ad,asc) in adv.items():
                if ch in(32,) or ch>126 and ch!=0xb4: gl[ch]=(ad*h/20,None); continue
                id=s.nextid[g]; s.nextid[g]+=1; w=int(ad*h+h); body=struct.pack('<H',id)+rectb(-40,w,-40,int(h*1.6))+bytes([0x80|0x04|0x01|0x08,0x20|0x10|0x01])+struct.pack('<HHI',font,h,col)+struct.pack('<BHHHh',0,0,0,0,0)+b'\0'+bytes([ch,0])
                s.extra[g]+=struct.pack('<HI',37<<6|63,len(body))+body
                s.job(g,id,0,VIEW*fk[4],[-40,w,-40,int(h*1.6)],('g',g,id)); gl[ch]=(ad*h/20,('g',g,id))
            s.fonts[fk]=gl
    def fontadv(s,sw,i):
        if i not in sw.c: return {}
        c,q,l=sw.c[i]; em=1024*(20 if c==75 else 1); r=BR(sw.d,q+2); fl=r.u8(); r.u8(); n=r.u8(); r.p+=n; ng=r.u16()
        if not ng: return {}
        o0=r.p; wide=fl&8; ot=[(r.u32() if wide else r.u16()) for _ in range(ng)]; ct=r.u32() if wide else r.u16()
        r.p=o0+ct; codes=[(r.u16() if fl&4 or c==75 else r.u8()) for _ in range(ng)]
        if not fl&128: return {k:(.5,1) for k in codes}
        asc=r.s16(); r.s16(); r.s16(); return {k:(r.s16()/em,asc/em) for k in codes}
    def render(s,g):
        J=s.jobs[g]; sw=s.sw[g]; aug=bytearray(sw.d)
        # insert extra tags right before End tag / root placement end
        last=[(c,q,l) for c,q,l in sw.root if c==1][-1][1]-2
        aug=sw.d[:last]+bytes(s.extra[g])+sw.d[last:]; aug=b'FWS'+aug[3:4]+struct.pack('<I',len(aug))+aug[8:]
        jt='\n'.join(' '.join(map(str,j)) for j in J); h=hashlib.md5(b'v2'+aug+jt.encode()).hexdigest(); raw=f'{WORK}/ren_{g}_{h}.raw'
        open(f'{WORK}/aug_{g}.swf','wb').write(aug); open(f'{WORK}/jobs_{g}.txt','w').write(jt)
        if not os.path.exists(raw):
            r=subprocess.run(['java','-Djava.awt.headless=true','-Xmx5g','-cp',f'{WORK}:{FFDEC}/lib/*','Render',f'{WORK}/aug_{g}.swf',f'{WORK}/jobs_{g}.txt',raw],capture_output=True,text=True)
            print(g,'render',len(J),[x for x in r.stderr.split('\n') if 'FAIL' in x][:8])
        f=open(raw,'rb')
        for j,k in zip(J,s.jobkeys[g]):
            id,ra,fr,sc,x0,y0,w,h=j; a=np.frombuffer(f.read(w*h*4),np.uint8).reshape(h,w,4); s.addtex(k,a,sc,x0/20,y0/20)
    def addtex(s,key,a,sc,x0,y0):
        import merge; a=merge.paint(key,a,sc,x0,y0)
        if key==('c','pf4',6): # hairline mask stretched ~1000x by its users: antialiasing would erase it, so keep it exact
            s.tex.append(dict(x=0,y=0,w=.45,h=10,kind=0,col=0xff0000ff)); s.tid[key]=(len(s.tex)-1,1); return
        al=a[:,:,3]
        ys=np.where(al.max(1)>2)[0]; xs=np.where(al.max(0)>2)[0]
        if not len(ys): s.tid[key]=(0,0); return
        ya,yb,xa,xb=ys[0],ys[-1]+1,xs[0],xs[-1]+1; a=a[ya:yb,xa:xb]; x0+=xa/sc; y0+=ya/sc; h,w=a.shape[:2]; first=len(s.tex)
        inner=a[1:-1,1:-1] if h>4 and w>4 else a
        if h>4 and w>4 and (np.ptp(inner.reshape(-1,4),axis=0)==0).all() and inner[0,0,3]>0:
            c=inner[0,0].astype(int); A=c[3]; rgb=[min(255,int(v*255/A)) for v in c[:3]]
            s.tex.append(dict(x=x0,y=y0,w=w/sc,h=h/sc,kind=0,col=rgb[0]|rgb[1]<<8|rgb[2]<<16|int(A)<<24)); s.tid[key]=(first,1); return
        STEP=510
        a=np.pad(a,((1,1),(1,1),(0,0)))
        for ty in range(0,h,STEP):
            for tx in range(0,w,STEP):
                t=a[ty:ty+STEP+2,tx:tx+STEP+2]; tw=min(STEP,w-tx); th=min(STEP,h-ty)
                if t[:,:,3].max()<3: continue
                # include outer AA margin of 1 texel at the outside edges
                l=0 if tx==0 else 1; tp=0 if ty==0 else 1; r=t.shape[1]-(0 if tx+tw>=w else 1); bt=t.shape[0]-(0 if ty+th>=h else 1)
                s.tex.append(s.enc(t,dict(x=x0+(tx+l-1)/sc,y=y0+(ty+tp-1)/sc,w=(r-l)/sc,h=(bt-tp)/sc,u0=l,v0=tp,u1=r,v1=bt)))
        s.tid[key]=(first,len(s.tex)-first)
    def enc(s,t,d):
        h,w=t.shape[:2]; f=t.astype(np.float32); A=f[:,:,3:4]; rgb=np.where(A>0,f[:,:,:3]*255/np.maximum(A,1),0).clip(0,255); st=np.dstack([rgb,A]).astype(np.uint8)
        n=16 if w*h<700 else 256
        ck=hashlib.md5(st.tobytes()+bytes([w&255,h&255,n&255])).digest()
        if ck in s.dedup: d.update(s.dedup[ck]); return d
        u=np.unique(st.reshape(-1,4),axis=0)
        if len(u)<=n:
            pal=u; lut={tuple(c):i for i,c in enumerate(u.tolist())}; ix=np.array([lut[tuple(c)] for c in st.reshape(-1,4).tolist()],np.uint8).reshape(h,w); 
            if len(u)<=16: n=16
        else:
            im,pal=imagequant.quantize_raw_rgba_bytes(st.tobytes(),w,h,dithering_level=.4 if n==256 else .2,max_colors=n); ix=np.frombuffer(im,np.uint8).reshape(h,w); pal=np.array(pal,np.uint8).reshape(-1,4)[:n]
        pal=pal.copy(); e=(st[:,:,3]>10)&(st[:,:,3]<200)
        if e.any(): pal[pal[:,3]<3,:3]=st[e][:,:3].mean(0).astype(np.uint8)
        p=np.zeros((n,4),np.uint8); p[:len(pal)]=pal
        al=32 if n==16 else 16; bw=(w+al-1)//al*al; bh=(h+7)//8*8; pad=np.pad(ix,((0,bh-h),(0,bw-w)),mode='edge')
        if n==16: pad=pad[:,0::2]|pad[:,1::2]<<4
        B=pad.shape[1]; sz=pad.reshape(bh//8,8,B//16,16).swapaxes(1,2).tobytes()
        z=zlib.compress(p.tobytes()+sz,9); r=dict(kind=2 if n==16 else 1,tw=w,th=h,bw=bw,bh=bh,off=len(s.texblob),clen=len(z),raw=len(sz)+n*4); s.texblob+=z; s.dedup[ck]=r; d.update(r); return d
    dedup={}
    # ---------- output
    def build(s):
        ops=[]; P=struct.pack; blob=bytearray(); recs={}; st=s.st
        s.ops=bytearray()
        for g,off,low in s.games:
            sw=s.sw[g]
            for n,i in sw.exp.items():
                if n.startswith('__Pack') or g!='pf4' or 'ewgrounds' in n or n=='ladescreen': continue
                s.exports[st.id(s.cc.name(n,low))]=i+off
            recs[off]=s.sprite(g,off,low,sw.root,sw.nf)  # root (id 0+off)
            for i,(c,q,l) in sw.c.items():
                I=i+off
                if (g,i) in s.over:
                    v=s.over[g,i]
                    if v:
                        a,n=s.tid.get(('c',g,i),(0,0)); b=v[1]; shp=(1,P('<II4f',a,n,*b)); tl=sw.sub(i) if c==39 else []
                        if any(x[0]==15 for x in tl):
                            import merge; k=merge.EXTRA; merge.EXTRA+=1; recs[k]=shp; fo=[len(s.ops)]; s.ops+=P('<BBHHH',1,1,2,1,k)
                            for t15,q15,l15 in tl:
                                if t15==15: s.ops+=sndop(sw.d,q15,off,None)
                                if t15==1: fo.append(len(s.ops))
                            nf=len(fo)-1; recs[I]=(6,P('<II',nf,0)+P(f'<{nf+1}I',*fo))
                        else: recs[I]=shp
                    continue
                if c==39: 
                    recs[I]=s.sprite(g,off,low,sw.sub(i),struct.unpack_from('<H',sw.d,q+2)[0])
                elif c in SHAPE or c in(11,33):
                    a,n=s.tid.get(('c',g,i),(0,0)); b=sw.bounds(i); recs[I]=(1,P('<HH4f',n,0,b[0]/20,b[2]/20,b[1]/20,b[3]/20)[:0]+P('<II4f',a,n,b[0]/20,b[2]/20,b[1]/20,b[3]/20))
                elif c in MORPH:
                    rs=sorted(k[3] for k in s.tid if k[0]=='m' and k[1]==g and k[2]==i); b=sw.bounds(i)
                    recs[I]=(2,P('<I4f',len(rs),b[0]/20,b[2]/20,b[1]/20,b[3]/20)+b''.join(P('<III',r,*s.tid[('m',g,i,r)]) for r in rs))
                elif c==37:
                    b,fk,al,v,t=s.edits[(g,i)]; recs[I]=(3,P('<4fIIII',b[0]/20,b[2]/20,b[1]/20,b[3]/20,list(s.fonts).index(fk),al,st.id(v),st.id(t)))
                elif c==34:
                    rr,ac=sw.buttons(i); o=P('<II',len(rr),len(ac))
                    for f,id,dep,m,cx,fl in rr: o+=P('<IIII6f8h',f,id+off,dep,s.fxof(g,id,fl,m) if fl else 0,m[0],m[1],m[2],m[3],m[4]/20,m[5]/20,*cx[0],*cx[1])
                    for cond,p,n in ac: o+=P('<II',cond,s.cc.block(sw.d,p,n,low))
                    bs=[0]*4
                    for t17,q17,l17 in sw.root:
                        if t17==17 and struct.unpack_from('<H',sw.d,q17)[0]==i:
                            p=q17+2
                            for z in range(4):
                                sid17=struct.unpack_from('<H',sw.d,p)[0]
                                if sid17: bs[z]=sid17+off; p=sndinfo(sw.d,p+2)[5]
                                else: p+=2
                    recs[I]=(4,o+P('<4I',*bs))
                elif c==14: recs[I]=(5,P('<I',s.sound(g,i)))
        if s.hook: s.hook(s,recs)
        print('unknown ops',s.cc.warn,'nonstatic filtered',len(s.nonstatic))
        # font table
        fb=P('<I',len(s.fonts))
        for fk,gl in s.fonts.items():
            t=[(0,0,.0)]*224
            for ch,(ad,k) in gl.items():
                if 32<=ch<256: t[ch-32]=(*(s.tid.get(k,(0,0)) if k else (0,0)),ad)
            fb+=b''.join(P('<IIf',*x) for x in t)
        n=max(recs)+1; table=bytearray(); data=bytearray()
        for i in range(n):
            if i in recs: ty,b=recs[i]; table+=P('<II',ty,len(data)); data+=b; data+=b'\0'*(-len(data)%4)
            else: table+=P('<II',0,0)
        sb=bytearray(); so=[]
        ren={'adolfenergie':'baronenergie','mochi':'svc','MochiServices':'svcA','MochiScores':'svcB'}
        for x in [ren.get(x,x) for x in st.l]: so.append(len(sb)); sb+=x.encode('latin1')+b'\0'
        sb+=b'\0'*(-len(sb)%4)
        tx=b''.join(P('<IIffffHHHHHHHHIII',t['kind'],t.get('col',0),t['x'],t['y'],t['w'],t['h'],t.get('u0',0),t.get('v0',0),t.get('u1',0),t.get('v1',0),t.get('tw',0),t.get('th',0),t.get('bw',0),t.get('bh',0),t.get('off',0),t.get('clen',0),t.get('raw',0)) for t in s.tex)
        sn=b''.join(P('<IIII',*x) for x in s.snds); ex=b''.join(P('<II',*x) for x in sorted(s.exports.items()))
        code=P(f'<{len(s.cc.code)}I',*s.cc.code); secs=[bytes(table),bytes(data),P(f'<{len(so)}I',*so),bytes(sb),tx,sn,ex,code,bytes(s.ops),fb]
        hd=P('<4sI',b'PFR1',len(secs)); o=len(hd)+12*len(secs)
        for x,c in zip(secs,[n,0,len(so),0,len(s.tex),len(s.snds),len(s.exports),len(s.cc.code),0,0]): hd+=P('<III',o,len(x),c); o+=len(x)
        open(f'{s.out}/game.dat','wb').write(hd+b''.join(secs)); open(f'{s.out}/tex.dat','wb').write(s.texblob); open(f'{s.out}/snd.dat','wb').write(s.sndblob)
        open(f'{SRC}/gen.h','w').write(header(st)); print('game.dat',o,'sections',[len(x) for x in secs],'tex',len(s.texblob),'n',len(s.tex),'raw',sum(t.get('raw',0) for t in s.tex),'snd',len(s.sndblob))
    def fxof(s,g,i,fl,m):
        ms=max((math.hypot(m[0],m[1])+math.hypot(m[2],m[3]))/2,.05); k=s.fx.get((g,i,repr(fl),round(ms,1)))
        if not k: return 0
        a,n=s.tid.get(k,(0,0)); return (a<<6|min(n,63)) if n else 0
    def sprite(s,g,off,low,tl,nf):
        sw=s.sw[g]; P=struct.pack; st=s.st; frames=[]; labels=[]; cur=len(s.ops); fr=0; ids={}; mats={}; frames.append(cur); stream=None
        blocks=[(c,q,l) for c,q,l in tl if c==19]; sid=None
        if blocks:
            hd=[x for x in tl if x[0] in(18,45)][0]; sid=s.stream(g,hd,blocks,sw)
        for c,q,l in tl:
            if c==1:
                fr+=1; frames.append(len(s.ops))
            elif c in(26,70):
                o=place(sw.d,c,q,l,sw.ver); d=o['depth']; f=0; w=b''
                if 'id' in o: ids[d]=o['id']
                if 'm' in o: mats[d]=o['m']
                i=ids.get(d)
                if 'id' in o: f|=1
                if o['move']: f|=2
                if 'name' in o: f|=4; w+=P('<I',st.id(s.cc.name(o['name'],low)))
                if 'm' in o:
                    m=o['m']; f|=8; w+=P('<2f',m[4]/20,m[5]/20)
                    if m[:4]!=(1.0,0.0,0.0,1.0): f|=16; w+=P('<4f',*m[:4])
                if 'cx' in o: f|=32; w+=P('<8h',*o['cx'][0],*o['cx'][1])
                x=0; ex=b''
                if 'ratio' in o: x|=1; ex+=P('<I',o['ratio'])
                if 'clip' in o: x|=2; ex+=P('<I',o['clip'])
                if 'filt' in o: x|=4; ex+=P('<I',s.fxof(g,i,o['filt'],mats.get(d,(1,0,0,1,0,0))) if i is not None and o['filt'] else 0)
                if 'ca' in o:
                    x|=8; ex+=P('<I',len(o['ca']))+b''.join(P('<II',e|(k or 0)<<24,s.cc.block(sw.d,p,n,low)) for e,k,p,n in o['ca'])
                if x: f|=64; w+=P('<I',x)+ex
                s.ops+=P('<BBHHH',1,f,(len(w)+8)//4,d,o['id']+off if 'id' in o else 0)+w
            elif c==28: s.ops+=P('<BBHHH',2,0,2,struct.unpack_from('<H',sw.d,q)[0],0)
            elif c==5: s.ops+=P('<BBHHH',2,0,2,struct.unpack_from('<H',sw.d,q+2)[0],0)
            elif c==12:
                if g=='pf4' and s.skipact(sw,q,l): continue
                s.ops+=P('<BBHI',3,0,2,s.cc.block(sw.d,q,l,low))
            elif c==15:
                s.ops+=sndop(sw.d,q,off,(g,struct.unpack_from('<H',sw.d,q)[0]))
            elif c==19 and sid is not None:
                if (c,q,l)==blocks[0]: s.ops+=P('<BBHHHI',5,0,3,sid,0,1)
            elif c==43: labels.append((st.id(s.cc.name(sw.d[q:sw.d.index(0,q)].decode('latin1'),low)),fr))
        while len(frames)<nf+1: frames.append(len(s.ops))
        return (6,P('<II',nf,len(labels))+P(f'<{nf+1}I',*frames[:nf+1])+b''.join(P('<II',*x) for x in labels))
    def skipact(s,sw,q,l):
        b=sw.d[q:q+l]; return b'sitelock' in b
    # ---------- audio (IMA ADPCM mono 22050, blocks of 256 bytes: s16 pred, u8 idx, u8 0, 252*2 samples)
    def adpcm(s,key,cmd,inp,trim=None):
        cf=f'{WORK}/snd_{hashlib.md5(inp+repr(cmd).encode()).hexdigest()}.pcm'
        if not os.path.exists(cf):
            r=subprocess.run(['ffmpeg','-v','error','-y',*cmd,'-i','pipe:0','-ac','1','-ar','22050','-f','s16le',cf],input=inp,capture_output=True)
            if r.returncode or not os.path.exists(cf): print('snd fail',key,r.stderr[-200:]); open(cf,'wb').write(b'')
        pcm=np.frombuffer(open(cf,'rb').read(),np.int16)
        if trim: sk,cnt,rate=trim; a=max(0,int(sk*22050/rate)); pcm=pcm[a:a+int(cnt*22050/rate+.5)]
        from ima import enc
        o=len(s.sndblob); e=enc(pcm); s.sndblob+=e; s.snds.append((o,len(e),len(pcm),0)); return len(s.snds)-1
    def sound(s,g,i):
        import glob,merge
        if (g,i) in merge.MUTE: s.snds.append((len(s.sndblob),0,0,0)); return len(s.snds)-1
        c,q,l=s.sw[g].c[i]; d=s.sw[g].d
        if d[q+2]>>4==2: return s.adpcm((g,i),['-f','mp3'],d[q+9:q+l],(struct.unpack_from('<h',d,q+7)[0],struct.unpack_from('<I',d,q+3)[0],(5512,11025,22050,44100)[d[q+2]>>2&3]))
        fs=[f for f in glob.glob(f'{WORK}/out/{g}/sounds/{i}.*')+glob.glob(f'{WORK}/out/{g}/sounds/{i}_*')]
        if not fs: print('no sound',g,i); return 0
        return s.adpcm((g,i),[],open(fs[0],'rb').read())
    def stream(s,g,hd,blocks,sw):
        f=sw.d[hd[1]+1]
        if f>>4==2: d=b''.join(sw.d[q+4:q+l] for c,q,l in blocks); return s.adpcm((g,'st'),['-f','mp3'],d)
        print('stream codec',f>>4); return s.adpcm((g,'st'),['-f','mp3'],b'')
def sndinfo(d,q):
    r=BR(d,q); f=r.u8(); a=r.u32() if f&1 else 0; b=r.u32() if f&2 else 0; lo=r.u16() if f&4 else 1; env=[]
    if f&8: env=[(r.u32(),r.u16(),r.u16()) for _ in range(r.u8())]
    return f,a//2,b//2,max(lo,1),env,r.p
def sndop(d,q,off,key):
    f,a,b,lo,env,_=sndinfo(d,q+2); i=struct.unpack_from('<H',d,q)[0]
    return struct.pack('<BBHHHIIII',4,f,6+len(env)*2,i+off,0,lo,a,b,len(env))+b''.join(struct.pack('<IHH',*e) for e in env)
def rectb(a,b,c,d):
    n=max(int(abs(v)).bit_length() for v in(a,b,c,d))+1; v=n; bits=5
    for x in(a,b,c,d): v=v<<n|(int(x)&((1<<n)-1)); bits+=n
    p=-bits%8; return (v<<p).to_bytes((bits+p)//8,'big')
if __name__=='__main__':
    import merge; c=Conv(GAMES,f'{WORK}/data',merge.hook,{'pf2':1.25,'pf3':1.25}); c.run()
