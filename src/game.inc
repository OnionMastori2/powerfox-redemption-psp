/* ===== Powerfox Redemption: campaign glue =====
   Stages 1-2 = Powerfox 2, 3-5 = Powerfox 3, 6-8 = Powerfox 4. */
static int stage=1,lastf,sub,lastbar,hitcd,dead_t,booted; static Node*proxy;
static Node*kid(Node*n,const char*path){char b[128];strncpy(b,path,127);b[127]=0;for(char*t=strtok(b,".");t&&n;t=strtok(0,".")){Val*v=tget(&n->ch,sid(t));n=v?cl(*v):0;}return n;}
static Node*byid(Node*n,int id){for(Node*k=n->kids;k;k=k->next){if(k->id==id)return k;Node*r=byid(k,id);if(r)return r;}return 0;}
static float rv(const char*k){Val*v=tget(&root->vars,sid(k));return v?tn(*v):0;}
static void playk(Node*n,const char*p){n=n?kid(n,p):0;if(n)n->playing=1;}
static void labk(Node*n,const char*l,int stop){if(n)gotov(n,vs(sid(l)),stop);}
typedef struct{const char*name,*body,*body2;int hit[2];const char*ext[5];}Boss;
static const Boss BOSS[6]={{0},
 {"ZORRO HORSE","pferd.pferd2",0,{6144,0},{"stern","stern2"}},
 {"HANNIBAL","hannibal.hannibal2","soldier",{6546,0},{"pfeil.links.spitze","pfeil.rechts.spitze","pfeil.linksunten.spitze","pfeil.rechtsunten.spitze"}},
 {"MONSTER TOAD","frosch.frosch2",0,{8485,0},{0}},
 {"BARON BOOM","fuhrer.fuhrer2",0,{9302,0},{"fuhrerschuss","fuhrerschussrechts"}},
 {"KILLER BONZAI","bonzai.bonzai2",0,{9977,0},{0}}};
