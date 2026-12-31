# Builds the Redemption extras: old-game stages as self-contained clips
import struct
from chars import *
from paths import WORK
P=struct.pack
OFF={'pf2':6000,'pf3':8000}
# game, root frame, objects to keep (names, or ids for unnamed)
ARENAS={
 'arena1':('pf2',4,[98,101,110,'mountain','kakteen','kaktus','pferd','stern','stern2']),
 'arena2':('pf2',31,[98,511,519,'mountain','kakteen','kaktus','soldier','hannibal','steuerung','rechts','links','hannitod','pfeil']),
 'arena3':('pf3',7,[353,'palms','kakteen','huette',375,966,'platform9','frosch','bubbles','frogattak','schrumpf','kaktus']),
 'arena4':('pf3',52,[1153,'kakteen','huette',1157,1159,1322,'platform9','fuhrer','lenkung','schusssteuerung','fuhrerschuss','fuhrerschussrechts','kaktus','schrumpf']),
 'arena5':('pf3',98,[1734,'kakteen','huette',1741,1743,1747,1788,'platform9','bonzai','bonzailinks','bonzailinks2','bonzaimitte','bonzaimitte2','bonzairechts','bonzairechts2','schrumpf','kaktus']),
 'vs1':('pf2',3,None),'vs2':('pf2',30,None),'vs3':('pf3',6,None),'vs4':('pf3',50,None),'vs5':('pf3',97,None),
 'travel3':('pf3',5,None),'travel4':('pf3',48,None),'travel5':('pf3',96,None),
}
import art, numpy as np
EXTRA=12200
MUSIC={'music1':('pf2',386),'music2':('pf2',679),'music3':('pf3',48),'music4':('pf3',1620),'music5':('pf3',2487),'musictravel':('pf3',172),'musicvs':('pf4',349)}
MUTE={('pf4',320),('pf3',1214),('pf3',1235),('pf3',1247)}
HEADS_OPEN={1215,1217,1219,1221,1224,1226,1228,1230,1232,1236,1238,1240,1242,1244,1248,1250,1252,1254}
HEADS=[1211,1213]+list(range(1215,1235))+list(range(1236,1247))+list(range(1248,1256))
def shared(sw,x,O):
    '''is this piece also used by something we keep?'''
    if not hasattr(sw,'usedby'):
        u=sw.usedby={}
        for i,(t,q,l) in sw.c.items():
            ks=[o['id'] for o in sw.places(sw.sub(i)) if 'id' in o] if t==39 else [r[1] for r in sw.buttons(i)[0]] if t==34 else []
            for k in ks: u.setdefault(k,set()).add(i)
        for o in sw.places(sw.root):
            if 'id' in o: u.setdefault(o['id'],set()).add(0)
    def dead(i,d=0): return i in MASCOT or (d<8 and i!=0 and i in sw.usedby and all(dead(p,d+1) for p in sw.usedby[i]))
    keep=[p for p in sw.usedby.get(x,()) if not dead(p)]
    if keep: print('  kept shared piece',x,'used by',len(keep),'clips:',sorted(keep)[:14])
    return bool(keep)
