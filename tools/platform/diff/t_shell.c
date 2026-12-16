// Differential test for src/pc/pc_shell_fett.c: Shell_* helpers, Shell_InitFettDefaults, PC_StartShell,
// FettMain_ShutdownFett, ApplicationRun, Shell_CreateTiles/FreeTiles/Load/FreeResources/RestoreSurfaces
// and FettMain_FruteLoop. Every callee outside the file is a tracing stub (hash of its arguments, results
// drawn from the shared random stream), so the original and our code must make the same calls in the same
// order with the same arguments and leave identical memory. Run: tools/platform/diff/run.sh t_shell [runs]
#include "h.h"
#include <stdarg.h>
#include "platform/base.h"
#include "platform/gsys.h"
#include "platform/input.h"
#include "platform/game.h"
#include "renderer/hal.h"
#include "pc/pc_shell_fett.c"

static uint64_t acc; static void mix(uint64_t v){ acc=acc*0x100000001b3ull+v+0x9e37; }
static void mixs(const char*s){ mix(s?strlen(s):999); if(s) for(;*s;s++) mix((u8)*s); }
static int __cdecl h_sprintf(char*b,const char*f,...){va_list a;va_start(a,f);int r=vsprintf(b,f,a);va_end(a);return r;}
static char* __cdecl h_strcpy(char*d,const char*s){ return strcpy(d,s); }
#define ID(n) mix(n)
// ---- stubs, by original address
static s32 __cdecl s_speechShutdown(void){ ID(1); return rnd()%3; }
static void __cdecl s_audioShutdown(void){ ID(2); }
static u8 __stdcall s_unreg(s32 g){ ID(3); mix(g); return 1; }
static s32 __stdcall s_reg(const char*n){ ID(4); mixs(n); return 100+rnd()%10; }
static void __cdecl s_banks(void){ ID(5); }
static u8 __cdecl s_speechInit(u32 p,u32 v){ ID(6); mix(p&0xff); mix(v&0xff); return 1; }
static u32 __fastcall s_matFree(u32 m){ ID(7); mix(m&0xffff); return 1; }
static u32 __fastcall s_matCreate(HalMaterial*m,HalTexInfo*t,u32 r){ ID(8); mixs(m->name); mix(t->width); mix(t->height); mix(t->mipCount); mix(t->flags); mix((u32)t->name==(u32)m->name);
  mix(r); mix((u32)t->mip[0]); return rnd()%40==0?0xffff:rnd()%300; }