static Node*contmenu(void){Node*x=kid(root,"xgame.ausgang");return x?byid(x,5813):0;}
#define AZ 1.65f
static float AX=-797,AY=-455;
static void boxid(Node*n,int id,const Mat*m,Box*b){for(Node*k=n->kids;k;k=k->next){Mat w;mmul(&w,m,&k->m);if(k->id==id)bnd(k,&w,b);else boxid(k,id,&w,b);}}
static void droparena(void){if(arena){Node*a=arena;arena=0;if(!a->removed)nremove(a);}proxy=0;frz=0;}
static int started,age,ready,skyid;static Mat skym;static Node*skyn;static u16 skgen;static int fxcd;static void startboss(void);
static Node*host(Node*p,const char*what,int depth){char b[16];sprintf(b,"%s%d",what,stage);int id=findexp(sid(b));if(id<0)return 0;Node*n=inst(id);n->depth=depth;n->name=sid("arena");arena=n;link_(p,n);rframe(n);n->playing=0;*tset(&n->vars,sid("difficulty"))=num(2);n->xfs=1;return n;}
static int overlap(Box a,Box b){return a.x1>=a.x0&&b.x1>=b.x0&&a.x0<=b.x1&&b.x0<=a.x1&&a.y0<=b.y1&&b.y0<=a.y1;}
static void hidebg(Node*g){static const char*H[]={"background0","background001","background025","background05","background1","background2","background3","background4","background5","vordergrund2","boden"};for(int i=0;i<11;i++){Node*k=kid(g,H[i]);if(k)k->visible=0;}Node*v=kid(root,"xgame.game2.vordergrund");if(v)v->visible=0;}
static int jingle;
static void music(const char*nm,float v){int id=findexp(sid(nm));if(id<0||chtype(id)!=5)return;int s=*(const u32*)(cdata+tb[id*2+1]);extern int snd_playing(int);if(jingle==s&&snd_playing(s))return;a_stopall();jingle=s;a_play(s,99999,v,0,0,0,0);}
static void showscreen(const char*w){droparena();if(*w=='t')music("musictravel",.57f);else{a_stopall();jingle=-1;}/* versus screens bring their own fanfare */Node*n=host(root,w,1<<24);if(!n)return;n->m.a=n->m.d=480/700.f*1.5f;n->m.y=45;frz=2;for(Node*k=root->kids;k;k=k->next)if(k!=n)k->visible=0;}
static void fight_tick(void){Node*g=kid(root,"game.game2"),*e=g?kid(g,"enemy"):0;if(!e)return;const Boss*B=&BOSS[stage];
 if(!arena){Node*a=host(e,"arena",0);if(!a)return;a->m.a=a->m.d=AZ;a->m.x=AX;a->m.y=AY;proxy=inst(findexp(sid("pfproxy")));proxy->name=sid("player");proxy->depth=1<<20;proxy->xfs=1;link_(a,proxy);rframe(proxy);lastbar=1;dead_t=0;hitcd=0;started=0;age=0;ready=0;Node*sk=a->kids;skyn=0;skyid=sk?sk->id:0;if(sk)skym=sk->m;
  /* the Death Star hangs in front of the old backdrops */Node*ds=kid(g,"deathstar");if(ds&&ds->depth<e->depth){unlink_(ds);ds->depth=e->depth+1;link_(g,ds);}}
 if(rv("bewegung")!=1)ready=1;
 {/* that wish lowers the world: fill the gap above with the top edge of the old sky */Mat m;world(arena,&m);Node*sk=skyn;if(!sk||sk->gen!=skgen||sk->removed){sk=skyn=inst(skyid);if(sk){skgen=sk->gen;sk->depth=0;sk->xfs=1;link_(arena,sk);if(sk->type==N_SPRITE)rframe(sk);}}
  if(sk){Box b=BE;bnd(sk,&skym,&b);float top=(-60-m.y)/m.d;sk->visible=b.y0>top;sk->m=skym;sk->m.b=0;sk->m.d=skym.d*60;sk->m.y=top-(-2-skym.y)*60;}}
 hidebg(g);if(e->cur>=3)e->playing=0;
 Node*bar=kid(root,"xgame.board.enemybar"),*brd=kid(root,"xgame.board");if(brd)*tset(&brd->vars,sid("enemy"))=vs(sid(B->name));
 frz=((rv("bewegung")!=1||!ready)&&!dead_t)?1:0;if(age<1000&&ready)age++;if(!frz&&!started&&age>12){started=1;startboss();}
 Mat aw;world(arena,&aw);Node*h=kid(g,"player.inner.hitter");Box hb=BE;if(h){hb=wbox(h);proxy->m.a=(hb.x1-hb.x0)/aw.a/100;proxy->m.d=(hb.y1-hb.y0)/aw.d/100;proxy->m.x=((hb.x0+hb.x1)/2-aw.x)/aw.a;proxy->m.y=((hb.y0+hb.y1)/2-aw.y)/aw.d;}
 /* boss body -> PF4 hit box */
 Box bb=BE;boxid(arena,B->hit[0],&aw,&bb);Node*e2=kid(e,"enemy2");if(e2){Node*e3=kid(e2,"enemy3");if(e3){e3->visible=0;e3->m.y=-6000;e3->xfs=1;}
  if(bb.x1>bb.x0){Mat ew;world(e,&ew);e2->xfs=1;e2->m.x=(bb.x0+bb.x1)/2-ew.x;e2->m.y=(bb.y0+bb.y1)/2-ew.y;Node*eh=kid(e2,"hit");if(eh){Box z=BE;Mat i2=ID;for(Node*k=eh->kids;k;k=k->next){Mat w;mmul(&w,&i2,&k->m);bnd(k,&w,&z);}float w=z.x1-z.x0,hh=z.y1-z.y0;if(w>0&&hh>0){eh->xfs=1;eh->m.b=eh->m.c=0;eh->m.a=(bb.x1-bb.x0)/w;eh->m.d=(bb.y1-bb.y0)/hh;eh->m.x=-(z.x0+z.x1)/2*eh->m.a;eh->m.y=-(z.y0+z.y1)/2*eh->m.d;}}}}
 /* fox gets hurt */
 int ouch=0;Node*t=kid(proxy,"treffer");if(t&&t->playing&&t->cur){ouch=1;}if(t)t->playing=0;
 if(!frz&&!dead_t)for(int i=0;i<5&&B->ext[i];i++){Node*x=kid(arena,B->ext[i]);if(x&&overlap(hb,wbox(x)))ouch=1;}
 {/* riding a wish: the fox himself is hidden and safe, as in Powerfox 4 */Node*pl=kid(g,"player");if(!pl||pl->cx.m[3]<.99f||frz||rv("vorphase")==1)ouch=0;}
 if(hitcd)hitcd--;else if(ouch&&!dead_t&&rv("bewegung")==1){playk(root,"schaden");hitcd=stage==5?95:50;}
 /* boss gets hurt */
 if(bar){Node*b2=kid(arena,B->body);if(bar->cur>=bar->total&&!dead_t){dead_t=1;frz=0;labk(b2,"tod",0);if(B->body2)labk(kid(arena,B->body2),"tod",1);}
  else if(bar->cur>lastbar&&b2&&!dead_t){b2->playing=1;if(!fxcd){int gun=rv("waffe")>=3;playk(b2,gun?"fire":"blood");fxcd=gun?70:40;}}
  if(fxcd)fxcd--;
  if(bar->cur<lastbar)dead_t=0;lastbar=bar->cur;if(dead_t)dead_t++;}}