MASCOT={43}
# char -> (draw function, bounds): replaces the whole character
def overrides(c):
    T=lambda parts,x,y,s,**k:(lambda cr:art.rich(cr,parts,x,y,s,**k)); sw=c.sw['pf4']; O={}
    for i in art.BARS: b=sw.bounds(i); O['pf4',i]=(art.bars(i),[0,0,b[1]/20,b[3]/20])
    O['pf4',1750]=(lambda cr:art.bubble(cr,'tri',157,109),[0,0,157,109]); O['pf4',1800]=(lambda cr:art.bubble(cr,'o',94,109),[0,0,94,109])
    for i,k in((4208,'left'),(4211,'right'),(4212,'x'),(4214,'sq'),(4217,'o')): O['pf4',i]=(art.cap(k),[-82,-50,-2,22])
    def veh(cr):
        cr.move_to(-72,28); cr.line_to(-58,52); cr.line_to(-44,28); cr.close_path(); cr.set_source_rgb(1,1,1); cr.fill(); art.rr(cr,-105,-60,94,92,20); cr.set_source_rgb(1,1,1); cr.fill(); art.btn(cr,'r',-58,-14,32)
    O['pf4',2632]=(veh,[-106,-61,-10,54]); O['pf4',2633]=None; O['pf4',368]=None
    O['pf4',367]=(lambda cr:(art.rr(cr,-188,-45,206,63,20),cr.set_source_rgb(.09,.06,.2),cr.fill(),art.btn(cr,'tri',-150,-13,26),art.text(cr,'CONTINUE',-114,-3,23,al=0)),[-190,-47,20,20])
    O['pf4',3713]=(lambda cr:[(cr.arc(15,15.5+35*i,7,0,7),cr.set_source_rgb(.25,.25,.4),cr.fill()) for i in range(5)],[-2,-2,32,173])
    for i in range(3714,3719): O['pf4',i]=(lambda cr:art.btn(cr,'x',8,18,24),[-18,-8,34,44])
    O['pf4',3711]=(T(['X TO CHOOSE!'],62,21,16),[-10,0,140,30])
    O['pf4',5281]=(T(['Hold ','@sq',' to attack!!!'],247,29,29,col=(1,.8,.1),ol=3),[0,0,494,40])
    O['pf4',4185]=(T(['@dpad',' to run,'],2,20,17,al=0),[0,2,152,48])
    O['pf4',4185]=(lambda cr:(art.rich(cr,['@dpad',' to run,'],2,20,17,al=0),art.rich(cr,['@x',' to jump!'],2,43,17,al=0)),[0,2,155,50])
    O['pf4',4186]=(lambda cr:(art.rich(cr,['Hold ','@o'],2,20,17,al=0),art.text(cr,'to jackhammer!',2,43,17,al=0)),[0,2,166,50])
    O['pf4',4187]=(T(['Use ','@sq',' to attack!'],1,19,17,al=0),[0,2,156,26])
    O['pf4',263]=(lambda cr:art.logo(cr,322,-30,.8),[60,-40,590,140])
    for i,cw,ch,bg,fg,bm in((4836,250,190,(.553,.494,.624),(.40,.24,.50),True),(381,190,95,None,(.0,.0,.62),False)):
        b=[v/20 for v in c.fullbounds(sw,i)]; b=[b[0],b[2],b[1],b[3]]; O['pf4',i]=(art.wall(b,cw,ch,bg,fg,bm),b)
    O['pf4',4838]=(lambda cr:(cr.rectangle(-352,-247,306,256),cr.set_source_rgb(0,0,0),cr.fill(),cr.rectangle(-347,-242,296,246),cr.set_source_rgb(.09,.06,.2),cr.fill(),art.logo(cr,-199,-165,.44)),[-353,-248,-45,10])
    O['pf4',3848]=(lambda cr:(cr.rectangle(-348,-244,302,252),cr.set_source_rgb(.09,.06,.2),cr.fill(),art.logo(cr,-197,-165,.44)),[-349,-245,-45,9])
    for i in(3856,3867,3869,3927,3943): O['pf4',i]=None
    og=dict(col=(1,.62,.05),ol=3,olc=(.35,.15,0))
    O['pf4',3926]=(T(['GOOD FIGHT, FOX!'],150,31,27,**og),[-12,0,315,42]); O['pf4',3942]=(T(['GOOD FIGHT, FOX!'],195,37,27,**og),[0,4,395,50]); O['pf4',3948]=(T(['CHECK YOUR STATS!'],195,27,26,**og),[0,-4,395,40])
    bub=lambda cr:(art.text(cr,'Don\'t give up!',82,24,16,(.1,.1,.2)),art.text(cr,'Pick a difficulty',82,44,14,(.1,.1,.2)),art.text(cr,'to fight again.',82,62,14,(.1,.1,.2)))
    O['pf4',3935]=(bub,[8,2,156,70]); O['pf4',3946]=(bub,[8,2,156,70])
    O['pf4',3755]=(lambda cr:(art.rr(cr,49,-247,302,252,16),cr.set_source_rgb(.09,.06,.2),cr.fill(),art.logo(cr,200,-190,.44),art.text(cr,'PSP version',200,-62,17,(1,.8,.2)),art.text(cr,'Powerfox 2, 3 and 4 in one',200,-36,14)),[49,-247,351,5]); O['pf4',3771]=(T(['Music by'],186,28,30,col=(1,.65,.1)),[0,-4,391,40])
    for i in(4127,4269): O['pf4',i]=(art.controls,[0,0,300,250])
    # third-party portal branding: gone
    for i in(43,74,313,3766,3865,3940,4684,4686,3763,3864,4685,301,299,300): O['pf4',i]=None
    for f,o,d,m,cx,fl in sw.buttons(43)[0]:
        st=[o]
        while st:
            x=st.pop()
            if sw.c[x][0]==39: st+=[p['id'] for p in sw.places(sw.sub(x)) if 'id' in p]
            elif not shared(sw,x,O): O['pf4',x]=None
    # original bug: EASY on the stats screen selected Hard
    q,l=sw.c[4671][1:]; k=sw.d.rindex(b'\x07\x03\0\0\0',q,q+l); sw.d=sw.d[:k+1]+b'\x01'+sw.d[k+2:]
    # Baron Boom
    for i in HEADS: O['pf3',i]=((lambda cr:art.head(cr,True)) if i in HEADS_OPEN else (lambda cr:art.head(cr,False)),[-285,-290,-60,-60])
    O['pf3',1212]=(art.body,[-270,-100,-30,190]); O['pf3',1208]=(art.shake,[-10,-10,260,180]); O['pf3',1266]=(art.gunarm,[-4,-4,290,140]); O['pf3',1268]=(art.flag,[-1,-4,41,53]); O['pf3',1278]=(art.bazarm,[-4,0,300,160]); O['pf3',1150]=(art.card,[19,13,317,403])
    return O
