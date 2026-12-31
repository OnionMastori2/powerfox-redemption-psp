/* Powerfox Redemption - PSP platform layer */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspaudio.h>
#include <psppower.h>
#include <psprtc.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <math.h>
#include <zlib.h>
#include "pf.h"
PSP_MODULE_INFO("PowerfoxRedemption",0,1,0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER|PSP_THREAD_ATTR_VFPU);
PSP_MAIN_THREAD_STACK_SIZE_KB(256);
PSP_HEAP_SIZE_KB(-768);
static char dir[256]; static volatile int running=1;
static int dbgfd=-1;
void p_log(const char*f,...){char b[256];va_list a;va_start(a,f);int n=vsnprintf(b,256,f,a);va_end(a);if(n>255)n=255;sceIoWrite(1,b,n);if(dbgfd>=0)sceIoWrite(dbgfd,b,n);}
static char*path(char*b,const char*n){snprintf(b,300,"%s%s",dir,n);return b;}
static u64 t0;static float tickr; u32 p_time(void){u64 t;sceRtcGetCurrentTick(&t);return (u32)((t-t0)/(sceRtcGetTickResolution()/1000));}
int p_save(const void*d,int n){char b[300];int f=sceIoOpen(path(b,"save.dat"),PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);if(f<0)return 0;sceIoWrite(f,d,n);sceIoClose(f);return n;}
int p_load(void*d,int n){char b[300];int f=sceIoOpen(path(b,"save.dat"),PSP_O_RDONLY,0);if(f<0)return 0;int r=sceIoRead(f,d,n);sceIoClose(f);return r;}
static int cb(int a,int b,void*c){running=0;return 0;} static int cbth(SceSize a,void*b){int i=sceKernelCreateCallback("exit",cb,0);sceKernelRegisterExitCallback(i);sceKernelSleepThreadCB();return 0;}
/* ---------- textures: zlib tiles streamed from tex.dat into an LRU cache */
typedef struct{u8*p;u32 last;}TC; static TC*tc;static int texfd;static u32 texused,texcap=6<<20,frameno=2;static u8*texram;static u8 zbuf[320*1024];static int misses;static u32*order;static int norder;
static void evict(u32 need){while(texused+need>texcap){int b=-1;u32 o=frameno-2;for(int i=0;i<norder;i++){TC*t=&tc[order[i]];if(t->last<o){o=t->last;b=i;}}if(b<0)break;TC*t=&tc[order[b]];texused-=g_tex[order[b]].raw;free(t->p);t->p=0;order[b]=order[--norder];}}
static u8*gettex(int i){TC*t=&tc[i];t->last=frameno;if(t->p)return t->p;Tex*x=&g_tex[i];evict(x->raw);u8*p=memalign(16,x->raw);if(!p){u32 c=texcap;texcap=texused>(1<<20)?texused-(1<<20):0;evict(0);texcap=c>texused+(1<<20)?texused+(1<<20):c;p=memalign(16,x->raw);if(!p)return 0;}
 const u8*z;if(texram)z=texram+x->off;else{if(x->clen>sizeof zbuf){free(p);return 0;}sceIoLseek32(texfd,x->off,PSP_SEEK_SET);sceIoRead(texfd,zbuf,x->clen);z=zbuf;}uLongf l=x->raw;uncompress(p,&l,z,x->clen);sceKernelDcacheWritebackRange(p,x->raw);t->p=p;texused+=x->raw;order[norder++]=i;misses++;return p;}
