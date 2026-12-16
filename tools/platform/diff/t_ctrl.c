// Differential test of Ctrl_Update (0x466ae7): the original function at its address (hooks off) against our C (hooks on,
// jumped to from the same address), from random controller state: all three devices on/off, demo mode, the latches, button
// and axis bindings, force feedback timers, NaN / out of range floats. Ctrl_GetAxis, Ctrl_GetPovButtons, Ctrl_ResetDevice,
// Ctrl_DecayMouseAxis, Ctrl_CheckBindingConflicts, Demo_ReadFrame and the CRT fabs run as original resp. our code;
// FF_ApplyStickRumble and CraftFx_Kill are tracing stubs. Compared: all globals and the heap, and the stub calls.
// Run: tools/insane/diff/runh.sh platform/diff/t_ctrl [cases] ; the harness is tools/fett/diff/h.h
#include "../../fett/diff/h.h"
#include <stdarg.h>
#include "platform/base.h"
#include "platform/gsys.h"
#include "platform/input.h"
#include "main/controller.c"

static uint64_t acc;
static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; }
static void __cdecl s_ffrumble(u32 mask,s32 mode){ mix(1); mix(mask); mix(mode); }
static void __cdecl s_kill(void*p){ mix(2); mix((u32)p); }

#define W(a,t) RE_GLOBAL(a,t)
static float specials[]={0,-0.0f,1,-1,0.5f,-0.5f,0.0149f,0.01499999966f,0.015f,0.0151f,-0.0149f,-0.015f,2,-2,1e-20f,100,-100,0.7f,1.5f,0.99999f,-0.99999f,1.0001f,-1.0001f,0.30000001f,0.6f,0.9f,1.2f};
static float inf_(void){ return __builtin_inff(); }
static int nonan;
static float rf(int nanprob){ if(nonan) nanprob=0; int k=rnd()%20; if(nanprob&&rnd()%nanprob==0){ int z=rnd()%3; return z==0?__builtin_nanf(""):z==1?inf_():-inf_(); } if(k<6) return specials[rnd()%27]; if(k<14) return frnd(-1.5f,1.5f); return frnd(-30,30); }
static float rtime(void){ int k=rnd()%6; if(k==0) return 0; if(k==1) return -frnd(0,0.2f); return frnd(0,2.0f); }
static s16 rs16(void){ int k=rnd()%10; if(k==0) return 0; if(k==1) return -32768; if(k==2) return 32767; if(k==3) return (s16)(rnd()%100)-50; return (s16)rnd(); }
static u16 rmask(void){ int k=rnd()%5; if(k==0) return 0; if(k==1) return 0xffff; return rnd(); }

