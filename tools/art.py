# New artwork for Powerfox Redemption (drawn with cairo, returned as premultiplied RGBA)
import cairo,math,numpy as np
from PIL import Image
from paths import WORK
PI=math.pi; NAVY=(.13,.09,.30)
def surf(w,h): s=cairo.ImageSurface(cairo.FORMAT_ARGB32,w,h); return s
def toarr(s):
    s.flush(); a=np.ndarray((s.get_height(),s.get_stride()//4,4),np.uint8,s.get_data())[:,:s.get_width()]; return a[:,:,[2,1,0,3]].copy()
def render(fn,b,sc):
    """fn draws in local px units; b=[x0,y0,x1,y1]"""
    SS=3; w=int(math.ceil((b[2]-b[0])*sc))+4; h=int(math.ceil((b[3]-b[1])*sc))+4; s=surf(w*SS,h*SS); c=cairo.Context(s); c.scale(SS*sc,SS*sc); c.translate(-b[0]+2/sc,-b[1]+2/sc); fn(c)
    a=toarr(s).astype(np.float32).reshape(h,SS,w,SS,4).mean((1,3)); return (a+.5).astype(np.uint8),b[0]-2/sc,b[1]-2/sc
def overlay(a,sc,x0,y0,fn):
    h,w=a.shape[:2]; s=surf(w,h); b=np.ndarray((h,s.get_stride()//4,4),np.uint8,s.get_data()); b[:,:w]=a[:,:,[2,1,0,3]]; s.mark_dirty(); c=cairo.Context(s); c.scale(sc,sc); c.translate(-x0,-y0); fn(c); return toarr(s)
def rr(c,x,y,w,h,r): c.new_sub_path(); c.arc(x+w-r,y+r,r,-PI/2,0); c.arc(x+w-r,y+h-r,r,0,PI/2); c.arc(x+r,y+h-r,r,PI/2,PI); c.arc(x+r,y+r,r,PI,1.5*PI); c.close_path()
def ell(c,x,y,rx,ry,a0=0,a1=2*PI): c.save(); c.translate(x,y); c.scale(rx,ry); c.arc(0,0,1,a0,a1); c.restore()
def fs(c,fill,lw=0,st=(0,0,0)):
    if fill is not None: c.set_source_rgb(*fill); c.fill_preserve() if lw else c.fill()
    if lw: c.set_source_rgb(*st); c.set_line_width(lw); c.set_line_join(cairo.LINE_JOIN_ROUND); c.set_line_cap(cairo.LINE_CAP_ROUND); c.stroke()
def text(c,t,x,y,size,col=(1,1,1),ol=0,olc=(0,0,0),font='Poppins',al=.5,skew=0,bold=True):
    c.save(); c.select_font_face(font,cairo.FONT_SLANT_NORMAL,cairo.FONT_WEIGHT_BOLD if bold else cairo.FONT_WEIGHT_NORMAL); c.set_font_size(size); e=c.text_extents(t); c.translate(x-e.x_advance*al,y); c.transform(cairo.Matrix(1,0,-skew,1,0,0)); c.move_to(0,0); c.text_path(t); 
    if ol: c.set_source_rgb(*olc); c.set_line_width(ol*2); c.set_line_join(cairo.LINE_JOIN_ROUND); c.stroke_preserve()
    if callable(col): col(c)
    else: c.set_source_rgb(*col)
    c.fill(); c.restore(); return e.x_advance
# ---------- PSP buttons
COL={'sq':(1,.45,.75),'x':(.45,.65,1),'o':(1,.35,.3),'tri':(.3,.95,.65)}
def btn(c,k,x,y,r):
    c.save(); c.translate(x,y); c.scale(r,r)
    if k in COL:
        c.arc(0,0,1,0,2*PI); c.set_source_rgb(.55,.57,.62); c.fill(); g=cairo.RadialGradient(-.25,-.35,.1,0,0,.95); g.add_color_stop_rgb(0,.33,.34,.38); g.add_color_stop_rgb(1,.07,.07,.09); c.arc(0,0,.9,0,2*PI); c.set_source(g); c.fill()
        c.set_source_rgb(*COL[k]); c.set_line_width(.19); c.set_line_join(cairo.LINE_JOIN_MITER)
        if k=='sq': c.rectangle(-.42,-.42,.84,.84)
        if k=='x': c.move_to(-.43,-.43); c.line_to(.43,.43); c.move_to(.43,-.43); c.line_to(-.43,.43)
        if k=='o': c.arc(0,0,.47,0,2*PI)
        if k=='tri': c.move_to(0,-.55); c.line_to(.53,.36); c.line_to(-.53,.36); c.close_path()
        c.stroke()
    elif k in('l','r'):
        rr(c,-1.15,-.68,2.3,1.36,.4); c.set_source_rgb(.55,.57,.62); c.fill(); rr(c,-1.05,-.58,2.1,1.16,.33); c.set_source_rgb(.12,.12,.15); c.fill(); text(c,k.upper(),0,.42,1.15,(1,1,1))
    else:
        dirs={'left':PI,'right':0,'up':-PI/2,'down':PI/2}
        for d,a in dirs.items():
            c.save(); c.rotate(a); c.move_to(.12,0); c.line_to(.42,-.32); c.line_to(1,-.32); c.line_to(1,.32); c.line_to(.42,.32); c.close_path(); hot=k==d or k=='dpad' and d in('left','right')
            c.set_source_rgb(*((.12,.12,.15) if hot else (.32,.33,.37))); c.fill_preserve(); c.set_source_rgb(.62,.64,.7); c.set_line_width(.08); c.stroke()
            if hot: c.move_to(.9,0); c.line_to(.62,-.17); c.line_to(.62,.17); c.close_path(); c.set_source_rgb(1,1,1); c.fill()
            c.restore()
    c.restore()
def rich(c,parts,x,y,size,col=(1,1,1),al=.5,ol=0,olc=(0,0,0),font='Poppins',skew=0):
    """text with inline buttons: parts = ['Hold ','@o',' now']"""
    c.select_font_face(font,cairo.FONT_SLANT_NORMAL,cairo.FONT_WEIGHT_BOLD); c.set_font_size(size); W=[(size*(1.05 if p[1:] not in('l','r') else 1.35)) if p[0]=='@' else c.text_extents(p).x_advance for p in parts]; x-=sum(W)*al
    for p,w in zip(parts,W):
        if p[0]=='@': btn(c,p[1:],x+w/2,y-size*.34,size*.5)
        else: text(c,p,x,y,size,col,ol,olc,font,0,skew)
        x+=w
def pill(c,x,w,col,icons,label,h=54):
    k=len(icons); rr(c,x+3,3,w-6,h-6,14); c.set_source_rgb(*col); c.fill(); cx=x+27
    for i in icons: btn(c,i,cx,h/2,20); cx+=44
    text(c,label,cx-18,h/2+7,min(20,(w-(cx-x)+8)/max(len(label),1)*1.42),(1,1,1),2,(.1,.1,.15),al=0)
B=(0,.35,1);Y=(.95,.68,0);R=(.8,.05,.05);G=(.1,.6,.1);V=(.5,.2,.9);LB=(.1,.55,.95);OR=(.95,.4,.05);LV=(.68,.5,1)
def MOVE(j=True): return (['dpad'],'MOVE')
BARS={5197:[(0,144,B,['sq'],'ATTACK')],5199:[(0,112,LB,['dpad'],'MOVE'),(106,111,LB,['x'],'JUMP')],5202:[(0,133,LB,['o'],'DRILL')],
 5206:[(0,144,B,['sq'],'ATTACK'),(150,112,LB,['dpad'],'MOVE'),(262,105,LB,['x'],'JUMP'),(372,119,LB,['o'],'DRILL')],
 5210:[(0,144,Y,['sq'],'ATTACK'),(146,108,Y,['dpad'],'MOVE'),(252,106,Y,['x'],'JUMP')],
 5214:[(0,144,G,['sq'],'ATTACK'),(160,190,G,['dpad','x','o'],'FLY'),(420,170,G,['l'],'EXIT')],
 5218:[(0,144,R,['sq'],'ATTACK'),(170,120,R,['dpad'],'MOVE'),(340,150,OR,['l'],'EXIT')],
 5222:[(0,144,V,['sq'],'ATTACK'),(150,112,LV,['dpad'],'MOVE'),(262,105,LV,['x'],'JUMP'),(400,150,LV,['l'],'EXIT')],
 5226:[(0,110,Y,['dpad'],'MOVE'),(106,108,Y,['x'],'JUMP')],5228:[(0,144,Y,['sq'],'ATTACK')],5240:[(0,150,OR,['l'],'EXIT')],5242:[(0,130,R,['dpad'],'MOVE')],5244:[(0,144,R,['sq'],'ATTACK')],5248:[(0,144,V,['sq'],'ATTACK')],5250:[(0,112,LV,['dpad'],'MOVE'),(108,110,LV,['x'],'JUMP')],5252:[(0,150,LV,['l'],'EXIT')]}
def bars(i): return lambda c:[pill(c,*p) for p in BARS[i]]
def bubble(c,k,w,h,col=(1,.95,0)):
    c.move_to(w/2-14,h-26); c.line_to(w/2,h-6); c.line_to(w/2+14,h-26); c.close_path(); c.set_source_rgb(*col); c.fill(); rr(c,w/2-38,4,76,76,20); c.set_source_rgb(*col); c.fill(); rr(c,w/2-31,11,62,62,15); c.set_source_rgb(1,1,1); c.fill(); btn(c,k,w/2,42,26)
def cap(k): return lambda c: btn(c,k,-42.5,-13.5,33)
# ---------- Baron Boom, the made-up dictator
PUR=(.47,.20,.62);PURD=(.33,.12,.46);GOLD=(1,.8,.15);PINK=(1,.76,.62);ORNG=(1,.50,.08)
def bomb(c,x,y,r,col=(.1,.1,.1)):
    c.set_line_width(r*.22); c.set_source_rgb(.8,.65,.4); c.move_to(x+r*.5,y-r*.7); c.curve_to(x+r*.8,y-r*1.5,x+r*1.2,y-r*1.2,x+r*1.35,y-r*1.5); c.stroke(); c.arc(x,y,r,0,2*PI); fs(c,col,r*.12,(1,1,1) if col[0]<.3 else (0,0,0)); c.arc(x+r*1.4,y-r*1.55,r*.3,0,2*PI); fs(c,(1,.6,0)); ell(c,x-r*.35,y-r*.35,r*.22,r*.16); fs(c,(1,1,1))
def head(c,op):  # faces right; box about 190x190 with the neck near (-150,-72)
    c.save(); c.translate(-165,-140); lw=6
    rr(c,-34,40,60,34,8); fs(c,PINK,lw)
    ell(c,0,10,66,62); fs(c,PINK,lw)
    ell(c,-26,16,13,17); fs(c,PINK,5)
    if op: ell(c,34,47,24,17); fs(c,(.45,.05,.08),5); ell(c,34,56,14,7); fs(c,(1,.45,.45))
    y=4 if op else 10  # huge orange moustache
    c.move_to(30,24+y-6); c.curve_to(10,16+y,-20,40+y,-30,14+y); c.curve_to(-30,60+y,14,58+y,34,36+y); c.curve_to(56,56+y,86,46+y,84,6+y); c.curve_to(74,28+y,52,14+y,30,24+y-6); c.close_path(); fs(c,ORNG,5)
    ell(c,62,8,22,19); fs(c,(1,.28,.25),lw); ell(c,55,1,6,4); fs(c,(1,.8,.8))
    ell(c,26,-12,17,17); fs(c,(.85,.95,1),5,GOLD); ell(c,31,-11,5,6); fs(c,(0,0,0)); c.move_to(4,-36); c.line_to(44,-26); fs(c,None,8,ORNG)
    c.move_to(-86,-30); c.curve_to(-70,-122,60,-134,84,-38); c.curve_to(40,-54,-40,-52,-86,-30); c.close_path(); fs(c,PUR,lw)
    c.move_to(-84,-34); c.curve_to(-40,-56,40,-58,82,-42); fs(c,None,10,GOLD); bomb(c,2,-78,17)
    c.restore()
def body(c):
    lw=6; c.move_to(-200,-88); c.curve_to(-262,-40,-250,90,-232,150); c.line_to(-60,150); c.curve_to(-34,60,-44,-50,-92,-90); c.close_path(); fs(c,PUR,lw)
    c.rectangle(-232,146,172,38); fs(c,(.12,.12,.16),lw); c.rectangle(-150,150,34,28); fs(c,GOLD,4)
    c.move_to(-110,-84); c.curve_to(-78,-20,-76,60,-88,144); fs(c,None,5,PURD)
    for y in(-40,5,50,95): c.arc(-70,y,8,0,2*PI); fs(c,GOLD,3)
    ell(c,-196,-66,40,17); fs(c,GOLD,5); 
    for i,k in enumerate(((1,.2,.2),(.2,.6,1),(.3,.9,.3))): c.arc(-140+i*20,-8,9,0,2*PI); fs(c,k,3)
def sleeve(c,p,w=46,col=PUR):
    for W,C in((w+11,(0,0,0)),(w,col)):
        c.move_to(*p[0]); [c.line_to(*q) for q in p[1:]]; c.set_line_width(W); c.set_line_cap(cairo.LINE_CAP_ROUND); c.set_line_join(cairo.LINE_JOIN_ROUND); c.set_source_rgb(*C); c.stroke()
def fist(c,x,y,r=26):
    c.arc(x,y,r,0,2*PI); fs(c,(1,1,1),6)
    for k in(-10,0,10): c.move_to(x+k,y-r*.75); c.line_to(x+k,y-r*.2); fs(c,None,4)
def shake(c): sleeve(c,[(28,140),(170,150),(196,62)]); rr(c,170,38,52,18,6); fs(c,GOLD,5); fist(c,197,22,24)
def gunarm(c):
    sleeve(c,[(34,44),(110,100),(180,62)]); c.save(); c.translate(196,44); c.rotate(-.12); rr(c,-4,-26,84,20,5); fs(c,(.25,.25,.3),5); rr(c,0,-12,20,34,5); fs(c,(.4,.25,.12),5); c.restore(); fist(c,196,50,20)
def bazarm(c): 
    rr(c,2,6,291,42,8); fs(c,(.22,.32,.25),6); c.rectangle(60,6,12,42); fs(c,GOLD,4); c.rectangle(225,6,12,42); fs(c,GOLD,4); sleeve(c,[(220,68),(150,118),(98,66)],36); fist(c,96,60,18)
def flag(c): c.set_line_width(3); c.set_source_rgb(.1,.1,.1); c.move_to(38,0); c.line_to(38,51); c.stroke(); c.rectangle(1,3,36,27); fs(c,PUR,2); bomb(c,17,19,7)
def card(c):
    text(c,'Baron Boom',168,46,36,(0,0,0),font='DejaVu Serif'); c.save(); c.translate(168,322); c.scale(-.86,.86); c.translate(150,-20); 
    c.save(); c.translate(-95,-65); c.scale(.42,.42); shake(c); c.restore(); body(c); head(c,True); c.restore()
def portrait_baron(c): 
    c.rectangle(0,0,55,57); c.set_source_rgb(.6,.92,1); c.fill(); c.save(); c.translate(27,35); c.scale(-.29,.29); c.translate(165,140); head(c,False); c.restore()
def portrait(png,box):
    im=Image.open(png).convert('RGB').crop(box)
    def f(c):
        a=np.asarray(im.convert('RGBA'))[:,:,[2,1,0,3]].copy(); s=cairo.ImageSurface.create_for_data(a,cairo.FORMAT_ARGB32,im.width,im.height); c.save(); c.scale(55/im.width,57/im.height); c.set_source_surface(s); c.get_source().set_filter(cairo.FILTER_BEST); c.paint(); c.restore()
    return f
# ---------- title
def grad(c): g=cairo.LinearGradient(0,-60,0,6); g.add_color_stop_rgb(0,1,.93,.35); g.add_color_stop_rgb(.5,1,.68,.1); g.add_color_stop_rgb(1,.97,.25,.05); c.set_source(g)
def logo(c,x=325,y=0,k=1):
    im=Image.open(f'{WORK}/big/logo/DefineSprite_263/90.png').convert('RGBA'); f=2087/900; a=np.asarray(im).astype(float); a=(np.dstack([a[:,:,2],a[:,:,1],a[:,:,0]])*a[:,:,3:4]/255); al=np.asarray(im)[:,:,3:4]; a=np.dstack([a,al]).astype(np.uint8).copy()
    s=cairo.ImageSurface.create_for_data(a,cairo.FORMAT_ARGB32,im.width,im.height); c.save(); c.translate(x,y); c.scale(k,k); c.save(); u=1.159/f; c.scale(u,u); c.translate(-385*f,-52*f)
    Q=lambda px,py:(px*f,(py-315)*f)
    for i,p in enumerate(((120,315),(606,315),(606,408),(620,441),(636,459),(641,515),(120,515))): (c.move_to if i==0 else c.line_to)(*Q(*p))
    c.clip(); c.set_source_surface(s,0,0); c.paint(); c.restore()
    text(c,'REDEMPTION',0,186,64,grad,13,(1,.80,.2),'Anton',.5,.2,False); text(c,'REDEMPTION',0,186,64,grad,8,NAVY,'Anton',.5,.2,False); c.restore()
def controls(c):
    rr(c,0,0,299,249,14); c.set_source_rgb(.09,.06,.2); c.fill(); text(c,'CONTROLS',150,30,21,(1,.8,.2))
    rows=[(['dpad'],'Move'),(['x'],'Jump'),(['sq'],'Attack'),(['o'],'Drill / tool'),(['tri'],'Magic / skip'),(['r'],'Get in vehicle'),(['l'],'Get out')]
    for i,(k,t) in enumerate(rows): y=56+i*28; btn(c,k[0],50,y,12); text(c,t,86,y+6,17,(1,1,1),al=0)
def panel_logo(c,w,h): c.rectangle(0,0,w,h); c.set_source_rgb(.09,.06,.2); c.fill(); logo(c,w/2,h*.2,w/640)

def star(c,x,y,R,r,n=11,rot=.2): 
    for i in range(2*n): a=rot+i*PI/n; q=R if i%2==0 else r; (c.move_to if i==0 else c.line_to)(x+q*math.cos(a)*1.25,y+q*math.sin(a))
    c.close_path()
def wall(b,cw,ch,bg,fg,boom=True):
    def f(c):
        if bg: c.rectangle(b[0],b[1],b[2]-b[0],b[3]-b[1]); c.set_source_rgb(*bg); c.fill(); 
        c.rectangle(b[0],b[1],b[2]-b[0],b[3]-b[1]); c.clip(); j=0; y=b[1]+ch/2
        while y<b[3]+ch:
            x=b[0]+cw/2+(cw/2 if j%2 else 0)-cw/2*(j%2)*2
            while x<b[2]+cw:
                if boom: star(c,x,y,ch*.47,ch*.33); c.set_source_rgb(*fg); c.set_line_width(ch*.02); c.stroke()
                text(c,'POWERFOX',x,y-ch*.02,ch*.2,fg,font='Anton',bold=False); text(c,'REDEMPTION',x,y+ch*.17,ch*.15,fg,font='Anton',bold=False); x+=cw
            y+=ch; j+=1
    return f