/* ---------- renderer */
static u32 __attribute__((aligned(16))) list[2][96*1024]; static int cur_list; static int mlev,mmode; static int cur_tex=-2,cur_fn=-1;static u32 cur_env;
typedef struct{float u,v;u32 c;float x,y,z;}V;
static void st(void){sceGuStencilFunc(GU_EQUAL,mmode==1?mlev-1:mlev,0xff);sceGuStencilOp(GU_KEEP,GU_KEEP,mmode==1?GU_INCR:mmode==2?GU_DECR:GU_KEEP);if(mmode){sceGuEnable(GU_ALPHA_TEST);sceGuAlphaFunc(GU_GREATER,0x80,0xff);sceGuPixelMask(0x00ffffff);}else{sceGuDisable(GU_ALPHA_TEST);sceGuPixelMask(0);}}
void r_mask_begin(void){mlev++;mmode=1;st();} void r_mask_use(void){mmode=0;st();} void r_mask_erase(void){mmode=2;st();} void r_mask_end(void){mlev--;mmode=0;st();}
static inline int c8(float f){int i=(int)(f*255+.5f);return i<0?0:i>255?255:i;}
static inline int lg(int v){int l=0;while((1<<l)<v)l++;return l;}
void r_tile(int i,const Mat*m,const Cx*c){const Tex*t=&g_tex[i];float x0=t->x,y0=t->y,x1=x0+t->w,y1=y0+t->h,u0=t->u0,v0=t->v0,u1=t->u1,v1=t->v1;
 int axis=fabsf(m->b)<1e-4f&&fabsf(m->c)<1e-4f;float X[4],Y[4];
 if(axis){float a0=m->a*x0+m->x,a1=m->a*x1+m->x,b0=m->d*y0+m->y,b1=m->d*y1+m->y;if(a0>a1){float q=a0;a0=a1;a1=q;q=u0;u0=u1;u1=q;}if(b0>b1){float q=b0;b0=b1;b1=q;q=v0;v0=v1;v1=q;}if(a1<=0||b1<=0||a0>=480||b0>=272||a1-a0<.05f||b1-b0<.05f)return;
  if(a0<0){u0+=(u1-u0)*(-a0)/(a1-a0);a0=0;}if(a1>480){u1=u0+(u1-u0)*(480-a0)/(a1-a0);a1=480;}if(b0<0){v0+=(v1-v0)*(-b0)/(b1-b0);b0=0;}if(b1>272){v1=v0+(v1-v0)*(272-b0)/(b1-b0);b1=272;}X[0]=X[2]=a0;X[1]=X[3]=a1;Y[0]=Y[1]=b0;Y[2]=Y[3]=b1;}
 else{float mx=1e9f,Mx=-1e9f,my=1e9f,My=-1e9f;for(int k=0;k<4;k++){float x=k&1?x1:x0,y=k&2?y1:y0;X[k]=m->a*x+m->c*y+m->x;Y[k]=m->b*x+m->d*y+m->y;if(X[k]<mx)mx=X[k];if(X[k]>Mx)Mx=X[k];if(Y[k]<my)my=Y[k];if(Y[k]>My)My=Y[k];}if(Mx<=0||My<=0||mx>=480||my>=272)return;}
 int add=c->o[0]!=0||c->o[1]!=0||c->o[2]!=0;float A=c->m[3]+c->o[3];u32 col;
 if(!t->kind){float k[3];for(int j=0;j<3;j++)k[j]=(t->col>>j*8&255)/255.f*c->m[j]+c->o[j];col=c8(k[0])|c8(k[1])<<8|c8(k[2])<<16|(u32)c8(A*(t->col>>24)/255.f)<<24;if(cur_tex!=-1){sceGuDisable(GU_TEXTURE_2D);cur_tex=-1;}}
 else{u8*p=gettex(i);if(!p)return;if(cur_tex!=i){if(cur_tex<0)sceGuEnable(GU_TEXTURE_2D);int n=t->kind==2?16:256;sceGuClutMode(GU_PSM_8888,0,0xff,0);sceGuClutLoad(n/8,p);sceGuTexMode(t->kind==2?GU_PSM_T4:GU_PSM_T8,0,0,1);sceGuTexImage(0,1<<lg(t->tw),1<<lg(t->th),t->bw,p+n*4);sceGuTexFlush();cur_tex=i;}
  if(add){u32 e=c8(c->m[0]+c->o[0])|c8(c->m[1]+c->o[1])<<8|c8(c->m[2]+c->o[2])<<16;if(cur_fn!=1){sceGuTexFunc(GU_TFX_BLEND,GU_TCC_RGBA);cur_fn=1;}if(cur_env!=e){sceGuTexEnvColor(e);cur_env=e;}col=c8(c->o[0])|c8(c->o[1])<<8|c8(c->o[2])<<16|(u32)c8(A)<<24;}
  else{if(cur_fn!=0){sceGuTexFunc(GU_TFX_MODULATE,GU_TCC_RGBA);cur_fn=0;}col=c8(c->m[0])|c8(c->m[1])<<8|c8(c->m[2])<<16|(u32)c8(A)<<24;}}
 if(axis){ /* 64px strips keep the texture cache happy */
  float w=X[1]-X[0];int n=(int)(w/64)+1;V*v=sceGuGetMemory(n*2*sizeof(V));float du=(u1-u0)/w;for(int k=0;k<n;k++){float a=X[0]+k*64,b=a+64;if(b>X[1])b=X[1];v[k*2]=(V){u0+(a-X[0])*du,v0,col,a,Y[0],0};v[k*2+1]=(V){u0+(b-X[0])*du,v1,col,b,Y[2],0};}sceGuDrawArray(GU_SPRITES,GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,n*2,0,v);}
 else{V*v=sceGuGetMemory(4*sizeof(V));for(int k=0;k<4;k++)v[k]=(V){k&1?u1:u0,k&2?v1:v0,col,X[k],Y[k],0};sceGuDrawArray(GU_TRIANGLE_STRIP,GU_TEXTURE_32BITF|GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,4,0,v);}}
