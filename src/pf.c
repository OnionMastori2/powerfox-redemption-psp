/* Powerfox Redemption - small timeline/AVM1 engine */
#include "pf.h"
#include "gen.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#define SDEPTH 16384
#define MAXN 5000
#define NSTR 40000
typedef struct Obj Obj; typedef struct Node Node;
enum { T_UNDEF,T_NULL,T_BOOL,T_NUM,T_STR,T_CLIP,T_OBJ,T_BI };
typedef struct { u32 t; union { float n; s32 i; u32 u; Obj*o; }; } Val;
typedef struct { u32 k; Val v; } Ent;
typedef struct { Ent*e; u16 cap,n; } Tab;
enum { O_PLAIN,O_SOUND,O_ARRAY,O_FUNC };
struct Obj { u8 kind; Tab t; union { struct { int snd,voice; float vol,gain; } s; struct { Val*v; int n,cap; } a; struct { u32 off; u32 clip; u16 np,nr; u32 fl; const u32*ps; } f; }; };
enum { N_FREE,N_SHAPE,N_MORPH,N_EDIT,N_BUTTON,N_SOUND_,N_SPRITE };
struct Node { u8 type,visible,xfs,playing,inited,removed,btn,isroot; u16 gen,id; s32 depth; u32 name; Node*par,*next,*prev,*kids; Node*xn; Mat m; Cx cx; float sx,sy,rot; u8 polar,hascx; u16 cur,total,placef; u32 clipd,ratio,fx; const u32*rec; const u32*frm; const u32*ca; Tab vars,ch; Node*fnext; };
Tex*g_tex;int g_ntex;Snd*g_snd;int g_nsnd; int pf_buttons_active; u32 pf_ops;
static const u32*tb;static int nchar;static const u8*cdata;static const u32*code;static const u8*ops;static const u32*expo;static int nexp;static const u8*fonts;
static const char**str;static u32 nstr,*shash; static u32 *snext;
static Node*arena; static int frz; /* old-game stage currently hosted */
static Node*pool,*freel,*dead,*root,*xlist; static int nused,peak; static Obj*gobj; static u8 keys[256]; static int ver=8;
#define ISPROP(s) ((s)>=S__x&&(s)<=S__ymouse)
/* ---------- strings */
static u32 hs(const char*s){u32 h=5381;while(*s)h=h*33^(u8)*s++;return h&8191;}
static u32 sid(const char*s){u32 h=hs(s);for(u32 i=shash[h];i;i=snext[i])if(!strcmp(str[i],s))return i;if(!*s)return 0;if(nstr>=NSTR)return 0;str[nstr]=strdup(s);snext[nstr]=shash[h];shash[h]=nstr;return nstr++;}
/* ---------- tables */
static Val*tget(Tab*t,u32 k){if(!t->cap)return 0;u32 m=t->cap-1,i=(k*2654435761u>>16)&m;for(;;i=(i+1)&m){Ent*e=&t->e[i];if(e->k==k)return &e->v;if(!e->k)return 0;}}
static Val*tset(Tab*t,u32 k);
static void tgrow(Tab*t){Ent*o=t->e;int c=t->cap;t->cap=c?c*2:4;t->n=0;t->e=calloc(t->cap,sizeof(Ent));for(int i=0;i<c;i++)if(o[i].k&&o[i].k!=~0u)*tset(t,o[i].k)=o[i].v;free(o);}
static Val*tset(Tab*t,u32 k){Val*v=tget(t,k);if(v)return v;if((t->n+1)*4>t->cap*3)tgrow(t);u32 m=t->cap-1,i=(k*2654435761u>>16)&m;while(t->e[i].k)i=(i+1)&m;t->e[i].k=k;t->n++;t->e[i].v.t=T_UNDEF;return &t->e[i].v;}
static void tdel(Tab*t,u32 k){Val*v=tget(t,k);if(v)((Ent*)((char*)v-offsetof(Ent,v)))->k=~0u;}
static void tfree(Tab*t){free(t->e);t->e=0;t->cap=t->n=0;}
/* ---------- values */
static const Val UND={T_UNDEF,{0}};
static Val num(float f){Val v;v.t=T_NUM;v.n=f;return v;} static Val bol(int b){Val v;v.t=T_BOOL;v.i=!!b;return v;} static Val vs(u32 s){Val v;v.t=T_STR;v.u=s;return v;} static Val vo(Obj*o){Val v;v.t=o?T_OBJ:T_UNDEF;v.o=o;return v;}
static Val vc(Node*n){Val v=UND;if(n&&!n->removed){v.t=T_CLIP;v.u=(n-pool)|(u32)n->gen<<16;}return v;}
static Node*cl(Val v){if(v.t!=T_CLIP)return 0;Node*n=&pool[v.u&0xffff];return n->gen==(v.u>>16)&&!n->removed&&n->type?n:0;}
static Obj*mko(int k){Obj*o=calloc(1,sizeof(Obj));o->kind=k;return o;}
static float tn(Val v){switch(v.t){case T_NUM:return v.n;case T_BOOL:return v.i;case T_STR:{const char*s=str[v.u];char*e;while(*s==' ')s++;if(!*s)return NAN;float f=strtof(s,&e);return e==s?NAN:f;}case T_UNDEF:case T_NULL:return ver<7?0:NAN;}return NAN;}
static int truth(Val v){switch(v.t){case T_NUM:return v.n!=0&&!isnan(v.n);case T_BOOL:return v.i;case T_STR:if(ver<7){float f=tn(v);return !isnan(f)&&f!=0;}return v.u!=0;case T_CLIP:return cl(v)!=0;case T_OBJ:case T_BI:return 1;}return 0;}
static void npath(Node*n,char*b){if(!n||n==root){strcpy(b,"_level0");return;}npath(n->par,b);if(strlen(b)<180){strcat(b,".");strncat(b,str[n->name],40);}}
static u32 ts(Val v){char b[256];switch(v.t){case T_STR:return v.u;case T_NUM:if(isnan(v.n))return sid("NaN");if(fabsf(v.n)<1e7f&&v.n==(int)v.n)sprintf(b,"%d",(int)v.n);else sprintf(b,"%.6g",(double)v.n);return sid(b);case T_BOOL:return v.i?S_true:S_false;case T_NULL:return S_null;case T_CLIP:{Node*n=cl(v);if(!n)return 0;npath(n,b);return sid(b);}case T_OBJ:return sid("[object Object]");}return ver<7?0:S_undefined;}
static int veq(Val a,Val b){if(a.t==T_CLIP&&!cl(a))a=UND;if(b.t==T_CLIP&&!cl(b))b=UND;if(a.t<=T_NULL||b.t<=T_NULL)return a.t<=T_NULL&&b.t<=T_NULL;if(a.t==b.t){if(a.t==T_NUM)return a.n==b.n;return a.u==b.u&&(a.t!=T_OBJ||a.o==b.o);}if(a.t>=T_CLIP||b.t>=T_CLIP)return 0;return tn(a)==tn(b);}
/* ---------- nodes */
static const Mat ID={1,0,0,1,0,0}; static const Cx CID={{1,1,1,1},{0,0,0,0}};
static Node*nnew(int type){Node*n=freel;if(!n){p_log("out of nodes\n");return 0;}freel=n->fnext;u16 g=n->gen;memset(n,0,sizeof*n);n->gen=g;n->type=type;n->visible=1;n->m=ID;n->cx=CID;if(++nused>peak)peak=nused;return n;}
static void chadd(Node*p,Node*n){if(n->name){Val*v=tset(&p->ch,n->name);Node*o=v->t==T_CLIP?&pool[v->u&0xffff]:0;if(o&&!o->removed&&o->gen==(v->u>>16)&&o->depth<n->depth)return;*v=vc(n);}}
static void link_(Node*p,Node*n){n->par=p;Node*q=p->kids,*l=0;while(q&&q->depth<=n->depth){l=q;q=q->next;}n->next=q;n->prev=l;if(q)q->prev=n;if(l)l->next=n;else p->kids=n;chadd(p,n);}
static void unlink_(Node*n){Node*p=n->par;if(n->prev)n->prev->next=n->next;else p->kids=n->next;if(n->next)n->next->prev=n->prev;if(n->name){Val*v=tget(&p->ch,n->name);if(v&&v->t==T_CLIP&&(v->u&0xffff)==(u32)(n-pool)){tdel(&p->ch,n->name);for(Node*q=p->kids;q;q=q->next)if(q->name==n->name){*tset(&p->ch,q->name)=vc(q);break;}}}}
static void kill(Node*n){n->removed=1;n->gen++;n->fnext=dead;dead=n;for(Node*k=n->kids;k;k=k->next)kill(k);}
static void nremove(Node*n){if(n->removed||n==root)return;unlink_(n);kill(n);}
static void reap(void){Node**pp=&xlist;while(*pp){if((*pp)->removed)*pp=(*pp)->xn;else pp=&(*pp)->xn;}while(dead){Node*n=dead;dead=n->fnext;tfree(&n->vars);tfree(&n->ch);n->type=N_FREE;n->fnext=freel;freel=n;nused--;}}
static Node*atdepth(Node*p,s32 d){Node*q=p->kids;while(q&&q->depth<d)q=q->next;return q&&q->depth==d?q:0;}
/* ---------- action queue */
typedef struct{Node*n;u16 gen;u32 off;Obj*fn;}Act; static Act q[4096];static int qh,qt;
static void qpush(Node*n,u32 off,Obj*fn){int t=(qt+1)&4095;if(t==qh){p_log("queue full\n");return;}q[qt]=(Act){n,n->gen,off,fn};qt=t;}
static void event(Node*n,u32 mask){if(n->ca){const u32*c=n->ca;for(u32 i=0;i<c[0];i++)if(c[1+i*2]&mask&0xffffff)qpush(n,c[2+i*2],0);}if(mask==2){Val*v=tget(&n->vars,S_onEnterFrame);if(v&&v->t==T_OBJ&&v->o->kind==O_FUNC)qpush(n,0,v->o);}}
/* ---------- timeline */
typedef struct{u8 f,x;u16 frame;u16 depth,id;u32 name;Mat m;Cx cx;u32 ratio,clip,fx;const u32*ca;}Place;
static float f16(s16 v){return v/256.f;} static float f255(s16 v){return v/255.f;}
static void rdcx(const s16*s,Cx*c){for(int i=0;i<4;i++)c->m[i]=f16(s[i]),c->o[i]=f255(s[4+i]);}
static void rdplace(const u8*p,Place*o){const u32*w=(const u32*)(p+8);o->f|=p[1]&~2;o->depth=*(u16*)(p+4);if(p[1]&1)o->id=*(u16*)(p+6);
 if(p[1]&4)o->name=*w++; if(p[1]&8){memcpy(&o->m.x,w,8);w+=2;if(p[1]&16){memcpy(&o->m,w,16);w+=4;}else o->m.a=o->m.d=1,o->m.b=o->m.c=0;}
 if(p[1]&32){rdcx((const s16*)w,&o->cx);w+=4;} if(p[1]&64){u32 x=*w++;o->x|=x;if(x&1)o->ratio=*w++;if(x&2)o->clip=*w++;if(x&4)o->fx=*w++;if(x&8)o->ca=w;}}