static void setup(void){
  /* the original CRT fabs crashes on a NaN in this harness (its error path calls a missing handler): with the 0.7 / 1.5 scaling a
     NaN is not clamped before fabs, so nothing NaN is produced then (sens != 0, no NaN in the raw axes) */
  W(0x704240,u32)=(rnd()%100<14?0x20:0)|(rnd()%100<30?rnd()&0xffdf:0);
  W(0x704248,u32)=rnd()%100<30?0x80000000u|rnd():rnd()&0x7fffffff;
  nonan=W(0x704248,u32)>>31;
  int pj=rnd()%100<80, pm=rnd()%100<80, pk=rnd()%100<80;
  W(0x5f7fc8,u8)=pj?(rnd()%8==0?2:1):0; W(0x5f7fcc,u8)=pm?(rnd()%8==0?2:1):0; W(0x5f7fd0,u8)=pk?(rnd()%8==0?2:1):0;
  W(0x64aed4,u8)=rnd()%4;
  /* all four sticks share one valid byte: Ctrl_GetPovButtons (original, hooked in controller.c) returns an uninitialised
     stack value when js[0] is not valid and the selected one is, which no test can reproduce */
  u8 vj=rnd()%100<85?1:rnd()%3; if(W(0x704240,u32)&0x20) vj=1; /* (Demo_ReadFrame validates the selected one only) */
  for(int j=0;j<4;j++){ u8*p=(u8*)(0x7048c0+j*0x1c); memset(p,0,0x1c); *(u32*)p=rnd()%3?rnd()&0x3ffff:rnd(); *(s16*)(p+4)=rs16(); *(s16*)(p+6)=rs16(); *(s16*)(p+8)=rs16(); *(s16*)(p+10)=rs16(); *(s16*)(p+12)=rs16(); *(s16*)(p+14)=rs16(); *(u16*)(p+0x10)=rnd(); for(int k=0;k<4;k++) *(s16*)(p+0x12+k*2)=rnd()%2?-1:(s16)(rnd()%36000); p[0x1a]=vj; }
  for(int j=0;j<4;j++){ u8*p=(u8*)(0x707120+j*0x1c); memset(p,0,0x1c); *(u32*)p=rnd()%3?rnd()&0x3ffff:rnd(); for(int k=0;k<6;k++) *(s16*)(p+4+k*2)=rs16(); }
  for(int j=0;j<3;j++) W(0x706c68+j*2,u16)=rnd()%2?0:rmask();
  for(int j=0;j<8;j++) W(0x706c80+j*2,u16)=rnd()%12==0?rnd()%12:1+rnd()%7;
  for(int j=0;j<5;j++) W(0x706c8a+j*2,u16)=rnd()%12==0?(rnd()%2?0xffff:0):rnd()%4; /* entries above 3 read stack garbage in the original */
  for(int r=0;r<5;r++) for(int i=0;i<34;i++){ u16 v; if(r==0||r==1) v=rnd()%4==0?0:rmask(); else v=rnd()%10==0?0:1+rnd()%255; if(rnd()%30==0&&r>=2) v=rnd()%0x300; W(0x706ca0+r*0x44+i*2,u16)=v; }
  for(int i=0;i<34;i++) W(0x706e00+i*2,u16)=rnd()%3?0:rmask();
  for(int r=0;r<5;r++) for(int i=0;i<34;i++) W(0x706e60+r*0x88+i*4,f32)=rnd()%3==0?0:frnd(0,3);
  W(0x704980,u8)=rnd()%100<90?1:rnd()%3;
  for(int i=0;i<256;i++) W(0x704981+i,u8)=rnd()%4==0?(rnd()%12==0?rnd():1):0;
  for(int i=0;i<256;i++) W(0x706961+i,u8)=rnd()%3==0?(rnd()%8==0?rnd():1):0;
  { s32 d[3]; for(int i=0;i<3;i++){ int k=rnd()%6; d[i]=k==0?0:k==1?(s32)rnd():k==2?-(s32)(rnd()%2000):(s32)(rnd()%60)-20; W(0x7041f0+i*4,s32)=d[i]; } }
  W(0x7041fc,u8)=rnd(); W(0x7041fd,u8)=rnd()%100<90?1:rnd()%3; W(0x7068ac,u8)=rnd();
  for(int i=0;i<3;i++) W(0x64aee8+i*4,f32)=rnd()%3==0?0:rf(60)*(rnd()%2?1:300); for(int i=0;i<3;i++) W(0x64aef8+i*4,f32)=rnd()%3==0?0:frnd(-0.5f,2);
  W(0x64aee0,f32)=rf(40); W(0x64aee4,f32)=rf(40);
  for(int i=0;i<3;i++){ int k=rnd()%12; W(0x5f7fe0+i*4,s32)=(k==0&&!(W(0x704248,u32)>>31))?0:k==1?-(s32)(rnd()%100):k==2?(s32)0x80000000:k==3?(s32)rnd():1+rnd()%400; W(0x5f7fd8+i,u8)=rnd()%3==0; W(0x5f7fd4+i,u8)=rnd()%3==0; }
  for(int i=0;i<15;i++) W(0x706920+i*4,f32)=rf(50);
  for(int i=0;i<18;i++) W(0x7068c0+i*4,f32)=rnd()%3==0?0:rtime();
  W(0x704d28,s32)=rnd()%4==0?5:rnd()%5;
  for(int j=0;j<4;j++) W(0x704386+j*0x108,u8)=rnd();
  { f32*demo=h_malloc(900*12,0); for(int i=0;i<900*3;i++) ((u32*)demo)[i]=rnd(); W(0x64aecc,f32*)=demo; int k=rnd()%6; W(0x64aedc,s32)=k==0?0x348:k==1?899:k==2?900+rnd()%3:rnd()%900; }
}
static float rdt(void){ int k=rnd()%10; if(k==0) return 0; if(k==1) return -0.01f; if(k==2) return 1e-38f; if(k==3) return rnd()%2?5.0f:__builtin_nanf(""); return frnd(0.001f,0.1f); }
typedef void(__cdecl*UpdFn)(float);
static void dumpm(const char*w){ if(!getenv("DBG")) return; fprintf(stderr,"  %s axis %g %g %g timer %g %g %g sens %d %d %d dx %d %d %d btn %x loop %d\n",w,W(0x64aee8,f32),W(0x64aeec,f32),W(0x64aef0,f32),W(0x64aef8,f32),W(0x64aefc,f32),W(0x64af00,f32),W(0x5f7fe0,s32),W(0x5f7fe4,s32),W(0x5f7fe8,s32),W(0x7041f0,s32),W(0x7041f4,s32),W(0x7041f8,s32),W(0x7041fc,u8),W(0x704d28,s32)); }
static void dumpj(const char*w){ if(!getenv("DBG")) return; int s=W(0x64aed4,u8); fprintf(stderr,"  %s sel %d jsbtn %x prevbtn %x latch %x prev1 %x flags %x\n",w,s,W(0x7048c0+s*0x1c,u32),W(0x707120,u32),W(0x706c68,u16),W(0x707120+0x1c,u32),W(0x704240,u32)); }
static void run(uint32_t seed){ rs=seed; acc=1; setup(); if(getenv("DBG")) fprintf(stderr,"hooks %d: en j%d m%d k%d mvalid %d flags %x/%x sel %d jvalid %d\n",hon,W(0x5f7fc8,u8),W(0x5f7fcc,u8),W(0x5f7fd0,u8),W(0x7041fd,u8),W(0x704240,u32),W(0x704248,u32),W(0x64aed4,u8),W(0x7048c0+W(0x64aed4,u8)*0x1c+0x1a,u8)); for(int f=0;f<3;f++){ float dt=rdt(); dumpm("before"); dumpj("before"); ((UpdFn)0x466ae7)(dt); dumpm("after"); dumpj("after"); mix(*(u32*)&dt); if(f<2&&rnd()%2){ /* the game changes the input between frames */ for(int i=0;i<34;i++) if(rnd()%6==0) W(0x704981+rnd()%256,u8)=rnd()%2; W(0x7041f0,s32)=rnd()%3?0:(s32)(rnd()%40)-20; W(0x7041fc,u8)=rnd(); } } }