/* ---------- audio */
#define NV 64            /* Flash keeps ~40 loops running at volume 0; those cost nothing here */
#define NBUF 8           /* read-ahead buffers for sounds streamed from the memory stick */
#define SRAM_MAX (128*1024)
typedef struct{volatile int on;int h,snd,loops,sb;float vol;u32 at,in,out,played;const u32*env;int nenv;const u8*mem;s16 pcm[504];int blk;u32 seq;}Voice; static u8 __attribute__((aligned(64))) rb[NBUF][4096];static int rbv[NBUF],rbo[NBUF];static u32 scap=1536*1024; static Voice vo[NV];static int hid;static int sndfd=-1,sndfd2=-1;static u8**scache;static u32*slast;static u32 sused;static SceUID asem;
static const s16 ST[89]={7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767};
static const signed char IT[8]={-1,-1,-1,-1,2,4,6,8};
static void dec(const u8*b,s16*o){int pr=(s16)(b[0]|b[1]<<8),ix=b[2];if(ix>88)ix=88;b+=4;for(int i=0;i<504;i++){int c=i&1?b[i>>1]>>4:b[i>>1]&15,t=ST[ix],v=t>>3;if(c&4)v+=t;if(c&2)v+=t>>1;if(c&1)v+=t>>2;pr+=c&8?-v:v;if(pr>32767)pr=32767;if(pr<-32768)pr=-32768;ix+=IT[c&7];if(ix<0)ix=0;if(ix>88)ix=88;o[i]=pr;}}
static u8*sload(int s){if(scache[s]){slast[s]=frameno;return scache[s];}Snd*k=&g_snd[s];if(!k->len||k->len>SRAM_MAX)return 0;while(sused+k->len>scap){int b=-1;u32 o=~0u;for(int i=0;i<g_nsnd;i++)if(scache[i]&&slast[i]<o){int u=0;for(int v=0;v<NV;v++)if(vo[v].on&&vo[v].snd==i)u=1;if(!u)o=slast[i],b=i;}if(b<0)return 0;free(scache[b]);scache[b]=0;sused-=g_snd[b].len;}u8*p=memalign(16,k->len);if(!p)return 0;sceIoLseek32(sndfd,k->off,PSP_SEEK_SET);sceIoRead(sndfd,p,k->len);scache[s]=p;slast[s]=frameno;sused+=k->len;return p;}
int a_play(int s,int loops,float vol,u32 in,u32 out,const u32*env,int nenv){if(s<0||s>=g_nsnd||!g_snd[s].len)return 0;u8*m=sload(s);int b=-1;for(int i=0;i<NV;i++)if(!vo[i].on){b=i;break;}
 if(b<0){u32 q=~0u;for(int i=0;i<NV;i++)if(vo[i].seq<q&&(vo[i].loops<2||vo[i].vol<.005f))q=vo[i].seq,b=i;if(b<0)return 0;}
 sceKernelWaitSema(asem,1,0);Voice*v=&vo[b];v->on=0;v->h=++hid;v->seq=hid;v->snd=s;v->loops=loops<1?1:loops;v->vol=vol;v->in=in;v->out=out&&out<g_snd[s].samples?out:g_snd[s].samples;v->at=in;v->played=0;v->env=env;v->nenv=nenv;v->mem=m;v->blk=-1;v->sb=-1;v->on=v->out>in;sceKernelSignalSema(asem,1);return v->h;}