static int chtype(int id){return id<nchar?tb[id*2]:0;}
static void rframe(Node*n); static void setbtn(Node*n,int st); static Val*varp(Node*n,u32 k);
static void apply(Node*n,Place*o){if(!n->xfs){if(o->f&8){n->m=o->m;n->polar=0;}if(o->f&32){n->cx=o->cx;n->hascx=1;}}if(o->x&1)n->ratio=o->ratio;if(o->x&2)n->clipd=o->clip;if(o->x&4)n->fx=o->fx;}
static int portrait; static const char*stagemusic; static float stagegain=1;
static Node*inst(int id){if(id==4081&&portrait)id=portrait;int t=chtype(id);if(!t||t==5)return 0;Node*n=nnew(t);if(!n)return 0;n->id=id;n->rec=(const u32*)(cdata+tb[id*2+1]);if(t==N_SPRITE){n->total=n->rec[0];n->frm=n->rec+2;n->playing=1;n->xn=xlist;xlist=n;}return n;}
static int autoname;
static Node*place(Node*p,Place*o){Node*old=atdepth(p,o->depth);if(old)nremove(old);Node*n=inst(o->id);if(!n)return 0;n->depth=o->depth;if(o->name)n->name=o->name;else if(n->type==N_SPRITE&&0){char b[24];sprintf(b,"instance%d",++autoname);n->name=sid(b);}
 apply(n,o);n->ca=o->ca;n->placef=o->frame;link_(p,n);if(n->type==N_SPRITE)rframe(n);else if(n->type==N_BUTTON)setbtn(n,1);else if(n->type==N_EDIT&&n->rec[6]){Node*q=p;if(q->type==N_SPRITE&&!tget(&q->vars,n->rec[6]))*tset(&q->vars,n->rec[6])=vs(n->rec[7]);}return n;}
static void doplace(Node*p,const u8*b,int fr){Place o;memset(&o,0,sizeof o);o.frame=fr;o.m=ID;o.cx=CID;rdplace(b,&o);int f=b[1];if((f&3)==1)place(p,&o);else{Node*n=atdepth(p,o.depth);if(n){if(f&1&&n->type<=N_MORPH&&chtype(o.id)<=N_MORPH&&chtype(o.id)){n->id=o.id;n->type=chtype(o.id);n->rec=(const u32*)(cdata+tb[o.id*2+1]);n->placef=fr;}else if(f&1&&n->id!=o.id){o.f|=0;if(!(f&8))o.m=n->m,o.f|=8;if(!(f&32))o.cx=n->cx,o.f|=32;if(!o.name)o.name=n->name;place(p,&o);return;}apply(n,&o);}else if(f&1)place(p,&o);}}
static void frameops(Node*n,int fr,int disp,int acts){const u8*p=ops+n->frm[fr-1],*e=ops+n->frm[fr];u16 g=n->gen;while(p<e){int l=*(u16*)(p+2)*4;switch(p[0]){
 case 1:if(disp)doplace(n,p,fr);break; case 2:if(disp){Node*k=atdepth(n,*(u16*)(p+4));if(k)nremove(k);}break;
 case 3:if(acts)qpush(n,*(u32*)(p+4),0);break;
 case 4:if(acts){int id=*(u16*)(p+4),f=p[1];if(chtype(id)==5){int s=*(const u32*)(cdata+tb[id*2+1]);if(f&32){extern void snd_stopid(int);snd_stopid(s);}else{extern int snd_playing(int);const u32*w=(const u32*)(p+8);if(!(f&16&&snd_playing(s)))a_play(s,w[0],1,w[1],w[2],w+4,w[3]);}}}break;
 case 5:if(acts)a_play(*(u16*)(p+4),1,1,0,0,0,0);break;}p+=l;if(n->gen!=g)return;}}
