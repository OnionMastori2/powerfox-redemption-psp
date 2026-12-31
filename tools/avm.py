# AVM1 -> compact word code
import struct
BUILTIN="""_x _y _xscale _yscale _currentframe _totalframes _alpha _visible _width _height _rotation _target _framesloaded _name _droptarget _url _highquality _focusrect _soundbuftime _quality _xmouse _ymouse _root _parent _global this play stop gotoAndPlay gotoAndStop nextFrame prevFrame hitTest attachMovie createEmptyMovieClip removeMovieClip swapDepths getBytesLoaded getBytesTotal Key isDown isToggled getCode Math random floor abs round sin cos sqrt min max ceil atan2 PI Sound start setVolume attachSound getVolume Stage scaleMode SharedObject getLocal data flush text onEnterFrame movieclip string number undefined object function boolean null length Object Array push pop showMenu align noScale prototype true false onLoad super arguments stopAllSounds getDepth position duration setMask onPress onRelease getURL gotoandstop gotoandplay nextframe prevframe duplicateMovieClip int psp_""".split()
OPS="END STOP_ PLAY NEXTF PREVF STOPSND ADD SUB MUL DIV EQ1 LT1 AND OR NOT STREQ STRLEN SUBSTR POP TOINT GETVAR SETVAR SETTGT2 CONCAT GETPROP SETPROP CLONE REMOVE TRACE STARTDRAG ENDDRAG STRLT RANDOM GETTIMER DELETE DELETE2 DEFLOCAL CALLF RETURN MOD NEW DEFLOCAL2 INITARR INITOBJ TYPEOF TARGETPATH ENUM ADD2 LT EQ TONUM TOSTR DUP SWAP GETMEM SETMEM INC DEC CALLM NEWM INSTOF ENUM2 BAND BOR BXOR SHL SHR USHR SEQ GT STRGT EXTENDS GOTOF SETREG SETTGT GOTOLAB GETURL2 DEFUNC JMP JF CALLFR GOTOF2 PUSHI PUSHF PUSHS PUSHNULL PUSHUNDEF PUSHTRUE PUSHFALSE PUSHREG GETVARS GETMEMS GETROOT GETROOTMEM CALLMS SETMEMS JNF WAITF MOD2 CAST IMPL".split()
OP={n:i for i,n in enumerate(OPS)}
SIMPLE={0x04:'NEXTF',0x05:'PREVF',0x06:'PLAY',0x07:'STOP_',0x09:'STOPSND',0x0A:'ADD',0x0B:'SUB',0x0C:'MUL',0x0D:'DIV',0x0E:'EQ1',0x0F:'LT1',0x10:'AND',0x11:'OR',0x12:'NOT',0x13:'STREQ',0x14:'STRLEN',0x15:'SUBSTR',0x17:'POP',0x18:'TOINT',0x1C:'GETVAR',0x1D:'SETVAR',0x20:'SETTGT2',0x21:'CONCAT',0x22:'GETPROP',0x23:'SETPROP',0x24:'CLONE',0x25:'REMOVE',0x26:'TRACE',0x27:'STARTDRAG',0x28:'ENDDRAG',0x29:'STRLT',0x30:'RANDOM',0x34:'GETTIMER',0x3A:'DELETE',0x3B:'DELETE2',0x3C:'DEFLOCAL',0x3D:'CALLF',0x3E:'RETURN',0x3F:'MOD',0x40:'NEW',0x41:'DEFLOCAL2',0x42:'INITARR',0x43:'INITOBJ',0x44:'TYPEOF',0x45:'TARGETPATH',0x46:'ENUM',0x47:'ADD2',0x48:'LT',0x49:'EQ',0x4A:'TONUM',0x4B:'TOSTR',0x4C:'DUP',0x4D:'SWAP',0x4E:'GETMEM',0x4F:'SETMEM',0x50:'INC',0x51:'DEC',0x52:'CALLM',0x53:'NEWM',0x54:'INSTOF',0x55:'ENUM2',0x60:'BAND',0x61:'BOR',0x62:'BXOR',0x63:'SHL',0x64:'SHR',0x65:'USHR',0x66:'SEQ',0x67:'GT',0x68:'STRGT',0x69:'EXTENDS'}
class Strs:
    def __init__(s):
        s.l=[''];s.m={'':0}
        for b in BUILTIN: s.id(b)
        s.low={b.lower():b for b in BUILTIN if b not in('gotoandstop','gotoandplay','nextframe','prevframe','true','false','int')}
    def id(s,x):
        if x not in s.m: s.m[x]=len(s.l); s.l.append(x)
        return s.m[x]