void a_vol(int h,float f){for(int i=0;i<NV;i++)if(vo[i].on&&vo[i].h==h)vo[i].vol=f;} void a_stop(int h){for(int i=0;i<NV;i++)if(vo[i].h==h)vo[i].on=0;} void a_stopall(void){for(int i=0;i<NV;i++)vo[i].on=0;} void snd_stopid(int s){for(int i=0;i<NV;i++)if(vo[i].snd==s)vo[i].on=0;} int snd_playing(int s){for(int i=0;i<NV;i++)if(vo[i].on&&vo[i].snd==s)return 1;return 0;}
int a_paused;
static float envat(const Voice*v){if(!v->nenv)return 1;u32 p=v->played*2;const u32*e=v->env;float a=0,b=0;u32 pa=0;for(int i=0;i<v->nenv;i++){float l=((e[i*2+1]&0xffff)+(e[i*2+1]>>16))/65536.f;if(e[i*2]>=p||i==v->nenv-1){if(i==0||e[i*2]<=p)return l;b=l;return a+(b-a)*(float)(p-pa)/(float)(e[i*2]-pa);}a=l;pa=e[i*2];}return a;}
static void block(Voice*v,int i,int b){Snd*s=&g_snd[v->snd];v->blk=b;if(v->mem){dec(v->mem+b*256,v->pcm);return;}
 if(v->sb<0||rbv[v->sb]!=v->h){static int nx;int f=-1;for(int k=0;k<NBUF&&f<0;k++){int live=0;for(int q=0;q<NV;q++)if(vo[q].on&&vo[q].h==rbv[k]&&vo[q].vol>=.005f)live=1;if(!live)f=k;}if(f<0)f=nx++%NBUF;v->sb=f;rbv[f]=v->h;rbo[f]=-1;}
 int c=b/16;if(rbo[v->sb]!=c){u32 o=c*4096,n=s->len-o;if(n>4096)n=4096;sceIoLseek32(sndfd2,s->off+o,PSP_SEEK_SET);sceIoRead(sndfd2,rb[v->sb],n);rbo[v->sb]=c;}dec(rb[v->sb]+(b&15)*256,v->pcm);}