static void gotof(Node*n,int fr,int stop);
static void advance(Node*n){if(n->cur<n->total){n->cur++;frameops(n,n->cur,1,1);}else if(n->total>1)gotof(n,1,0);}
static Place*gp;static int gpcap;
static void gotof(Node*n,int fr,int stop){if(n->type!=N_SPRITE)return;n->playing=!stop;if(!n->total)return;if(fr<1)fr=1;if(fr>n->total)fr=n->total;if(fr==n->cur)return;int rew=fr<n->cur,from=n->cur+1;u16 g=n->gen;
 if(rew){from=1;for(Node*k=n->kids,*x;k;k=x){x=k->next;if(k->depth<SDEPTH&&k->placef>fr)nremove(k);}}
 static int busy;Place*G;int cap=512,c=0;if(!busy){if(!gp)gp=malloc(sizeof(Place)*cap);G=gp;}else G=malloc(sizeof(Place)*cap);busy++;
 for(int f=from;f<=fr;f++){const u8*p=ops+n->frm[f-1],*e=ops+n->frm[f];while(p<e){int l=*(u16*)(p+2)*4;if(p[0]==1){int d=*(u16*)(p+4),i;for(i=0;i<c;i++)if(G[i].depth==d&&G[i].f!=255)break;if(i==c||(p[1]&3)==1){if(i<c)G[i].f=255;i=c;if(c<cap)c++;else break;memset(&G[i],0,sizeof(Place));G[i].m=ID;G[i].cx=CID;G[i].frame=f;}else if(p[1]&1)G[i].frame=f;rdplace(p,&G[i]);}
  else if(p[0]==2){int d=*(u16*)(p+4);for(int i=0;i<c;i++)if(G[i].depth==d)G[i].f=255;if(!rew){Node*k=atdepth(n,d);if(k)nremove(k);}}p+=l;}}
 n->cur=fr;
 for(int pass=0;pass<2;pass++){for(int i=0;i<c&&n->gen==g;i++){Place*o=&G[i];if(o->f==255||(o->frame<fr)!=(pass==0))continue;Node*k=atdepth(n,o->depth);
   if(k&&(!(o->f&1)||rew)){if(o->f&1&&k->id!=o->id){if(k->type<=N_MORPH&&chtype(o->id)<=N_MORPH&&chtype(o->id)){k->id=o->id;k->type=chtype(o->id);k->rec=(const u32*)(cdata+tb[o->id*2+1]);}else{place(n,o);continue;}}if(rew&&!k->xfs){if(!(o->f&32)&&k->hascx){k->cx=CID;}if(!(o->x&4))k->fx=0;}apply(k,o);}
   else if(o->f&1)place(n,o);}
  if(!pass&&n->gen==g)frameops(n,fr,0,1);}
 busy--;if(G!=gp)free(G);}
static void rframe(Node*n){if(n->type!=N_SPRITE)return;if(!n->inited){n->inited=1;event(n,1);}else event(n,2);if(n->playing)advance(n);}
static int label(Node*n,u32 s){const u32*l=n->rec+2+n->total+1;for(u32 i=0;i<n->rec[1];i++)if(l[i*2]==s)return l[i*2+1]+1;return 0;}
static int frameof(Node*n,Val v){if(v.t==T_STR){int f=n->type==N_SPRITE&&n->rec?label(n,v.u):0;if(f)return f;float x=tn(v);return isnan(x)?0:(int)x;}float x=tn(v);return isnan(x)?0:(int)x;}
static void gotov(Node*n,Val v,int stop){if(n->type!=N_SPRITE)return;if(n==arena){n->playing=1;return;}int f=frameof(n,v);if(f>0)gotof(n,f,stop);}
/* ---------- geometry */
static void mmul(Mat*o,const Mat*p,const Mat*k){Mat r;r.a=p->a*k->a+p->c*k->b;r.b=p->b*k->a+p->d*k->b;r.c=p->a*k->c+p->c*k->d;r.d=p->b*k->c+p->d*k->d;r.x=p->a*k->x+p->c*k->y+p->x;r.y=p->b*k->x+p->d*k->y+p->y;*o=r;}
typedef struct{float x0,y0,x1,y1;}Box; static const Box BE={1e9f,1e9f,-1e9f,-1e9f};
static void bxadd(Box*b,const Mat*m,const float*r){for(int i=0;i<4;i++){float x=r[i&1?2:0],y=r[i&2?3:1],X=m->a*x+m->c*y+m->x,Y=m->b*x+m->d*y+m->y;if(X<b->x0)b->x0=X;if(X>b->x1)b->x1=X;if(Y<b->y0)b->y0=Y;if(Y>b->y1)b->y1=Y;}}
static void bnd(Node*n,const Mat*m,Box*b){switch(n->type){case N_SHAPE:bxadd(b,m,(const float*)n->rec+2);break;case N_MORPH:bxadd(b,m,(const float*)n->rec+1);break;case N_EDIT:bxadd(b,m,(const float*)n->rec);break;default:for(Node*k=n->kids;k;k=k->next){Mat w;mmul(&w,m,&k->m);bnd(k,&w,b);}}}
static void cbnd(int id,const Mat*m,Box*b,int d){int t=chtype(id);const u32*r=(const u32*)(cdata+tb[id*2+1]);if(t==N_SHAPE)bxadd(b,m,(const float*)r+2);else if(t==N_MORPH)bxadd(b,m,(const float*)r+1);else if(t==N_EDIT)bxadd(b,m,(const float*)r);else if(t==N_SPRITE&&d<8&&r[0]){const u8*p=ops+r[2],*e=ops+r[3];while(p<e){if(p[0]==1&&p[1]&1){Place o;memset(&o,0,sizeof o);o.m=ID;rdplace(p,&o);Mat w;mmul(&w,m,&o.m);cbnd(o.id,&w,b,d+1);}p+=*(u16*)(p+2)*4;}}}
static void world(Node*n,Mat*m){*m=n->m;for(Node*p=n->par;p;p=p->par)mmul(m,&p->m,m);}
static Box wbox(Node*n){Mat m;world(n,&m);Box b=BE;bnd(n,&m,&b);return b;}
static void polar(Node*n){if(n->polar)return;n->polar=1;n->sx=sqrtf(n->m.a*n->m.a+n->m.b*n->m.b);n->sy=sqrtf(n->m.c*n->m.c+n->m.d*n->m.d);if(n->m.a*n->m.d-n->m.b*n->m.c<0)n->sy=-n->sy;n->rot=atan2f(n->m.b,n->m.a);}
static void unpolar(Node*n){float c=cosf(n->rot),s=sinf(n->rot);n->m.a=c*n->sx;n->m.b=s*n->sx;n->m.c=-s*n->sy;n->m.d=c*n->sy;}
/* ---------- properties */
static Val getprop(Node*n,u32 k){switch(k){case S__x:return num(n->m.x);case S__y:return num(n->m.y);case S__xscale:polar(n);return num(n->sx*100);case S__yscale:polar(n);return num(n->sy*100);case S__rotation:polar(n);return num(n->rot*57.29578f);case S__currentframe:return num(n->cur);case S__totalframes:case S__framesloaded:return num(n->total);case S__alpha:return num(n->cx.m[3]*100);case S__visible:return bol(n->visible);case S__name:return vs(n->name);case S__target:return vs(ts(vc(n)));
 case S__width:case S__height:{Box b=BE;bnd(n,&n->m,&b);if(b.x1<b.x0)return num(0);return num(k==S__width?b.x1-b.x0:b.y1-b.y0);}case S__quality:return vs(sid("HIGH"));case S__url:return vs(sid("file://psp"));}return num(0);}
static void setprop(Node*n,u32 k,Val v){float f=tn(v);if(k==S__visible){n->visible=truth(v);return;}if(isnan(f)||isinf(f))return;switch(k){case S__x:n->m.x=f;break;case S__y:n->m.y=f;break;case S__xscale:polar(n);n->sx=f/100;unpolar(n);break;case S__yscale:polar(n);n->sy=f/100;unpolar(n);break;case S__rotation:polar(n);n->rot=f/57.29578f;unpolar(n);break;case S__alpha:n->cx.m[3]=f/100;n->hascx=1;break;
 case S__width:case S__height:{float w=getprop(n,k).n;if(w>0){polar(n);if(k==S__width)n->sx*=f/w;else n->sy*=f/w;unpolar(n);}break;}default:return;}n->xfs=1;}