class Compiler:
    def __init__(s,strs): s.st=strs; s.code=[0]; s.cache={}; s.warn={}
    def name(s,x,low):
        if not low: return x
        return s.st.low.get(x.lower(),x.lower())
    def dis(s,d,q,n):
        e=q+n; o=[]
        while q<e:
            p=q; c=d[q]; q+=1; l=0
            if c>=0x80: l=struct.unpack_from('<H',d,q)[0]; q+=2
            o.append((p,c,q,l)); q+=l
            if c==0: break
        return o,min(q,e)
    def block(s,d,q,n,low=False,pool=None):
        k=(bytes(d[q:q+n]),low,tuple(pool or ()))
        if k in s.cache: return s.cache[k]
        w=s.comp(d,q,n,low,list(pool or [])); off=len(s.code); s.code+=w; s.cache[k]=off; return off
    def comp(s,d,q,n,low,pool):
        end=q+n; st=s.st; ins=[] # (addr, op, arg, extra)
        def go(q,end):
            nonlocal pool
            while q<end:
                p=q; c=d[q]; q+=1; l=0
                if c>=0x80: l=struct.unpack_from('<H',d,q)[0]; q+=2
                a=q; q+=l
                if c==0: ins.append([p,'END',0,[]]); 
                elif c in SIMPLE: ins.append([p,SIMPLE[c],0,[]])
                elif c==0x88:
                    k=struct.unpack_from('<H',d,a)[0]; a+=2; pool=[]
                    for _ in range(k): e=d.index(0,a); pool.append(d[a:e].decode('latin1')); a=e+1
                elif c==0x96:
                    e=a+l
                    while a<e:
                        t=d[a]; a+=1
                        if t==0: z=d.index(0,a); ins.append([p,'PUSHS',d[a:z].decode('latin1'),[]]); a=z+1
                        elif t==1: v=struct.unpack_from('<f',d,a)[0]; a+=4; ins.append([p,'PUSHF',0,[v]])
                        elif t==2: ins.append([p,'PUSHNULL',0,[]])
                        elif t==3: ins.append([p,'PUSHUNDEF',0,[]])
                        elif t==4: ins.append([p,'PUSHREG',d[a],[]]); a+=1
                        elif t==5: ins.append([p,'PUSHTRUE' if d[a] else 'PUSHFALSE',0,[]]); a+=1
                        elif t==6: v=struct.unpack('<d',d[a+4:a+8]+d[a:a+4])[0]; a+=8; ins.append([p,'PUSHF',0,[v]])
                        elif t==7: v=struct.unpack_from('<i',d,a)[0]; a+=4; ins.append([p,'PUSHI',v,[]] if -8388608<=v<8388608 else [p,'PUSHF',0,[float(v)]])
                        elif t in(8,9):
                            i=d[a] if t==8 else struct.unpack_from('<H',d,a)[0]; a+=t-7; ins.append([p,'PUSHS',pool[i] if i<len(pool) else '?',[]])
                elif c==0x81: ins.append([p,'GOTOF',struct.unpack_from('<H',d,a)[0],[]])
                elif c==0x87: ins.append([p,'SETREG',d[a],[]])
                elif c==0x8B: ins.append([p,'SETTGT',d[a:a+l-1].decode('latin1'),[]])
                elif c==0x8C: ins.append([p,'GOTOLAB',d[a:a+l-1].decode('latin1'),[]])
                elif c==0x99: ins.append([p,'JMP',q+struct.unpack_from('<h',d,a)[0],[]])
                elif c==0x9D: ins.append([p,'JF',q+struct.unpack_from('<h',d,a)[0],[]])
                elif c==0x9F: 
                    f=d[a]; ins.append([p,'GOTOF2',f&1,[struct.unpack_from('<H',d,a+1)[0] if f&2 else 0]])
                elif c==0x9A: ins.append([p,'GETURL2',0,[]])
                elif c in(0x9B,0x8E):
                    e=d.index(0,a); nm=d[a:e].decode('latin1'); a=e+1; np=struct.unpack_from('<H',d,a)[0]; a+=2; fl=0;nr=0
                    if c==0x8E: nr=d[a]; fl=struct.unpack_from('<H',d,a+1)[0]; a+=3
                    ps=[]
                    for _ in range(np):
                        r=0
                        if c==0x8E: r=d[a]; a+=1
                        e=d.index(0,a); ps.append((s.name(d[a:e].decode('latin1'),low),r)); a=e+1
                    cl=struct.unpack_from('<H',d,a)[0]
                    off=s.block(d,q,cl,low,pool); q+=cl
                    ins.append([p,'DEFUNC',s.name(nm,low),[np|nr<<8|fl<<16,off]+[st.id(x)|r<<24 for x,r in ps]])
                elif c in(0x83,0x8A,0x8D): pass
                else: s.warn[hex(c)]=s.warn.get(hex(c),0)+1
        go(q,end)
        tg={i[2] for i in ins if i[1] in('JMP','JF')}
        # peephole
        out=[]; i=0
        first={}
        for k,x in enumerate(ins): first.setdefault(x[0],k)
        lead={first[t] for t in tg if t in first}
        IDCTX=('GETVAR','GETMEM')
        while i<len(ins):
            p,o,a,x=ins[i]; n1=ins[i+1] if i+1<len(ins) and i+1 not in lead else None
            if o=='PUSHS' and n1 and n1[1]=='GETVAR':
                nm=s.name(a,low)
                out.append([p,'GETROOT',0,[]] if nm=='_root' else [p,'GETVARS',nm,[]]); i+=2; continue
            if o=='PUSHS' and n1 and n1[1]=='GETMEM':
                nm=s.name(a,low)
                if out and out[-1][1]=='GETROOT' and i not in lead: out[-1]=[out[-1][0],'GETROOTMEM',nm,[]]
                else: out.append([p,'GETMEMS',nm,[]])
                i+=2; continue
            if o=='PUSHS' and n1 and n1[1]=='CALLM': out.append([p,'CALLMS',s.name(a,low),[]]); i+=2; continue
            if o=='NOT' and n1 and n1[1]=='JF': out.append([p,'JNF',n1[2],[]]); i+=2; continue
            if o in('PUSHS',):
                # identifiers used later as set targets: normalise if they look like identifiers used by SETVAR/SETMEM/CALLF
                out.append([p,o,('\1'+a) if low else a,x]); i+=1; continue
            out.append([p,o,a,x]); i+=1
        # layout
        pos={}; w=0
        for p,o,a,x in out: pos.setdefault(p,w); w+=1+len(x)
        endw=w; keys=sorted(pos)
        import bisect
        def tgt(t):
            if t in pos: return pos[t]
            k=bisect.bisect_left(keys,t); return pos[keys[k]] if k<len(keys) else endw
        res=[OP['CAST']|6<<8] if low else []
        base=len(res)
        for p,o,a,x in out:
            if isinstance(a,str):
                if a[:1]=='\1':
                    a=a[1:]; a=s.name(a,True) if a.replace('_','a').isalnum() and a[:1].isalpha() or a[:1]=='_' else a
                a=st.id(a)
            if o in('JMP','JF','JNF'): a=tgt(a)+base-len(res)
            res.append((OP[o]|(a&0xffffff)<<8)&0xffffffff)
            for v in x: res.append(struct.unpack('<I',struct.pack('<f',v))[0] if isinstance(v,float) else v&0xffffffff)
        res.append(OP['END']); return res
def header(strs):
    h='#pragma once\n// generated\nenum {'+','.join('OP_'+n for n in OPS)+'};\n'
    h+='enum {'+','.join(f'S_{b}={strs.m[b]}' for b in BUILTIN)+'};\n'
    return h