OVER={5051:['sq'],5059:['sq'],5070:['sq'],5043:['o'],5290:['sq'],5292:['sq'],4777:['left','right'],4779:['left','right']}
def paint(key,a,sc,x0,y0):
    '''cover keyboard caps inside bigger drawings with PSP buttons'''
    if key[0]!='c' or key[1]!='pf4' or key[2] not in OVER: return a
    from scipy import ndimage as nd
    m=np.zeros(a.shape[:2],bool)
    for k in((208,208,208),(178,178,174),(177,177,173),(220,221,222),(219,219,219)): m|=(np.abs(a[:,:,:3].astype(int)-k).max(2)<=2)&(a[:,:,3]>250)
    m=nd.binary_closing(m,iterations=3); L,n=nd.label(m); ks=OVER[key[2]]; bx=sorted(nd.find_objects(L),key=lambda s:-(s[0].stop-s[0].start)*(s[1].stop-s[1].start))[:len(ks)]; bx.sort(key=lambda s:s[1].start)
    def f(cr):
        for s,k in zip(bx,ks):
            X0,X1,Y0,Y1=[v/sc for v in(s[1].start,s[1].stop,s[0].start,s[0].stop)]; X0+=x0;X1+=x0;Y0+=y0;Y1+=y0; w=max(X1-X0,Y1-Y0)+7; cx=(X0+X1)/2; cy=(Y0+Y1)/2
            art.rr(cr,cx-w/2,cy-w/2,w,w,w*.2); cr.set_source_rgb(*((.85,.1,.1) if key[2] in(4777,4779) else (1,1,1))); cr.fill(); art.btn(cr,k,cx,cy,w*.47)
    return art.overlay(a,sc,x0,y0,f)
PORT=[None,('pf2/4',(1660+97,610+12,1660+97+182,610+12+187)),('pf2/31',(1500+127,100+100,1500+127+170,100+100+176)),('pf3/7',(1800+28,600+35,1800+28+210,600+35+225)),None,('pf3/98',(1790+33,620+45,1790+33+175,620+45+181))]
def prune(c,g):
    '''ids reachable from the stages we keep'''
    sw=c.sw[g]; s=set(); st=[]
    for name,(G,F,keep) in ARENAS.items():
        if G!=g: continue
        fr=1; dl={}
        for t,q,l in sw.root:
            if t==1:
                if fr==F: break
                fr+=1
            elif t in(26,70):
                o=place(sw.d,t,q,l,sw.ver)
                if 'id' in o: dl[o['depth']]=o
            elif t==28: dl.pop(struct.unpack_from('<H',sw.d,q)[0],None)
        for o in dl.values():
            n=o.get('name','').lower()
            if keep is None or n in keep or o['id'] in keep: st.append(o['id'])
    st+=[i for G,i in MUSIC.values() if G==g]
    while st:
        i=st.pop()
        if i in s or i not in sw.c: continue
        s.add(i); t=sw.c[i][0]
        if t==39:
            for t2,q,l in sw.sub(i):
                if t2 in(26,70):
                    o=place(sw.d,t2,q,l,sw.ver)
                    if 'id' in o: st.append(o['id'])
                if t2==15: st.append(struct.unpack_from('<H',sw.d,q)[0])
        if t==34: st+=[r[1] for r in sw.buttons(i)[0]]
        if t==37: 
            r=BR(sw.d,sw.c[i][1]+2); r.rect(); f=r.u8(); r.u8(); st.append(r.u16())
    for i in list(sw.c):
        if i not in s: del sw.c[i]