/* ---------- member access */
static Tab builtins;
static Val*varp(Node*n,u32 k){return tget(&n->vars,k);}
static Val nget(Node*n,u32 k){if(ISPROP(k))return getprop(n,k);if(k==S__root)return vc(ver<7&&arena?arena:root);if(k==S__parent)return vc(n->par);if(k==S_this)return vc(n);Val*v=tget(&n->vars,k);if(v)return *v;v=tget(&n->ch,k);if(v&&cl(*v))return *v;return UND;}
static Val getmem(Val o,u32 k){Node*n;switch(o.t){case T_CLIP:n=cl(o);if(!n)return UND;return nget(n,k);case T_OBJ:{Obj*b=o.o;if(b->kind==O_ARRAY){if(k==S_length)return num(b->a.n);const char*s=str[k];if(*s>='0'&&*s<='9'){int i=atoi(s);return i<b->a.n?b->a.v[i]:UND;}}Val*v=tget(&b->t,k);return v?*v:UND;}case T_STR:if(k==S_length)return num(strlen(str[o.u]));break;case T_BI:if(o.u==S_Math&&k==S_PI)return num(3.14159265f);break;}return UND;}
static void nset(Node*n,u32 k,Val v){if(ISPROP(k))setprop(n,k,v);else *tset(&n->vars,k)=v;}
static void setmem(Val o,u32 k,Val v){if(o.t==T_CLIP){Node*n=cl(o);if(n){if(n->type==N_EDIT&&k==S_text&&n->rec[6]&&n->par)nset(n->par,n->rec[6],v);else nset(n,k,v);}}else if(o.t==T_OBJ){Obj*b=o.o;if(b->kind==O_ARRAY){const char*s=str[k];if(*s>='0'&&*s<='9'){int i=atoi(s);if(i<4096){if(i>=b->a.cap){int c=i+8;b->a.v=realloc(b->a.v,c*sizeof(Val));for(int j=b->a.cap;j<c;j++)b->a.v[j]=UND;b->a.cap=c;}b->a.v[i]=v;if(i>=b->a.n)b->a.n=i+1;}return;}}*tset(&b->t,k)=v;}}
#define RT (ver<7&&arena?arena:root)
typedef struct{Tab*loc;Node*tgt,*base;Val self;Val*reg;}Env;
static Val getvar(Env*e,u32 k){const char*s=str[k];if(!ISPROP(k)&&strpbrk(s,".:/")){char b[256];strncpy(b,s,255);b[255]=0;Val c=UND;int first=1;char*p=b;if(*p=='/'){c=vc(RT);first=0;p++;}for(char*t=strtok(p,".:/");t;t=strtok(0,".:/")){u32 i=!strcmp(t,"..")?S__parent:sid(t);if(first){if(i==S__root)c=vc(RT);else c=e->tgt?nget(e->tgt,i):UND;first=0;}else c=getmem(c,i);}return c;}
 if(e->loc){Val*v=tget(e->loc,k);if(v)return *v;}if(k==S_this)return e->self;if(k==S__global)return vo(gobj);if(e->tgt){Val v=nget(e->tgt,k);if(v.t!=T_UNDEF)return v;if(tget(&e->tgt->vars,k))return v;}
 if(e->tgt!=e->base&&e->base){Val v=nget(e->base,k);if(v.t!=T_UNDEF)return v;}Val*v=tget(&gobj->t,k);if(v)return *v;v=tget(&builtins,k);if(v)return *v;return UND;}
