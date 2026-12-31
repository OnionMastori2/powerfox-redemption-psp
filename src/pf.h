#pragma once
#include <stdint.h>
#include <stddef.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int16_t s16; typedef int32_t s32;
typedef struct { float a,b,c,d,x,y; } Mat;
typedef struct { float m[4]; float o[4]; } Cx;           /* colour multiply (0..1) and offset (0..1) */
typedef struct { u32 kind,col; float x,y,w,h; u16 u0,v0,u1,v1,tw,th,bw,bh; u32 off,clen,raw; } Tex; /* kind 0 solid, 1 T8, 2 T4 */
typedef struct { u32 off,len,samples,res; } Snd;
extern Tex *g_tex; extern int g_ntex; extern Snd *g_snd; extern int g_nsnd;
/* engine */
int  pf_init(const void *game_dat);
void pf_tick(void);              /* one Flash frame */
void pf_draw(void);
void pf_key(int code,int down);
void pf_setvar(const char*name,float v); float pf_getvar(const char*path); void pf_goto(int frame);
void pf_stats(char*buf,int n);
extern int pf_buttons_active; extern float pf_fps; extern u32 pf_ops;
/* platform: rendering */
void r_tile(int tex,const Mat*m,const Cx*cx);
void r_mask_begin(void); void r_mask_use(void); void r_mask_erase(void); void r_mask_end(void);
/* platform: audio */
/* env: n pairs of {position in 44.1 kHz samples, left|right<<16 (0..32768)}; in/out: sample trim at 22.05 kHz, out 0 = end */
int  a_play(int snd,int loops,float vol,u32 in,u32 out,const u32*env,int nenv);   /* returns voice handle, 0 if none */
void a_vol(int h,float v); void a_stop(int h); void a_stopall(void);
/* platform: misc */
u32 p_time(void); void p_log(const char*fmt,...);
int p_save(const void*d,int n); int p_load(void*d,int n);