static void startboss(void){switch(stage){case 2:*tset(&gobj->t,sid("e"))=num(8);playk(arena,"steuerung");break;case 3:playk(arena,"frosch");break;
 case 4:playk(arena,"fuhrer.fuhrer2.fuhrer3.fuhrer4.man");playk(arena,"fuhrer.fuhrer2.fuhrer3.fuhrer4.man.hinterarm");playk(arena,"lenkung");playk(arena,"fuhrer.fuhrer2.fuhrer3.fuhrer4.reifenrauch");playk(arena,"schusssteuerung");break;case 5:playk(arena,"bonzai");break;}}
static int over(void){return arena&&arena->playing;}
static void setstage(void){static const char*const M[6]={0,"music1","music2","music3","music4","music5"};static const float G[6]={1,.69f,.85f,.85f,.57f,.85f};int f=root->cur,o=stage<=5&&(f==8||f==6);portrait=o?12100+stage:0;stagemusic=o?M[stage]:0;stagegain=o?G[stage]:1;}
static void game_tick(void){int f=root->cur;if(arena&&arena->removed){arena=0;proxy=0;frz=0;}setstage();if(f==8)nset(root,sid("verschieben"),num(75-102));/* Death Star view: 510 lines became 408 */
 if(!booted&&f==1){booted=1;Node*l=kid(root,"ladescreen");if(l)nremove(l);gotof(root,15,1);return;}
 if(f!=lastf){if(f==3||f==4)stage=1;if(f==6&&lastf==8){if(stage<8)stage++;}
  if(f!=8&&f!=6)droparena();
  if(f>9&&f<14&&rv("fortfahren")==0)stage=1;
  if(f==6){droparena();nset(root,sid("level"),num(stage<=5?1:stage-5));if(stage<=5){sub=findexp(sid(stage==3?"travel3":stage==4?"travel4":stage==5?"travel5":"none"))>=0?1:2;showscreen(sub==1?"travel":"vs");}}
  if(f==8){droparena();}lastf=f;}
 if(f==6&&stage<=5&&arena){if(over()||(keys[13]&&!pk[13])){if(sub==1){sub=2;showscreen("vs");}else{droparena();gotof(root,8,1);lastf=8;}}}
 
 if(f==3){Node*t=byid(root,324),*x=t&&t->cur>=t->total?byid(t,291):0;if(x&&!x->xfs){x->m.y+=26;x->xfs=1;Node*b=byid(t,319);if(b){b->m.x+=62;b->xfs=1;}if(!focus)for(int i=0;i<nb;i++)if(bl[i]->id==317){focus=bl[i];fgen=focus->gen;}}}
 if(f==8&&stage<=5)fight_tick();}