static void setvar(Env*e,u32 k,Val v){const char*s=str[k];if(!ISPROP(k)&&strpbrk(s,".:/")){char b[256];strncpy(b,s,255);b[255]=0;char*l=0;for(char*p=b;*p;p++)if(strchr(".:/",*p))l=p;*l=0;Val o=*b?getvar(e,sid(b)):vc(root);setmem(o,sid(l+1),v);return;}if(e->loc){Val*x=tget(e->loc,k);if(x){*x=v;return;}}if(e->tgt)nset(e->tgt,k,v);}
static Node*target(Env*e,Val v){if(v.t==T_CLIP)return cl(v);if(v.t==T_STR){if(!v.u)return e->base;return cl(getvar(e,v.u));}return 0;}
/* ---------- calls */
static Val exec(u32 off,Env*e); static Val callfn(Obj*f,Val self,Val*a,int n);
static u32 rs=12345; static u32 rnd(void){rs^=rs<<13;rs^=rs>>17;rs^=rs<<5;return rs;}
static u8 savebuf[4096];
static void so_flush(Obj*d){int o=4;u32 c=0;for(int i=0;i<d->t.cap;i++){Ent*e=&d->t.e[i];if(!e->k||e->k==~0u||e->v.t!=T_NUM)continue;int l=strlen(str[e->k])+1;if(o+l+4>4096)break;memcpy(savebuf+o,str[e->k],l);o+=l;memcpy(savebuf+o,&e->v.n,4);o+=4;c++;}memcpy(savebuf,&c,4);p_save(savebuf,o);}
static void so_load(Obj*d){int n=p_load(savebuf,4096);if(n<4)return;u32 c;memcpy(&c,savebuf,4);int o=4;while(c--&&o<n){const char*s=(char*)savebuf+o;int l=strnlen(s,n-o)+1;if(o+l+4>n)return;o+=l;float f;memcpy(&f,savebuf+o,4);o+=4;*tset(&d->t,sid(s))=num(f);}}
static Node*attach(Node*p,int id,u32 name,int depth){depth&=0x1fffff;Node*o=atdepth(p,depth+SDEPTH);if(o)nremove(o);Node*n;if(id>=0){n=inst(id);}else{n=nnew(N_SPRITE);if(n){n->total=0;n->xn=xlist;xlist=n;}}if(!n)return 0;n->depth=depth+SDEPTH;n->name=name;link_(p,n);if(n->type==N_SPRITE)rframe(n);else if(n->type==N_BUTTON)setbtn(n,1);return n;}
static int findexp(u32 s){int a=0,b=nexp-1;while(a<=b){int m=(a+b)/2;if(expo[m*2]==s)return expo[m*2+1];if(expo[m*2]<s)a=m+1;else b=m-1;}return -1;}
static Val newobj(u32 k,Val*a,int n){Obj*o=mko(k==S_Sound?O_SOUND:k==S_Array?O_ARRAY:O_PLAIN);if(k==S_Sound){o->s.snd=-1;o->s.vol=1;o->s.gain=1;}return vo(o);}
#define A(i) ((i)<n?a[i]:UND)
static Val method(Env*e,Val o,u32 k,Val*a,int n){
 if(o.t==T_CLIP){Node*c=cl(o);if(!c)return UND;switch(k){
  case S_play:c->playing=1;return UND;case S_stop:c->playing=0;return UND;
  case S_gotoAndStop:gotov(c,A(0),1);return UND;case S_gotoAndPlay:gotov(c,A(0),0);return UND;
  case S_nextFrame:if(c->cur<c->total)gotof(c,c->cur+1,1);else c->playing=0;return UND;case S_prevFrame:if(c->cur>1)gotof(c,c->cur-1,1);else c->playing=0;return UND;
  case S_hitTest:{Box b=wbox(c);if(n>=2){float x=tn(a[0]),y=tn(a[1]);return bol(x>=b.x0&&x<=b.x1&&y>=b.y0&&y<=b.y1);}Node*d=target(e,A(0));if(!d)return bol(0);if(b.x1<b.x0)return bol(0);Box r=wbox(d);return bol(r.x1>=r.x0&&b.x0<=r.x1&&r.x0<=b.x1&&b.y0<=r.y1&&r.y0<=b.y1);}
  case S_attachMovie:{int id=findexp(ts(A(0)));if(id<0){p_log("attach? %s\n",str[ts(A(0))]);return UND;}return vc(attach(c,id,ts(A(1)),(int)tn(A(2))));}
  case S_createEmptyMovieClip:return vc(attach(c,-1,ts(A(0)),(int)tn(A(1))));
  case S_removeMovieClip:if(c->depth>=SDEPTH)nremove(c);return UND;
  case S_getBytesLoaded:case S_getBytesTotal:return num(1000);case S_getDepth:return num(c->depth-SDEPTH);
  case S_swapDepths:{Node*p=c->par;if(!p)return UND;int d;Node*x;if(A(0).t==T_CLIP){x=cl(A(0));d=x?x->depth:c->depth;}else{d=(int)tn(A(0))+SDEPTH;x=atdepth(p,d);}int od=c->depth;unlink_(c);if(x&&x!=c){unlink_(x);x->depth=od;link_(p,x);}c->depth=d;link_(p,c);return UND;}
  }Val f=nget(c,k);if(f.t==T_OBJ&&f.o->kind==O_FUNC)return callfn(f.o,o,a,n);return UND;}
 if(o.t==T_BI){switch(o.u){
  case S_Key:if(k==S_isDown){int c=(int)tn(A(0));return bol(c>=0&&c<256&&keys[c]);}return bol(0);
  case S_Math:{float x=tn(A(0));switch(k){case S_random:return num((rnd()&0xffffff)/16777216.f);case S_floor:return num(floorf(x));case S_abs:return num(fabsf(x));case S_round:return num(floorf(x+.5f));case S_ceil:return num(ceilf(x));case S_sin:return num(sinf(x));case S_cos:return num(cosf(x));case S_sqrt:return num(sqrtf(x));case S_atan2:return num(atan2f(x,tn(A(1))));case S_min:return num(fminf(x,tn(A(1))));case S_max:return num(fmaxf(x,tn(A(1))));}return UND;}
  case S_SharedObject:if(k==S_getLocal){static Obj*so;if(!so){so=mko(O_PLAIN);Obj*d=mko(O_PLAIN);so_load(d);*tset(&so->t,S_data)=vo(d);}return vo(so);}return UND;}return UND;}
 if(o.t==T_OBJ){Obj*b=o.o;if(b->kind==O_SOUND)switch(k){
   case S_attachSound:{u32 nm=ts(A(0));if(stagemusic&&!strcmp(str[nm],"levelmusic1")){nm=sid(stagemusic);b->s.gain=stagegain;}int id=findexp(nm);if(id>=0&&chtype(id)==5)b->s.snd=*(const u32*)(cdata+tb[id*2+1]);else p_log("sound? %s\n",str[ts(A(0))]);return UND;}
   case S_start:if(b->s.snd>=0){float l=tn(A(1));b->s.voice=a_play(b->s.snd,isnan(l)||l<1?1:(int)l,b->s.vol*b->s.gain,0,0,0,0);}return UND;
   case S_setVolume:b->s.vol=tn(A(0))/100;if(b->s.vol<0||isnan(b->s.vol))b->s.vol=0;if(b->s.voice)a_vol(b->s.voice,b->s.vol*b->s.gain);return UND;case S_getVolume:return num(b->s.vol*100);case S_stop:if(b->s.voice)a_stop(b->s.voice);b->s.voice=0;return UND;}
  if(b->kind==O_ARRAY){if(k==S_push){char t[12];sprintf(t,"%d",b->a.n);setmem(o,sid(t),A(0));return num(b->a.n);}if(k==S_pop)return b->a.n?b->a.v[--b->a.n]:UND;}
  if(k==S_flush){Val*d=tget(&b->t,S_data);if(d&&d->t==T_OBJ)so_flush(d->o);return bol(1);}
  Val*f=tget(&b->t,k);if(f&&f->t==T_OBJ&&f->o->kind==O_FUNC)return callfn(f->o,o,a,n);}
 return UND;}
static Val func(Env*e,u32 k,Val*a,int n){switch(k){case S_removeMovieClip:{Node*c=target(e,n?A(0):vc(e->tgt));if(c&&c->depth>=SDEPTH)nremove(c);return UND;}case S_stopAllSounds:if(ver>=7)a_stopall();return UND;case S_int:return num((int)tn(A(0)));}
 Val f=getvar(e,k);if(f.t==T_OBJ&&f.o->kind==O_FUNC)return callfn(f.o,vc(e->tgt),a,n);if(e->tgt)return method(e,vc(e->tgt),k,a,n);return UND;}
/* ---------- interpreter */
static Val stk[2048];static int sp;static int depthc;
#define PUSH(v) (stk[sp++]=(v))
#define POP() (sp>0?stk[--sp]:UND)
static Val callfn(Obj*f,Val self,Val*a,int n){if(depthc>40)return UND;Val args[16];if(n>16)n=16;for(int i=0;i<n;i++)args[i]=a[i];Tab loc={0};Val regs[32];for(int i=0;i<32;i++)regs[i]=UND;Node*b=&pool[f->f.clip&0xffff];if(b->gen!=(f->f.clip>>16))b=root;Env e={&loc,b,b,self,regs};u32 fl=f->f.fl;int r=1;if(f->f.nr){if(fl&1)regs[r++]=self;if(fl&4)regs[r++]=UND;if(fl&16)regs[r++]=UND;if(fl&64)regs[r++]=vc(root);if(fl&128)regs[r++]=vc(b->par);if(fl&256)regs[r++]=vo(gobj);}
 for(int i=0;i<f->f.np;i++){u32 p=f->f.ps[i];Val v=i<n?args[i]:UND;if(p>>24)regs[(p>>24)&31]=v;else *tset(&loc,p&0xffffff)=v;}depthc++;Val r_=exec(f->f.off,&e);depthc--;tfree(&loc);return r_;}