static void __fastcall s_mtxId(void*m){ ID(9); mix((u32)m); memset(m,0x5a,0x30); }
static void __cdecl s_exit(s32 c){ ID(10); mix(c); }
static u8 __cdecl s_vlock(void){ ID(11); return rnd()%4!=0; }
static void __cdecl s_vunlock(void){ ID(12); }
static u8 __cdecl s_ready(void){ ID(13); return 1; }
static u32 __cdecl s_begin(void){ ID(14); return 1; }
static u32 __fastcall s_render(void*v){ ID(15); mix((u32)v); return 1; }
static u32 __cdecl s_term(void){ ID(16); return 1; }
static u8 __cdecl s_end(void){ ID(17); return 1; }
static u8 __stdcall s_gamma(f32 g){ ID(18); mix(*(u32*)&g); return rnd()%3!=0; }
static void __cdecl s_apply(void){ ID(19); }
static u8 __cdecl s_hsLoad(void){ ID(20); return rnd()%2; }
static void __cdecl s_hsDef(void){ ID(21); }
static void __cdecl s_hsSave(void){ ID(22); }
static void __cdecl s_scan(void){ ID(23); }
static void __cdecl s_ffs(void){ ID(24); }
static void __cdecl s_sel(void){ ID(25); }
static void __cdecl s_lecmain(s32 c,char**v){ ID(26); mix(c); mix(v[0]==0); mix(v[9]==0); }
static void __cdecl s_lecrestart(s32 c,char**v,s32 r){ ID(27); mix(c); mix(r); mix(v[0]==0); }
static void __cdecl s_log(const char*f,...){ ID(28); va_list a; va_start(a,f); double d=va_arg(a,double); int n=va_arg(a,int); va_end(a); mixs(f); mix(*(uint64_t*)&d); mix(n); }
static u8 __fastcall s_devinfo(void*o){ ID(29); mix((u32)o); return 1; }
static void __cdecl s_sleep(void*e){ ID(30); mix((u32)e); }
static void __cdecl s_logmem(const char*w){ ID(31); mixs(w); }
static void __cdecl s_fettshut(void){ ID(32); }
static void __cdecl s_lecshut(void){ ID(33); }
static void __cdecl s_fettinit(s32 c,char**v){ ID(34); mix(c); mix((u32)v); }
static void __cdecl s_gsl(void){ ID(35); }
static void __fastcall s_masterVol(u32 v,u32 t,u32 m,u32 f){ ID(36); mix(v&0xff); mix(t&0xffff); mix(m&0xff); mix(f&0xff); }
static u32 __fastcall s_fxStart(u32 id,u32 v,u32 p){ ID(37); mix(id&0xffff); mix(v&0xff); mix(p&0xff); return 1; }
static void __cdecl s_spVol(u32 v){ ID(38); mix(v&0xff); }
static void __cdecl s_spQueue(s32 id,u32 v,f32 d,u32 fl){ ID(39); mix(id); mix(v&0xff); mix(*(u32*)&d); mix(fl&0xffff); }
// front end loop stubs
static int polls, frames, exitAt, leaveAt, seqChecks;
static s32 __cdecl s_pushGroup(u32 g){ ID(40); mix(g&0xffff); return 1; }
static s32 __cdecl s_loadSong(u32 a,s32 s){ ID(41); mix(a); mix(s); return 1; }
static void* __cdecl s_songData(s32 s){ ID(42); mix(s); return (void*)0x1234; }
static void __fastcall s_sndVolume(u32 v,u32 t,u32 g){ ID(43); mix(v&0xff); mix(t&0xffff); mix(g&0xff); }
static u32 __fastcall s_seqPlay(u32 a,u32 b,void*c,void*d){ ID(44); mix(a&0xffff); mix(b&0xffff); mix((u32)c); mix((u32)d); return 50+rnd()%5; }
static s32 __cdecl s_gotoView(const char*a,const char*b,u32 f){ ID(45); mixs(a); mixs(b); mix(f); return 0; }
static u8 __cdecl s_poll(void){ ID(46); polls++; if(polls==leaveAt){ *(u8*)0x703529=1; *(u8*)0x70352a=rnd()%2; } if(polls==leaveAt+3){ *(u8*)0x703529=0; } return 1; }
static s32 __cdecl s_mouse(void){ ID(47); return rnd()%2; }
static s32 __cdecl s_kbd(void){ ID(48); return rnd()%2; }
static s32 __cdecl s_joy(void){ ID(49); return rnd()%2; }
static void __cdecl s_setbuf(u32 on){ ID(50); mix(on&0xff); }
static u8 __cdecl s_fettBegin(void){ ID(51); frames++; return frames>=exitAt; }
static void __cdecl s_sprTimer(void){ ID(52); }
static void __cdecl s_spUpdate(f32 dt){ ID(53); mix(*(u32*)&dt); }
static u8 __cdecl s_modeChanged(void){ ID(54); return rnd()%2; }
static s32 __cdecl s_blit(void){ ID(55); return 0; }
static void __cdecl s_shot(void){ ID(56); }
static void __fastcall s_seqVol(u32 v,u32 t,u32 s,u32 e){ ID(57); mix(v&0xff); mix(t&0xffff); mix(s); mix(e&0xff); }
static u8 __fastcall s_seqCheck(u32 s){ ID(58); mix(s); return (seqChecks++%3)!=2 && rnd()%2; }
static void __cdecl s_freeSong(s32 s){ ID(59); mix(s); }
static void __cdecl s_sprClear(void){ ID(60); }
static u8 __cdecl s_cifr(u32 s){ ID(61); mix(s); return 1; }
static u32 __cdecl s_shutCommon(void){ ID(62); return 0x10000+rnd()%1000; }
static void __cdecl s_svc0(void){ ID(63); } static void __cdecl s_svc1(void){ ID(64); } static void __cdecl s_svc2(void){ ID(65); } static void __cdecl s_svc3(void){ ID(66); }
static void __cdecl s_gameLoop(void){ ID(67); }
static void* vsvc[2]; static u32 vinfo[8]; static void* __cdecl s_vquery(void){ ID(68); return vinfo; }
static void patchall(void){
  patch(0x59e470,h_sprintf); patch(0x59ec10,h_strcpy);
  patch(0x48b0d8,s_speechShutdown); patch(0x45d440,s_audioShutdown); patch(0x586d40,s_unreg); patch(0x586b90,s_reg); patch(0x45d2b0,s_banks); patch(0x48af00,s_speechInit);
  patch(0x5697e0,s_matFree); patch(0x5698b0,s_matCreate); patch(0x568550,s_mtxId); patch(0x5a1f40,s_exit); patch(0x4e7867,s_vlock); patch(0x4e78ac,s_vunlock);
  patch(0x573d40,s_ready); patch(0x56a210,s_begin); patch(0x56d110,s_render); patch(0x56e780,s_term); patch(0x56e7e0,s_end); patch(0x56ead0,s_gamma);
  patch(0x43bd11,s_apply); patch(0x4dbad0,s_hsLoad); patch(0x43b403,s_hsDef); patch(0x4dba0b,s_hsSave); patch(0x4db2df,s_scan); patch(0x468e90,s_ffs); patch(0x468f07,s_sel);
  patch(0x4ea42c,s_lecmain); patch(0x4ea726,s_lecrestart); patch(0x587a50,s_log); patch(0x5861b0,s_devinfo); patch(0x4ea2f0,s_sleep); patch(0x4ea1e6,s_logmem);
  patch(0x4eac5e,s_fettshut); patch(0x4ea707,s_lecshut); patch(0x4ea9f0,s_fettinit); patch(0x46cc75,s_gsl);
  patch(0x593414,s_masterVol); patch(0x58ee59,s_fxStart); patch(0x48b3cc,s_spVol); patch(0x48b44b,s_spQueue);
  patch(0x45d488,s_pushGroup); patch(0x45d4b4,s_loadSong); patch(0x45d6c0,s_songData); patch(0x5933da,s_sndVolume); patch(0x597258,s_seqPlay); patch(0x4ebdca,s_gotoView);
  patch(0x586180,s_poll); patch(0x4e95be,s_mouse); patch(0x4e89c5,s_kbd); patch(0x4e83d2,s_joy); patch(0x4e831c,s_setbuf); patch(0x4eac08,s_fettBegin); patch(0x4e6f13,s_sprTimer);
  patch(0x48b717,s_spUpdate); patch(0x56eac0,s_modeChanged); patch(0x4eb162,s_blit); patch(0x475037,s_shot); patch(0x594ee1,s_seqVol); patch(0x59471a,s_seqCheck);
  patch(0x45d624,s_freeSong); patch(0x4e758a,s_sprClear); patch(0x4de0e0,s_cifr); patch(0x56eef0,s_shutCommon);
}
static void randomGlobals(void){
  for(int i=0;i<0x388;i+=4) *(u32*)(0x7035e0+i)=rnd()%3?rnd()&0xff:rnd()*2654435761u;
  *(s8*)0x70396c=(s8)(rnd()%5)-1; ((s32*)&g_Settings)[6]=rnd()%2?-1:rnd()%20; g_Settings.passcode30=rnd()%2;
  *(u8*)0x605468=rnd()%2; *(u8*)0x653008=rnd()%2; g_AppDescriptor.video.width=rnd()%2?640:800; g_AppDescriptor.video.height=480; g_AppDescriptor.video.bpp=rnd()%2?16:32; g_AppDescriptor.hal.videoDevice=rnd()%3;
  *(u16*)0x7035cc=rnd(); *(s32*)0x703544=640; *(s32*)0x703548=480; *(s32*)0x70354c=64; *(s32*)0x703550=16; *(s32*)0x703554=1+rnd()%6; *(s32*)0x703560=2;
  *(s32*)0x703558=rnd(); *(s32*)0x70355c=rnd(); *(u8*)0x6530b4=rnd()%2;
  g_ShellTiles=h_malloc(8*8,0); memset(g_ShellTiles,0,64); for(int i=0;i<8;i++) g_ShellTiles[i].dirty=rnd()%2;
  g_ShellLayer.materials=h_malloc(16,0); for(int i=0;i<8;i++) ((u16*)g_ShellLayer.materials)[i]=rnd()%100;
  *(s32*)0x7085d8=rnd()%4==0; *(u32*)0x7051f0=rnd()%10; *(u32*)0x704ff0=rnd()%10;
  g_GameInfo.volume[2]=rnd(); g_GameInfo.flags=rnd();
  // VIDEO service and device list
  vsvc[0]=s_svc0; vsvc[1]=s_vquery; *(void**)0x70861c=vsvc; vinfo[4]=rnd()%2?16:32;
  VideoDeviceList*l=h_malloc(sizeof*l,0); memset(l,0,sizeof*l); for(int d=0;d<4;d++){ l->driverType[d]=1+rnd()%2; l->numModes[d]=rnd()%7; u8*m=h_malloc(6*8,0); l->modes[d]=m;
    for(int i=0;i<8;i++){ u32*r=g_Resolutions[rnd()%11]; *(u16*)(m+i*6)=r[0]&&rnd()%5?r[0]:rnd()%1000; *(u16*)(m+i*6+2)=r[0]&&rnd()%5?r[1]:rnd()%800; m[i*6+4]=rnd()%2?16:32; } }
  *(void**)0x704cd8=l;
  // service tables
  ServiceFn*db=h_malloc(32,0); db[0]=s_svc0; db[1]=s_svc1; db[2]=s_svc2; db[3]=s_svc3; *(void**)0x708638=db;
  ServiceFn*sh=h_malloc(32,0); sh[0]=s_svc0; sh[1]=s_svc1; sh[2]=s_svc2; sh[3]=s_svc3; *(void**)0x708608=sh;
  *(u8*)0x704944=rnd()%9; *(u8*)0x704961=rnd()%2; *(u32*)0x704d28=rnd()%8; *(u8*)0x653004=(u8[]){0,1,3,2}[rnd()%4];
  *(u8*)0x704960=rnd()%2; *(u8*)0x5f8878=rnd()%2; *(u8*)0x609a10=rnd()%2; *(u8*)0x703564=0; *(u8*)0x703529=rnd()%3==0; *(u8*)0x70352a=rnd()%2;
  *(u16*)0x605464=rnd(); *(u32*)0x704d38=0;
  polls=0; frames=0; exitAt=1+rnd()%8; leaveAt=rnd()%2?1+rnd()%6:9999; seqChecks=0;
}
typedef struct{
  void(__cdecl*cdc)(AppDescriptor*,AppDescriptor); u32(__cdecl*res)(s32,char*,u32*); u32(__cdecl*fast)(void); void(__cdecl*snd)(s32,u8,s32);
  void(__cdecl*initdef)(void); void(__cdecl*pcs)(void); void(__cdecl*shut)(void); s32(__cdecl*app)(s32,char**); void(__cdecl*ftiles)(void);
  void(__cdecl*fres)(u32); void(__cdecl*ctiles)(void); void(__cdecl*lres)(u32); void(__cdecl*rest)(void); u16(__cdecl*loop)(u32,u32); void(__cdecl*regtext)(void);
} Api;
Api O={(void*)0x4da1db,(void*)0x4dbc4c,(void*)0x4dbea7,(void*)0x4dbbc5,(void*)0x4da876,(void*)0x4dbf00,(void*)0x4dc052,(void*)0x4dd07c,(void*)0x4dc91a,(void*)0x4dc4d8,(void*)0x4dc5f0,(void*)0x4dc54e,(void*)0x4dc896,(void*)0x4dc09a,(void*)0x4daa83},
 N={Shell_CopyDisplayConfig,Shell_GetResolution,Shell_IsFastMachine,Shell_PlaySoundTest,Shell_InitFettDefaults,PC_StartShell,FettMain_ShutdownFett,ApplicationRun,Shell_FreeTiles,Shell_FreeResources,Shell_CreateTiles,Shell_LoadResources,Shell_RestoreSurfaces,FettMain_FruteLoop,Shell_RegisterText};