static int athread(SceSize a,void*b){static s16 __attribute__((aligned(16))) buf[2][1024*2];static s32 mix[512];int ch=sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL,1024,PSP_AUDIO_FORMAT_STEREO),k=0;while(running){memset(mix,0,sizeof mix);if(!a_paused){sceKernelWaitSema(asem,1,0);
  for(int i=0;i<NV;i++){Voice*v=&vo[i];if(!v->on||v->vol<.005f)continue;int g=(int)(v->vol*envat(v)*175),j=0;while(j<512){int bl=v->at/504,o=v->at%504;if(bl!=v->blk)block(v,i,bl);int n=504-o;if(n>512-j)n=512-j;if(n>(int)(v->out-v->at))n=v->out-v->at;const s16*src=v->pcm+o;if(g)for(int q=0;q<n;q++)mix[j+q]+=src[q]*g>>8;j+=n;v->at+=n;v->played+=n;if(v->at>=v->out){if(--v->loops<1){v->on=0;break;}v->at=v->in;}}}
  sceKernelSignalSema(asem,1);}
  s16*o=buf[k];static int last;for(int j=0;j<512;j++){int x=mix[j];/* soft knee so many effects at once don't crackle */if(x>24000)x=24000+(x-24000)/4;if(x<-24000)x=-24000+(x+24000)/4;if(x>32767)x=32767;if(x<-32768)x=-32768;int m=(last+x)>>1;o[j*4]=o[j*4+1]=m;o[j*4+2]=o[j*4+3]=x;last=x;}sceAudioOutputPannedBlocking(ch,PSP_AUDIO_VOLUME_MAX,PSP_AUDIO_VOLUME_MAX,o);k^=1;}return 0;}