static Val exec(u32 off,Env*e){const u32*pc=code+off;Val regs[4]={UND,UND,UND,UND};if(!e->reg)e->reg=regs;int sp0=sp;int over=ver;u32 lim=0;
 for(;;){u32 w=*pc++;s32 arg=(s32)w>>8;u32 ua=w>>8;pf_ops++;if(++lim>400000){p_log("runaway script %u\n",off);sp=sp0;ver=over;return UND;}if(sp>2000){p_log("stack\n");sp=sp0;ver=over;return UND;}
 switch(w&255){
 case OP_END:sp=sp0;ver=over;return UND; case OP_CAST:ver=arg;break;
 case OP_STOP_:if(e->tgt)e->tgt->playing=0;break;case OP_PLAY:if(e->tgt)e->tgt->playing=1;break;
 case OP_NEXTF:if(e->tgt&&e->tgt->cur<e->tgt->total)gotof(e->tgt,e->tgt->cur+1,1);break;case OP_PREVF:if(e->tgt&&e->tgt->cur>1)gotof(e->tgt,e->tgt->cur-1,1);break;
 case OP_STOPSND:if(ver>=7)a_stopall();break;
#define BIN(x) {Val b=POP(),a=POP();PUSH(x);break;}
 case OP_ADD:BIN(num(tn(a)+tn(b)))case OP_SUB:BIN(num(tn(a)-tn(b)))case OP_MUL:BIN(num(tn(a)*tn(b)))case OP_DIV:BIN(num(tn(a)/tn(b)))case OP_MOD:BIN(num(fmodf(tn(a),tn(b))))
 case OP_EQ1:BIN(bol(tn(a)==tn(b)))case OP_LT1:BIN(bol(tn(a)<tn(b)))case OP_AND:BIN(bol(truth(a)&&truth(b)))case OP_OR:BIN(bol(truth(a)||truth(b)))
 case OP_NOT:{Val a=POP();PUSH(bol(!truth(a)));break;}case OP_STREQ:BIN(bol(ts(a)==ts(b)))case OP_STRLEN:{Val a=POP();PUSH(num(strlen(str[ts(a)])));break;}
 case OP_SUBSTR:{int c=(int)tn(POP()),i=(int)tn(POP());const char*s=str[ts(POP())];char b[128];int l=strlen(s);if(i<1)i=1;i--;if(i>l)i=l;if(c<0||c>l-i)c=l-i;if(c>127)c=127;memcpy(b,s+i,c);b[c]=0;PUSH(vs(sid(b)));break;}
 case OP_POP:(void)POP();break;case OP_TOINT:{Val a=POP();float f=tn(a);PUSH(num(isnan(f)?0:(int)f));break;}
 case OP_GETVAR:{Val a=POP();PUSH(getvar(e,ts(a)));break;}case OP_GETVARS:PUSH(getvar(e,ua));break;case OP_GETROOT:PUSH(vc(RT));break;
 case OP_GETROOTMEM:PUSH(nget(RT,ua));break;case OP_GETMEMS:stk[sp-1]=getmem(stk[sp-1],ua);break;case OP_GETMEM:{Val k=POP();Val o=POP();PUSH(getmem(o,ts(k)));break;}
 case OP_SETVAR:{Val v=POP();Val k=POP();setvar(e,ts(k),v);break;}case OP_SETMEM:{Val v=POP(),k=POP(),o=POP();setmem(o,ts(k),v);break;}
 case OP_SETTGT:if(!ua)e->tgt=e->base;else e->tgt=target(e,vs(ua));break;case OP_SETTGT2:{Val v=POP();e->tgt=target(e,v);break;}
 case OP_CONCAT:{Val b=POP(),a=POP();u32 x=ts(a),y=ts(b);char t[512];snprintf(t,512,"%s%s",str[x],str[y]);PUSH(vs(sid(t)));break;}
 case OP_GETPROP:{int i=(int)tn(POP());Node*n=target(e,POP());PUSH(n?getprop(n,S__x+i):UND);break;}case OP_SETPROP:{Val v=POP();int i=(int)tn(POP());Node*n=target(e,POP());if(n)setprop(n,S__x+i,v);break;}
 case OP_CLONE:POP();POP();POP();break;case OP_REMOVE:{Node*n=target(e,POP());if(n&&n->depth>=SDEPTH)nremove(n);break;}
 case OP_TRACE:POP();break;case OP_STARTDRAG:POP();POP();if(truth(POP())){POP();POP();POP();POP();}break;case OP_ENDDRAG:break;
 case OP_STRLT:BIN(bol(strcmp(str[ts(a)],str[ts(b)])<0))case OP_STRGT:BIN(bol(strcmp(str[ts(a)],str[ts(b)])>0))
 case OP_RANDOM:{int m=(int)tn(POP());PUSH(num(m>0?rnd()%m:0));break;}case OP_GETTIMER:PUSH(num(p_time()));break;
 case OP_DELETE:{Val k=POP(),o=POP();Node*n=cl(o);if(n)tdel(&n->vars,ts(k));else if(o.t==T_OBJ)tdel(&o.o->t,ts(k));PUSH(bol(1));break;}case OP_DELETE2:{Val k=POP();if(e->tgt)tdel(&e->tgt->vars,ts(k));PUSH(bol(1));break;}
 case OP_DEFLOCAL:{Val v=POP(),k=POP();if(e->loc)*tset(e->loc,ts(k))=v;else if(e->tgt)nset(e->tgt,ts(k),v);break;}case OP_DEFLOCAL2:{Val k=POP();u32 s=ts(k);if(e->loc)tset(e->loc,s);else if(e->tgt)tset(&e->tgt->vars,s);break;}
 case OP_CALLF:{Val k=POP();int n=(int)tn(POP());Val a[16];for(int i=0;i<n;i++){Val v=POP();if(i<16)a[i]=v;}PUSH(func(e,ts(k),a,n>16?16:n));break;}
 case OP_CALLM:case OP_CALLMS:{u32 k;if((w&255)==OP_CALLMS)k=ua;else k=ts(POP());Val o=POP();int n=(int)tn(POP());Val a[16];for(int i=0;i<n;i++){Val v=POP();if(i<16)a[i]=v;}if(n>16)n=16;
   if(!k&&o.t==T_OBJ&&o.o->kind==O_FUNC)PUSH(callfn(o.o,vc(e->tgt),a,n));else PUSH(method(e,o,k,a,n));break;}
 case OP_RETURN:{Val v=POP();sp=sp0;ver=over;return v;}
 case OP_NEW:{Val k=POP();int n=(int)tn(POP());for(int i=0;i<n;i++)POP();PUSH(newobj(ts(k),0,0));break;}case OP_NEWM:{Val k=POP();POP();int n=(int)tn(POP());for(int i=0;i<n;i++)POP();PUSH(newobj(ts(k),0,0));break;}
 case OP_INITARR:{int n=(int)tn(POP());Obj*o=mko(O_ARRAY);o->a.v=calloc(n+1,sizeof(Val));o->a.cap=n+1;for(int i=0;i<n;i++)o->a.v[i]=POP();o->a.n=n;PUSH(vo(o));break;}
 case OP_INITOBJ:{int n=(int)tn(POP());Obj*o=mko(O_PLAIN);for(int i=0;i<n;i++){Val v=POP(),k=POP();*tset(&o->t,ts(k))=v;}PUSH(vo(o));break;}
 case OP_TYPEOF:{Val a=POP();static const u16 T[]={S_undefined,S_null,S_boolean,S_number,S_string,S_movieclip,S_object,S_object};PUSH(vs(a.t==T_OBJ&&a.o->kind==O_FUNC?S_function:T[a.t]));break;}
 case OP_TARGETPATH:{Val a=POP();PUSH(vs(ts(a)));break;}
 case OP_ENUM:case OP_ENUM2:{Val o=POP();if((w&255)==OP_ENUM)o=getvar(e,ts(o));PUSH(((Val){T_NULL,{0}}));Tab*t=0;Node*n=cl(o);if(n){for(Node*k=n->kids;k;k=k->next)if(k->name)PUSH(vs(k->name));t=&n->vars;if(n==root)t=0;}else if(o.t==T_OBJ)t=&o.o->t;if(t)for(int i=0;i<t->cap&&sp<1900;i++)if(t->e[i].k&&t->e[i].k!=~0u)PUSH(vs(t->e[i].k));break;}
 case OP_ADD2:{Val b=POP(),a=POP();if(a.t==T_NUM&&b.t==T_NUM){a.n+=b.n;PUSH(a);}else if(a.t==T_STR||b.t==T_STR){u32 x=ts(a),y=ts(b);char t[512];snprintf(t,512,"%s%s",str[x],str[y]);PUSH(vs(sid(t)));}else PUSH(num(tn(a)+tn(b)));break;}
 case OP_LT:BIN(a.t==T_STR&&b.t==T_STR?bol(strcmp(str[a.u],str[b.u])<0):bol(tn(a)<tn(b)))case OP_GT:BIN(a.t==T_STR&&b.t==T_STR?bol(strcmp(str[a.u],str[b.u])>0):bol(tn(a)>tn(b)))
 case OP_EQ:BIN(bol(veq(a,b)))case OP_SEQ:BIN(bol(a.t==b.t&&veq(a,b)))
 case OP_TONUM:{Val a=POP();PUSH(num(tn(a)));break;}case OP_TOSTR:{Val a=POP();PUSH(vs(ts(a)));break;}
 case OP_DUP:{Val a=POP();PUSH(a);PUSH(a);break;}case OP_SWAP:{Val b=POP(),a=POP();PUSH(b);PUSH(a);break;}
 case OP_INC:{Val a=POP();PUSH(num(tn(a)+1));break;}case OP_DEC:{Val a=POP();PUSH(num(tn(a)-1));break;}
 case OP_BAND:BIN(num((s32)tn(a)&(s32)tn(b)))case OP_BOR:BIN(num((s32)tn(a)|(s32)tn(b)))case OP_BXOR:BIN(num((s32)tn(a)^(s32)tn(b)))case OP_SHL:BIN(num((s32)tn(a)<<((s32)tn(b)&31)))case OP_SHR:BIN(num((s32)tn(a)>>((s32)tn(b)&31)))case OP_USHR:BIN(num((u32)(s32)tn(a)>>((s32)tn(b)&31)))
 case OP_INSTOF:BIN(((void)a,(void)b,bol(0)))case OP_EXTENDS:POP();POP();break;
 case OP_GOTOF:if(e->tgt)gotof(e->tgt,ua+1,1);break;case OP_GOTOLAB:if(e->tgt)gotov(e->tgt,vs(ua),1);break;case OP_GOTOF2:{u32 bias=*pc++;(void)bias;Val v=POP();if(e->tgt)gotov(e->tgt,v,!ua);break;}
 case OP_SETREG:if(sp)e->reg[ua&(e->reg==regs?3:31)]=stk[sp-1];break;case OP_PUSHREG:PUSH(e->reg[ua&(e->reg==regs?3:31)]);break;
 case OP_GETURL2:POP();POP();break;
 case OP_DEFUNC:{Obj*f=mko(O_FUNC);f->f.np=pc[0]&255;f->f.nr=pc[0]>>8&255;f->f.fl=pc[0]>>16;f->f.off=pc[1];f->f.ps=pc+2;f->f.clip=e->base?((u32)(e->base-pool)|(u32)e->base->gen<<16):0;pc+=2+f->f.np;if(ua){if(e->loc)*tset(e->loc,ua)=vo(f);else if(e->tgt)*tset(&e->tgt->vars,ua)=vo(f);}else PUSH(vo(f));break;}
 case OP_JMP:pc+=arg-1;break;case OP_JF:{Val a=POP();/* AVM1 If: branch when true */if(truth(a))pc+=arg-1;break;}case OP_JNF:{Val a=POP();if(!truth(a))pc+=arg-1;break;}
 case OP_PUSHI:PUSH(num(arg));break;case OP_PUSHF:{Val v;v.t=T_NUM;v.u=*pc++;PUSH(v);break;}case OP_PUSHS:PUSH(vs(ua));break;case OP_PUSHNULL:PUSH(((Val){T_NULL,{0}}));break;case OP_PUSHUNDEF:PUSH(UND);break;case OP_PUSHTRUE:PUSH(bol(1));break;case OP_PUSHFALSE:PUSH(bol(0));break;
 default:p_log("op %u?\n",w&255);sp=sp0;ver=over;return UND;}}}