/* ---------- view: fights fill the 480x272 screen and follow the fox, HUD pinned; menus are shown whole */
static float camy=-1; static int paused; static Node*pausen;
static void drawkids(Node*n,const Mat*v){Cx c=CID;for(Node*k=n->kids;k;k=k->next)draw(k,v,&c);}
void pf_draw(void){pf_ndraw=0;float s=2/3.f;int f=root->cur;
#ifdef FULLVIEW
 {Mat v={s,0,0,s,0,0};draw(root,&v,&CID);return;}
#endif
 Node*ez=f==8?kid(root,"endszene"):0;if(f!=8||(ez&&ez->cur>1)){camy=-1;Mat v={s,0,0,s,0,0};if(f==6&&arena)v.y=-45*s;else{v.a=v.d=272/510.f;v.x=48;}drawkids(root,&v);if(pf_buttons_active&&f!=5&&f!=7&&f!=6&&focus&&focus->gen==fgen){Box b=btnbox(focus);static Node*xi;if(!xi)xi=inst(3714);Mat k={v.a,0,0,v.d,v.a*(b.x1-14)+v.x,v.d*(b.y1-30)+v.y};if(xi)draw(xi,&k,&CID);}return;}
 float want=70;Node*h=kid(root,"game.game2.player.inner.hitter");if(h){Box b=wbox(h);if(b.x1>b.x0){float t=b.y0-150;want=t<0?0:t>70?70:t;}}if(rv("modus")==5)want=0;camy=camy<0?want:camy+(want-camy)*.15f;
  for(Node*k=root->kids;k;k=k->next){Mat m={s,0,0,s,0,-camy*s};if(k->name==sid("xgame")&&k->visible){Mat wm=m;m.a=m.d=s;m.x=m.y=0;Mat w2;mmul(&w2,&wm,&k->m);Mat w;mmul(&w,&m,&k->m);Cx c=CID;cmul(&c,&CID,&k->cx);for(Node*q=k->kids;q;q=q->next){Mat z=w;const char*nm=str[q->name];if(!strcmp(nm,"speaker"))continue;if(!strcmp(nm,"tastenx"))z.y-=106*s;else if(!strcmp(nm,"game2")||strstr(nm,"pfeil"))z=w2;else if(!strcmp(nm,"ausgang")||!strcmp(nm,"endtaste")){z.a*=1.0f;z.y-=51*s;}draw(q,&z,&c);}}else draw(k,&m,&CID);}
 if(pf_buttons_active&&focus&&focus->gen==fgen&&contmenu()){Box b=btnbox(focus);static Node*xi;if(!xi)xi=inst(3714);Mat k={s,0,0,s,s*(b.x1-14),s*(b.y1-30)-51*s};if(xi)draw(xi,&k,&CID);}
 if(paused){if(!pausen){pausen=inst(12120);}Mat v={.8f,0,0,.8f,120,88};if(pausen)draw(pausen,&v,&CID);}}
#define B_UP 0x10
#define B_RIGHT 0x20
#define B_DOWN 0x40
#define B_LEFT 0x80
#define B_L 0x100
#define B_R 0x200
#define B_TRI 0x1000
#define B_CIR 0x2000
#define B_CRO 0x4000
#define B_SQU 0x8000
#define B_START 8
#define B_SELECT 1
#include "autotest.inc"
/* genie wish list: D-pad picks, X confirms (the original used number keys 1-5) */
static int wish;
static int wishfree(int i){char w[8];sprintf(w,"wunsch%d",i+1);return rv(w)==0;}
static int wishmenu(u32 press){Node*B[2]={kid(root,"bubble"),kid(root,"bubblelinks")};int on=0;for(int s=0;s<2;s++)if(B[s]&&byid(B[s],3714))on=1;if(!on)return 0;
 int d=(press&B_DOWN)?1:(press&B_UP)?4:0;if(!d&&!wishfree(wish))d=1;if(d)for(int k=0;k<5;k++){wish=(wish+d)%5;if(wishfree(wish))break;}
 for(int i=0;i<5;i++){for(int s=0;s<2;s++){Node*k=B[s]?byid(B[s],3714+i):0;if(k)k->visible=i==wish;}pf_key(49+i,(press&B_CRO)&&i==wish);}return 1;}
static void quitfight(void){paused=0;a_stopall();droparena();for(Node*k=root->kids,*x;k;k=x){x=k->next;if(k->depth>=SDEPTH)nremove(k);}memset(keys,0,256);nset(root,sid("erstarrt"),num(0));nset(root,sid("level"),num(1));camy=-1;gotof(root,3,1);runq();lastf=3;stage=1;}
int pf_input(u32 b,u32 press){AUTOTEST int fight=root->cur==8;if(!fight)paused=0;else if(press&B_START)paused=!paused;if(paused){if(press&B_SELECT){quitfight();}return 1;}
 int wm=fight&&wishmenu(press);if(wm){static const u8 K[]={37,39,38,40,65,32,70,88,13};for(int i=0;i<9;i++)pf_key(K[i],0);return 0;}
 pf_key(37,b&B_LEFT);pf_key(39,b&B_RIGHT);int bm=pf_buttons_active||!fight;/* on menus X must not also mean up */pf_key(38,b&(bm?B_UP:B_UP|B_CRO));pf_key(40,b&(bm?B_DOWN:B_DOWN|B_CIR));pf_key(65,b&B_SQU);pf_key(32,(b&B_TRI)||(!fight&&(b&B_START||(b&B_CRO&&!pf_buttons_active))));pf_key(70,b&B_R);pf_key(88,b&B_L);pf_key(13,b&B_CRO);return 0;}