/* ---------- main */
static void*rd(const char*n,int*len){char b[300];int f=sceIoOpen(path(b,n),PSP_O_RDONLY,0777);if(f<0)return 0;int l=sceIoLseek32(f,0,PSP_SEEK_END);sceIoLseek32(f,0,PSP_SEEK_SET);void*p=memalign(16,l+16);if(p)sceIoRead(f,p,l);sceIoClose(f);if(len)*len=l;return p;}
int pf_input(u32 b,u32 press); /* game.inc: PSP pad -> Flash keys; returns 1 while paused */
int main(int ac,char**av){strncpy(dir,av&&av[0]?av[0]:"",250);char*s=strrchr(dir,'/');if(s)s[1]=0;else dir[0]=0;
 int id=sceKernelCreateThread("cb",cbth,0x11,0x1000,PSP_THREAD_ATTR_USER,0);if(id>=0)sceKernelStartThread(id,0,0);scePowerSetClockFrequency(333,333,166);sceRtcGetCurrentTick(&t0);
 __asm__ volatile("cfc1 $t0,$31\n li $t1,~0xf80\n and $t0,$t0,$t1\n ctc1 $t0,$31\n":::"t0","t1"); /* no FPU traps on NaN */
 void*v0=(void*)0,*v1=(void*)(512*272*4);sceGuInit();sceGuStart(GU_DIRECT,list[0]);sceGuDrawBuffer(GU_PSM_8888,v0,512);sceGuDispBuffer(480,272,v1,512);sceGuDepthBuffer((void*)(512*272*8),512);sceGuOffset(2048-240,2048-136);sceGuViewport(2048,2048,480,272);sceGuScissor(0,0,480,272);sceGuEnable(GU_SCISSOR_TEST);sceGuDisable(GU_DEPTH_TEST);sceGuDepthMask(1);sceGuEnable(GU_BLEND);sceGuBlendFunc(GU_ADD,GU_SRC_ALPHA,GU_ONE_MINUS_SRC_ALPHA,0,0);sceGuTexFilter(GU_LINEAR,GU_LINEAR);sceGuTexWrap(GU_CLAMP,GU_CLAMP);sceGuEnable(GU_STENCIL_TEST);sceGuClearColor(0);sceGuClearStencil(0);sceGuClear(GU_COLOR_BUFFER_BIT|GU_STENCIL_BUFFER_BIT);sceGuFinish();sceGuSync(0,0);sceDisplayWaitVblankStart();sceGuDisplay(GU_TRUE);
 char b[300];void*d=rd("game.dat",0);if(!d||pf_init(d)){p_log("game.dat missing\n");sceKernelDelayThread(3000000);sceKernelExitGame();return 1;}
 texfd=sceIoOpen(path(b,"tex.dat"),PSP_O_RDONLY,0);sndfd=sceIoOpen(path(b,"snd.dat"),PSP_O_RDONLY,0);sndfd2=sceIoOpen(path(b,"snd.dat"),PSP_O_RDONLY,0);
 u32 fr=sceKernelTotalFreeMemSize();struct mallinfo mi;void*probe=malloc(36<<20);int big=probe!=0;free(probe);
#ifdef SMALLMEM
 big=0;
#endif
if(big){scap=5<<20;texram=rd("tex.dat",0);texcap=20<<20;}else{int mb=16;void*q;while(mb>3&&!(q=malloc(mb<<20)))mb--;if(mb>3)free(q);texcap=(mb-3)<<20;
#ifdef SMALLMEM
 texcap=7<<20;
#endif
}
 tc=calloc(g_ntex,sizeof(TC));order=malloc(g_ntex*4);scache=calloc(g_nsnd,sizeof(void*));slast=calloc(g_nsnd,4);asem=sceKernelCreateSema("a",0,1,1,0);int at=sceKernelCreateThread("snd",athread,0x12,0x4000,PSP_THREAD_ATTR_USER|PSP_THREAD_ATTR_VFPU,0);sceKernelStartThread(at,0,0);
 dbgfd=sceIoOpen(path(b,"debug.on"),PSP_O_RDONLY,0);if(dbgfd>=0){sceIoClose(dbgfd);dbgfd=sceIoOpen(path(b,"log.txt"),PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);}p_log("big=%d free=%u texcap=%uK\n",big,fr,texcap>>10);
 u32 res=sceRtcGetTickResolution();u64 last,now;sceRtcGetCurrentTick(&last);float acc=1;u32 old=0,sec=p_time(),fps=0,ticks=0,tT=0,tD=0,tG=0;
 while(running){SceCtrlData p;sceCtrlPeekBufferPositive(&p,1);u32 bt=p.Buttons;if(p.Lx<50)bt|=PSP_CTRL_LEFT;if(p.Lx>205)bt|=PSP_CTRL_RIGHT;if(p.Ly>215)bt|=PSP_CTRL_DOWN;sceRtcGetCurrentTick(&now);acc+=(float)(u32)(now-last)*34.f/res;last=now;if(acc>3)acc=3;
  int did=0;u32 a=sceKernelGetSystemTimeLow();while(acc>=1){int pau=pf_input(bt,bt&~old);old=bt;a_paused=pau;if(!pau)pf_tick();acc-=1;did=1;ticks++;}u32 e=sceKernelGetSystemTimeLow();tT+=e-a;
  if(!did){sceDisplayWaitVblankStart();continue;}
  frameno++;cur_list^=1;sceGuStart(GU_DIRECT,list[cur_list]);sceGuPixelMask(0);mlev=mmode=0;cur_tex=-2;cur_fn=-1;cur_env=1;sceGuClear(GU_COLOR_BUFFER_BIT|GU_STENCIL_BUFFER_BIT);st();pf_draw();u32 g=sceKernelGetSystemTimeLow();tD+=g-e;sceGuFinish();sceGuSync(0,0);tG+=sceKernelGetSystemTimeLow()-g;sceGuSwapBuffers();fps++;
  if(p_time()-sec>=2000){char z[160];pf_stats(z,160);int nv=0,na=0;for(int q=0;q<NV;q++)if(vo[q].on){nv++;if(vo[q].vol>=.005f)na++;}p_log("snd %d/%d ",na,nv);p_log("fps %u ticks %u tick %uus draw %uus gpu %uus tex %uK miss %d | %s\n",fps/2,ticks/2,tT/fps,tD/fps,tG/fps,texused>>10,misses,z);fps=ticks=tT=tD=tG=0;misses=0;sec=p_time();}}
 sceGuTerm();sceKernelExitGame();return 0;}