static void runq(void){int guard=0;while(qh!=qt){Act a=q[qh];qh=(qh+1)&4095;if(a.n->gen!=a.gen||a.n->removed)continue;if(++guard>20000){p_log("action storm\n");qh=qt;break;}if(a.fn)callfn(a.fn,vc(a.n),0,0);else{Env e={0,a.n,a.n,vc(a.n),0};exec(a.off,&e);}}}
/* ---------- buttons */
static void setbtn(Node*n,int st){if(n->btn==st)return;n->btn=st;for(Node*k;(k=n->kids);)nremove(k);u32 nr=n->rec[0];const u8*r=(const u8*)(n->rec+2);for(u32 i=0;i<nr;i++,r+=56){const u32*w=(const u32*)r;if(!(w[0]&st))continue;Node*k=inst(w[1]);if(!k)continue;k->depth=w[2];memcpy(&k->m,w+4,24);rdcx((const s16*)(w+10),&k->cx);k->hascx=1;k->fx=w[3];link_(n,k);if(k->type==N_SPRITE)rframe(k);}}
static Box btnbox(Node*n){Mat m;world(n,&m);Box b=BE;u32 nr=n->rec[0];const u8*r=(const u8*)(n->rec+2);for(u32 i=0;i<nr;i++,r+=56){const u32*w=(const u32*)r;if(!(w[0]&8))continue;Mat k,q;memcpy(&k,w+4,24);mmul(&q,&m,&k);cbnd(w[1],&q,&b,0);}return b;}
static void btnev(Node*n,u32 cond){u32 nr=n->rec[0],na=n->rec[1];const u32*a=(const u32*)((const u8*)(n->rec+2)+nr*56);const u32*bs=a+na*2;int z=cond==1?1:cond==2?0:cond==4?2:cond==8?3:-1;if(z>=0&&bs[z]&&chtype(bs[z])==5)a_play(*(const u32*)(cdata+tb[bs[z]*2+1]),1,1,0,0,0,0);for(u32 i=0;i<na;i++)if(a[i*2]&cond)qpush(n->par,a[i*2+1],0);}
static Node*bl[64];static Box bb[64];static int nb;static Node*focus;static u16 fgen;static u8 pk[256];
static void collect(Node*n,float al){if(!n->visible)return;if(n->type==N_BUTTON){if(nb<64&&n->rec[1]&&!(n->id>=3777&&n->id<=3800)){Box b=btnbox(n);if(b.x1>5&&b.x0<715&&b.y1>5&&b.y0<505){u32 nr=n->rec[0];const u32*a=(const u32*)((const u8*)(n->rec+2)+nr*56);int ok=0;for(u32 i=0;i<n->rec[1];i++)if(a[i*2]&0x1fc)ok=1;if(ok){bl[nb]=n;bb[nb++]=b;}}}return;}for(Node*k=n->kids;k;k=k->next)collect(k,al);}
static void keybtn(Node*n,int kc){if(n->type==N_BUTTON){u32 nr=n->rec[0];const u32*a=(const u32*)((const u8*)(n->rec+2)+nr*56);for(u32 i=0;i<n->rec[1];i++)if((a[i*2]>>9&127)==(u32)kc)qpush(n->par,a[i*2+1],0);return;}for(Node*k=n->kids;k;k=k->next)keybtn(k,kc);}
int pf_menu=1;
static Node*contmenu(void);
static void buttons(void){static const u8 vk[]={37,39,38,40,32,13,65,70,68,88,49,50,51,52,53};for(int i=0;i<15;i++){int c=vk[i];if(keys[c]&&!pk[c]){int kc=c==37?1:c==39?2:c==38?14:c==40?15:c>=65?c+32:c;keybtn(root,kc);if(c>=65)keybtn(root,c);}}
 nb=0;Node*last=0;for(Node*k=root->kids;k;k=k->next)last=k;if(root->cur!=8)for(Node*k=last;k&&!nb;k=k->prev)collect(k,1);else{/* in fights only CONTINUE? takes focus: the speaker button must not swallow X */Node*x=contmenu();if(x)collect(x,1);}
 pf_buttons_active=nb&&pf_menu;if(pf_buttons_active){int f=-1;for(int i=0;i<nb;i++)if(bl[i]==focus&&focus->gen==fgen)f=i;if(f<0){f=0;for(int i=0;i<nb;i++)if(bl[i]->id==317||bl[i]->id==4252||bl[i]->id==5748)f=i;}
  int dx=(keys[39]&&!pk[39])-(keys[37]&&!pk[37]),dy=(keys[40]&&!pk[40])-(keys[38]&&!pk[38]);static int mf,moved;if(mf!=root->cur)mf=root->cur,moved=0;if(!moved&&root->cur==4)/* the menu slides in: settle on MEDIUM */for(int i=0;i<nb;i++)if(bl[i]->id==4252)f=i;if(dx||dy){moved=1;float bx=(bb[f].x0+bb[f].x1)/2,by=(bb[f].y0+bb[f].y1)/2,bd=1e9f;int bi=f;for(int i=0;i<nb;i++)if(i!=f){float x=(bb[i].x0+bb[i].x1)/2-bx,y=(bb[i].y0+bb[i].y1)/2-by,al=x*dx+y*dy,ac=fabsf(x*dy)+fabsf(y*dx);if(al>4){float d=al+ac*2.5f;if(d<bd)bd=d,bi=i;}}f=bi;}
  if(bl[f]!=focus||fgen!=bl[f]->gen){if(focus&&focus->gen==fgen&&!focus->removed){setbtn(focus,1);btnev(focus,2);}focus=bl[f];fgen=focus->gen;setbtn(focus,2);btnev(focus,1);}
  if(keys[13]&&!pk[13]){setbtn(focus,4);btnev(focus,4);}if(!keys[13]&&pk[13]&&focus->btn==4){setbtn(focus,2);btnev(focus,8);}}
 else if(focus){if(focus->gen==fgen&&!focus->removed)setbtn(focus,1);focus=0;}
 memcpy(pk,keys,256);}