int main(int c,char**v){ setvbuf(stdout,0,_IOLBF,0); h_init(); softassert=0; int cases=c>1?atoi(v[1]):300;
  patch(0x4DE6DE,s_ffrumble); patch(0x4143FF,s_kill);
  Snap s0=snap(); int bad=0,tot=0;
  for(int sd=0;sd<cases;sd++){ uint32_t seed=sd*7919+11+(getenv("SEED")?atoi(getenv("SEED")):0); u16 cw=sd%2?0x7f:0x27f; setcw(cw);
    restore(s0); hooks_off(); run(seed); uint64_t a0=acc; Snap o=snap();
    setcw(cw); restore(s0); hooks_on(); run(seed); uint64_t a1=acc; hooks_off();
    int d=0; for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?o.a:o.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t base=r?ARENA:GLO,cnt=r?(*brk_-ARENA+64)/4:(GHI-GLO)/4; for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]){ if(d++<4) printf("  diff %08x: orig %08x new %08x\n",base+i*4,x[i],y[i]); } }
    tot++; if(a0!=a1||d){ bad++; if(bad<=4) printf("BAD seed %u cw %#x: trace %s, memory diffs %d\n",seed,cw,a0==a1?"equal":"DIFFERENT",d); }
    free(o.g); free(o.a); }
  printf("hooks %d\ntotal %d cases, %d bad\n",nhk,tot,bad); return bad!=0; }