def hook(c,recs):
    for k,(g,i) in MUSIC.items(): c.exports[c.st.id(k)]=i+OFF.get(g,0)
    st=c.st; nid=12000
    for name,(g,F,keep) in ARENAS.items():
        sw=c.sw[g]; off=OFF[g]; fr=1; dl={}; acts=[]; bg=[]
        for t,q,l in sw.root:
            if t==1:
                if fr==F: break
                fr+=1
            elif t in(26,70):
                o=place(sw.d,t,q,l,sw.ver); d=o['depth']
                if 'id' in o:
                    if o['move'] and d in dl: x=dict(dl[d]); x.update(o); dl[d]=x
                    else: dl[d]=dict(o)
                elif d in dl:
                    for k in('m','cx','ratio'):
                        if k in o: dl[d][k]=o[k]
            elif t==28: dl.pop(struct.unpack_from('<H',sw.d,q)[0],None)
            elif t==12 and fr==F: acts.append((q,l))
        a=len(c.ops); snames=[]
        for d in sorted(dl):
            o=dl[d]; n=c.cc.name(o.get('name',''),True)
            if keep is not None and n not in keep and o['id'] not in keep: continue
            snames.append(n or o['id'])
            f=1; w=b''
            if n: f|=4; w+=P('<I',st.id(n))
            m=o.get('m',(1,0,0,1,0,0)); f|=8|16; w+=P('<6f',m[4]/20,m[5]/20,*m[:4])
            if 'cx' in o: f|=32; w+=P('<8h',*o['cx'][0],*o['cx'][1])
            x=0; ex=b''
            if 'ratio' in o: x|=1; ex+=P('<I',o['ratio'])
            if 'clip' in o: x|=2; ex+=P('<I',o['clip'])
            if 'ca' in o: x|=8; ex+=P('<I',len(o['ca']))+b''.join(P('<II',e|(k or 0)<<24,c.cc.block(sw.d,p,n_,True)) for e,k,p,n_ in o['ca'])
            if x: f|=64; w+=P('<I',x)+ex
            c.ops+=P('<BBHHH',1,f,(len(w)+8)//4,d,o['id']+off)+w
        if keep is not None:
            for q,l in acts: c.ops+=P('<BBHI',3,0,2,c.cc.block(sw.d,q,l,True))
        b=len(c.ops); recs[nid]=(6,P('<IIII',1,0,a,b)); c.exports[st.id(name)]=nid; nid+=1
        miss=[k for k in (keep or []) if k not in snames and k not in [o['id'] for o in dl.values()]]
        if miss: print(name,'missing',miss)
    # boss portraits, ids 12100+stage
    for i in range(1,6):
        f=art.portrait_baron if i==4 else art.portrait(WORK+'/big/'+PORT[i][0]+'.png',PORT[i][1]); a,x,y=art.render(f,[0,0,55,57],1.0); c.addtex(('p',i),a,1.0,x,y); t,n=c.tid['p',i]; recs[12100+i]=(1,P('<II4f',t,n,0,0,55,57))
    a,x,y=art.render(lambda cr:(art.rr(cr,0,0,300,120,18),cr.set_source_rgba(.09,.06,.2,.92),cr.fill(),art.text(cr,'PAUSED',150,46,34,(1,.8,.2)),art.text(cr,'START  resume',150,76,17),art.text(cr,'SELECT  quit to title',150,102,17)),[0,0,300,120],1.0); c.addtex(('p',9),a,1.0,x,y); t,n=c.tid['p',9]; recs[12120]=(1,P('<II4f',t,n,0,0,300,120))
    # fox stand-in for the old scripts: a 100x100 box called hit, plus a 'treffer' clip whose play() means "ouch"
    box=len(c.tex); c.tex.append(dict(x=-50,y=-50,w=100,h=100,kind=0,col=0)); recs[nid]=(1,P('<II4f',box,1,-50,-50,50,50)); shp=nid; nid+=1
    a=len(c.ops); c.ops+=P('<BBHHH',1,1,2,1,shp); recs[nid]=(6,P('<IIII',1,0,a,len(c.ops))); hit=nid; nid+=1
    recs[nid]=(6,P('<IIII',1,0,len(c.ops),len(c.ops))); tr=nid; nid+=1
    a=len(c.ops)
    for d,(i,n) in enumerate(((hit,'hit'),(tr,'treffer')),1): c.ops+=P('<BBHHHI',1,5,3,d,i,st.id(n))
    recs[nid]=(6,P('<IIII',1,0,a,len(c.ops))); c.exports[st.id('pfproxy')]=nid; nid+=1