/* ---------- frame */
static void game_tick(void);
static int frozen(Node*n){if(!frz)return 0;int in=0;for(Node*p=n;p;p=p->par)if(p==arena){in=1;break;}return frz==1?in:!in;}
void pf_tick(void){for(Node*n=xlist;n;n=n->xn)if(!n->removed&&!frozen(n))rframe(n);runq();buttons();runq();game_tick();runq();reap();}
/* ---------- drawing */
static void cmul(Cx*o,const Cx*p,const Cx*k){Cx r;for(int i=0;i<4;i++){r.m[i]=p->m[i]*k->m[i];r.o[i]=p->m[i]*k->o[i]+p->o[i];}*o=r;}
static void tiles(u32 a,u32 n,const Mat*m,const Cx*c){for(u32 i=0;i<n;i++)r_tile(a+i,m,c);}
int pf_ndraw;
static void text(Node*n,const Mat*m,const Cx*c){const float*r=(const float*)n->rec;Val*v=n->rec[6]&&n->par?tget(&n->par->vars,n->rec[6]):0;const char*s=str[v?ts(*v):n->rec[7]];if(v&&v->t==T_UNDEF)s="";const u8*f=fonts+4+n->rec[4]*224*12;float w=0;for(const u8*p=(u8*)s;*p;p++)if(*p>=32)w+=*(const float*)(f+(*p-32)*12+8);int al=n->rec[5];float x=al==1?r[2]-2-w:al==2?(r[0]+r[2]-w)/2:r[0]+2;for(const u8*p=(u8*)s;*p;p++){if(*p<32)continue;const u8*g=f+(*p-32)*12;Mat k=ID,q;k.x=x-0;k.y=r[1]+2;mmul(&q,m,&k);tiles(*(const u32*)g,*(const u32*)(g+4),&q,c);x+=*(const float*)(g+8);}}
void (*pf_viewhook)(Node*,Mat*);
static void draw(Node*n,const Mat*pm,const Cx*pc){if(!n->visible)return;Mat m;Cx c;const Cx*cc=pc;if(n->hascx){cmul(&c,pc,&n->cx);cc=&c;}if(cc->m[3]+cc->o[3]<=.004f)return;mmul(&m,pm,&n->m);pf_ndraw++;
 if(n->fx){tiles(n->fx>>6,n->fx&63,&m,cc);return;}
 switch(n->type){case N_SHAPE:tiles(n->rec[0],n->rec[1],&m,cc);return;case N_MORPH:{u32 k=n->rec[0],b=0;for(u32 i=0;i<k;i++)if(abs((int)n->rec[5+i*3]-(int)n->ratio)<abs((int)n->rec[5+b*3]-(int)n->ratio))b=i;if(k)tiles(n->rec[6+b*3],n->rec[7+b*3],&m,cc);return;}case N_EDIT:text(n,&m,cc);return;}
 Node*mk=0;for(Node*k=n->kids;k;k=k->next){if(mk&&(u32)k->depth>mk->clipd){r_mask_erase();draw(mk,&m,&CID);r_mask_end();mk=0;}if(k->clipd&&k->depth<SDEPTH){if(mk){continue;}mk=k;r_mask_begin();draw(k,&m,&CID);r_mask_use();continue;}draw(k,&m,cc);}
 if(mk){r_mask_erase();draw(mk,&m,&CID);r_mask_end();}}
#include "game.inc"
/* ---------- init */
int pf_init(const void*d){const u32*h=d;if(memcmp(h,"PFR1",4))return -1;const u32*s=h+2;
#define SEC(i) ((const void*)((const u8*)d+s[(i)*3]))
#define CNT(i) (s[(i)*3+2])
 tb=SEC(0);nchar=CNT(0);cdata=SEC(1);str=calloc(NSTR,sizeof(char*));snext=calloc(NSTR,4);shash=calloc(8192,4);const u32*so=SEC(2);const char*sb=SEC(3);nstr=CNT(2);for(u32 i=0;i<nstr;i++){str[i]=sb+so[i];if(i){u32 k=hs(str[i]);snext[i]=shash[k];shash[k]=i;}}
 g_tex=(Tex*)SEC(4);g_ntex=CNT(4);g_snd=(Snd*)SEC(5);g_nsnd=CNT(5);expo=SEC(6);nexp=CNT(6);code=SEC(7);ops=SEC(8);fonts=SEC(9);
 pool=calloc(MAXN,sizeof(Node));for(int i=MAXN-1;i>=0;i--){pool[i].fnext=freel;freel=&pool[i];pool[i].gen=1;}
 gobj=mko(O_PLAIN);static const u16 B[]={S_Key,S_Math,S_Stage,S_SharedObject,S_Sound};for(int i=0;i<5;i++){Val v;v.t=T_BI;v.u=B[i];*tset(&builtins,B[i])=v;}
 root=inst(0);root->isroot=1;rs=p_time()*7+99991;if(!rs)rs=1;return 0;}
void pf_key(int c,int d){keys[c&255]=!!d;}
void pf_setvar(const char*n,float v){nset(root,sid(n),num(v));} void pf_goto(int f){gotof(root,f,1);runq();}
float pf_getvar(const char*p){Env e={0,root,root,vc(root),0};Val v=getvar(&e,sid(p));return v.t==T_CLIP?1:tn(v);}
void pf_stats(char*b,int n){snprintf(b,n,"nodes %d/%d str %u draws %d ops %u root %d",nused,peak,nstr,pf_ndraw,pf_ops,root->cur);}
#ifdef HOSTDBG
static void dmp(Node*n,int d,int mx){if(d>mx)return;printf("%*s%s id%d t%d d%d f%d/%d xy %.0f,%.0f sc %.2f a%.2f mul %.2f,%.2f,%.2f add %.2f,%.2f,%.2f fx%x cd%d v%d\n",d*2,"",str[n->name],n->id,n->type,n->depth,n->cur,n->total,n->m.x,n->m.y,n->m.a,n->cx.m[3],n->cx.m[0],n->cx.m[1],n->cx.m[2],n->cx.o[0],n->cx.o[1],n->cx.o[2],n->fx,n->clipd,n->visible);for(Node*k=n->kids;k;k=k->next)dmp(k,d+1,mx);}
void pf_dump(const char*p,int mx){Env e={0,root,root,vc(root),0};Node*n=cl(getvar(&e,sid(p)));if(n)dmp(n,0,mx);else printf("no %s\n",p);}
#endif