void pf_teststage(int s){booted=1;stage=s;Node*l=kid(root,"ladescreen");if(l)nremove(l);nset(root,sid("level"),num(s<=5?1:s-5));nset(root,sid("waffe"),num(1));nset(root,sid("waffex"),num(1));nset(root,sid("runde"),num(1));nset(root,sid("turban"),num(1));nset(root,sid("tonan"),num(1));gotof(root,6,1);runq();lastf=8;setstage();gotof(root,8,1);runq();}

#ifdef HOSTDBG
/* test bot: chase the boss and punch */
void pf_bot(int k){memset(keys,0,256);Node*h=kid(root,"game.game2.player.inner.hitter"),*b=kid(root,"game.game2.enemy.enemy2.hit");if(!h||!b)return;Box a=wbox(h),c=wbox(b);float d=(c.x0+c.x1)/2-(a.x0+a.x1)/2;if(d>30)keys[39]=1;else if(d<-30)keys[37]=1;if(k%12<4)keys[65]=1;if(k%70<6)keys[38]=1;}
void pf_wound(void){Node*b=kid(root,"xgame.board.enemybar");if(b&&b->cur<b->total-30&&rv("bewegung")==1)gotof(b,b->total-20,1);} int pf_stage(void){return stage;} void pf_forceid(int id,int fr){Node*n=byid(root,id);printf("id%d %s\n",id,n?"found":"none");if(n){gotof(n,fr,0);runq();}}
void pf_forceatt(const char*nm){Node*n=attach(root,findexp(sid(nm)),sid(nm),14000);if(n){n->m.x=200;n->m.y=190;n->xfs=1;}runq();}
void pf_map(int s){pf_teststage(s);a_stopall();for(Node*k=root->kids,*x;k;k=x){x=k->next;if(k->depth>=SDEPTH)nremove(k);}stage=s;nset(root,sid("level"),num(s<=5?1:s-5));gotof(root,6,1);runq();lastf=0;}
void pf_forcewish(int k){Node*n=attach(root,2114,sid("dbgwish"),14001);if(n){n->m.x=-3000;n->xfs=1;gotof(n,20,1);runq();keys[48+k]=1;pf_tick();keys[48+k]=0;pf_tick();nremove(n);}}
void pf_showb(void){Node*d=kid(root,"bubblelinks.donald");if(d)d->cx.m[3]=1;}
void pf_boxes(void){for(int i=0;i<nb;i++)printf("btn %d%s %.0f,%.0f-%.0f,%.0f\n",bl[i]->id,bl[i]==focus?" *":"",bb[i].x0,bb[i].y0,bb[i].x1,bb[i].y1);Node*b=kid(root,"game.game2.enemy.enemy2.hit"),*h=kid(root,"game.game2.player.inner.hitter");if(b){Box c=wbox(b);printf("bosshit %.0f,%.0f-%.0f,%.0f\n",c.x0,c.y0,c.x1,c.y1);}if(h){Box c=wbox(h);printf("fox %.0f,%.0f-%.0f,%.0f\n",c.x0,c.y0,c.x1,c.y1);}}
#endif
#ifdef HOSTDBG
void pf_drawchar(int id,int fr,float X,float Y,float W,float H){Node*n=inst(id);if(!n)return;static Node*top;if(!top)top=nnew(N_SPRITE);n->par=top;top->m=ID;if(n->type==N_SPRITE){n->par=top;rframe(n);if(fr>1)gotof(n,fr,1);}else if(n->type==N_BUTTON)setbtn(n,1);n->par=0;Mat i=ID;Box b=BE;bnd(n,&i,&b);if(b.x1<=b.x0)return;float s=fminf(W/(b.x1-b.x0),H/(b.y1-b.y0));if(s>3)s=3;Mat v={s,0,0,s,X-b.x0*s,Y-b.y0*s};draw(n,&v,&CID);qh=qt;}
#endif