enum{ K_COPY,K_RES,K_FAST,K_SND,K_INIT,K_PCS,K_SHUT,K_APP,K_FTILES,K_FRES,K_CTILES,K_LRES,K_REST,K_LOOP,K_REGTEXT,K_N };
static const char*nm[]={"CopyDisplayConfig","GetResolution","IsFastMachine","PlaySoundTest","InitFettDefaults","PC_StartShell","ShutdownFett","ApplicationRun","FreeTiles","FreeResources","CreateTiles","LoadResources","RestoreSurfaces","FruteLoop","RegisterText"};
static void run(Api*a,uint32_t seed,int kind){
  rs=seed; acc=1; randomGlobals();
  switch(kind){
  case K_COPY: { AppDescriptor d,s; for(int i=0;i<0x4c;i++){ ((u8*)&d)[i]=rnd(); ((u8*)&s)[i]=rnd(); } AppDescriptor*dst=h_malloc(0x50,0); memcpy(dst,&d,0x4c); a->cdc(dst,s); break; }
  case K_RES: { char*t=h_malloc(64,0); memset(t,0x77,64); u32*o=h_malloc(8,0); *o=0x55555555; u32 r=a->res(rnd()%14,rnd()%4?t:NULL,rnd()%4?o:NULL); mix(r); break; }
  case K_FAST: { mix(a->fast()&0xff); break; }
  case K_SND: a->snd(rnd()%4,rnd(),rnd()%2); break;
  case K_INIT: a->initdef(); break;
  case K_PCS: { a->pcs(); a->pcs(); break; }
  case K_SHUT: a->shut(); break;
  case K_APP: { char*v[2]={0,0}; mix(a->app(1+rnd()%3,v)); break; }
  case K_FTILES: a->ftiles(); break;
  case K_FRES: a->fres(rnd()%32); break;
  case K_CTILES: a->ctiles(); break;
  case K_LRES: a->lres(rnd()%32); break;
  case K_REST: a->rest(); break;
  case K_REGTEXT: a->regtext(); break;
  case K_LOOP: { u16 r=a->loop(rnd()%32,rnd()%32); mix(r); break; }
  }
}
int main(int c,char**v){ h_init(); softassert=1; int runs=c>1?atoi(v[1]):300; patchall();
  Snap s0=snap(); int bad=0,tot=0;
  for(int kind=0;kind<K_N;kind++){ int kb=0; for(int r=0;r<runs;r++){ uint32_t seed=r*7919+kind*131+1; setcw(0x27f);
      restore(s0); run(&O,seed,kind); uint64_t ro=acc; Snap o=snap(); restore(s0); run(&N,seed,kind); uint64_t rn=acc;
      int d=cmp(o,0,3); tot++; if(d||ro!=rn){ kb++; printf("BAD %s seed %u hash %llx %llx\n",nm[kind],seed,ro,rn);} free(o.g);free(o.a); }
    printf("%s: %d bad of %d\n",nm[kind],kb,runs); bad+=kb; }
  printf("total %d runs, %d bad\n",tot,bad); return bad!=0; }
