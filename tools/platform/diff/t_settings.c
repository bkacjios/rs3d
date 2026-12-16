// Differential test for Game_GetSetting / Game_SetSetting / Game_SetExplainLine (src/pc/game_settings.c) against the original.
// Roster_* and Settings_Apply are replaced by tracing stubs. Run: tools/platform/diff/run.sh t_settings [runs]
#include "h.h"
#include <stdarg.h>
#include "platform/base.h"
#include "platform/gsys.h"
#include "platform/input.h"
#include "platform/game.h"
#include "pc/game_settings.c"

static uint64_t acc; static void mix(uint64_t v){ acc=acc*0x100000001b3ull+v+0x9e37; }
static void __cdecl s_query(s32 w,s32 i,s32 f,u32*o){ mix(1);mix(w);mix(i);mix(f);mix((u32)o); if(o)*o=w*7+i; }
static void __cdecl s_scan(void){ mix(2); }
static void __cdecl s_cmd(s32 o,s32 i,s32 f,s32 a){ mix(3);mix(o);mix(i);mix(f);mix(a); }
static void __cdecl s_save(void){ mix(4); }
static void __cdecl s_apply(void){ mix(5); }
static int __cdecl h_sprintf(char*b,const char*f,...){va_list a;va_start(a,f);int r=vsprintf(b,f,a);va_end(a);return r;}
static void mixs(const char*s){ mix(s?strlen(s):999); if(s) for(;*s;s++) mix((u8)*s); }
static void* __cdecl s_find(const char*n){ mix(6); mixs(n); return rnd()%4?(void*)0x1111:NULL; }
static s32 __cdecl s_setval(void*o,s32 m,const char*t,s32 b,s32 c,s32 d){ mix(7); mix((u32)o); mix(m); mixs(t); mix(b); mix(c); mix(d); return 0; }
static char trbuf[8][32]; static int trn;
static char* __cdecl s_text(s32 i){ mix(8); mix(i); char*b=trbuf[trn++&7]; snprintf(b,32,"Text%d",i); return b; }
typedef s32(__cdecl*ExplFn)(char*);
typedef s32(__cdecl*GetFn)(s32,s32,s32,s32,u32*); typedef s32(__cdecl*SetFn)(s32,s32,s32,s32,u32);
static void runExpl(ExplFn f,uint32_t seed){
  rs=seed; acc=1; *(s32*)0x608d8c=rnd()%5!=0; *(s32*)0x703968=rnd()%5; *(s8*)0x70396c=(s8)(rnd()%5)-1;
  for(int i=0;i<11*0x64;i++) *(u8*)(0x703970+i)=rnd()%3==0?rnd()%6:rnd();
  for(int i=0;i<11;i++){ *(u8*)(0x703970+i*0x64+0x2b+0x20)=0; *(u8*)(0x703970+i*0x64+0x2a)=rnd()%3?rnd()%8:0; for(int k=0;k<5;k++) *(u8*)(0x703970+i*0x64+0x2b+k)='a'+rnd()%26; *(u8*)(0x703970+i*0x64+0x2b+5)=0; }
  char*buf=h_malloc(64,0);
  for(int n=0;n<40;n++){
    char nm[40]; int k=rnd()%6; const char*t=(const char*)0x6056e8; ExplainEntry*e=(ExplainEntry*)t; int ne=0; while(e[ne].name) ne++;
    if(k<2) snprintf(nm,40,"%s",e[rnd()%ne].name); else if(k==2) snprintf(nm,40,"player_%d",1+rnd()%5); else if(k==3) snprintf(nm,40,"selected_player_box"); else snprintf(nm,40,"zz%d",rnd()%3);
    if(rnd()%3==0) snprintf((char*)0x6530c0,0x64,"%s",nm); else if(rnd()%2) snprintf((char*)0x6530c0,0x64,"old%d",rnd()%3);
    char*arg=h_malloc(48,0); strcpy(arg,nm); mix(f(rnd()%7==0?NULL:arg)); mixs((char*)0x6530c0);
  }
}
static void run(GetFn g,SetFn st,uint32_t seed){
  rs=seed; acc=1;
  for(int i=0;i<0x388;i+=4) *(u32*)(0x7035e0+i)=rnd()%3?rnd()&0xffff:rnd()*2654435761u;
  for(int i=0;i<0x626;i++) *(u8*)(0x704280+i)=rnd()%3==0?rnd():rnd()%9;
  *(u8*)0x64aed4=rnd()%4; *(u32*)0x704248=rnd(); *(u32*)0x70424c=rnd(); *(u8*)0x602ccc=1;
  u32*out=h_malloc(64,0);
  for(int n=0;n<60;n++){
    int cat=rnd()%10, a,b,c; c=0;
    switch(cat){ case 0:a=rnd()%5;b=rnd()%34;break; case 1:a=rnd()%5;b=rnd()%5;break; case 2:a=rnd()%5;b=rnd()%6;break;
      case 3:a=rnd()%6;b=0;break; case 4:a=rnd()%8;b=0;break; case 5:a=rnd()%7;b=0;break; case 6:a=rnd()%3;b=rnd()%3;c=rnd()%5;break;
      case 7:a=b=0;break; case 8:a=b=0;break;
      default: a=rnd()%6; b=rnd()%5; c=rnd()%10;
        if(a==2){ if(b==0)c=(rnd()%2)?0:5; else if(b==1)c=0; } break; }
    for(int k=0;k<4;k++) out[k]=0xdeadbeef;
    if(rnd()%2){ s32 r=g(cat,a,b,c,out); mix(r); mix(out[0]); mix(out[1]); mix(*(u32*)0x704248); mix(*(u32*)0x70424c); }
    else { u32 v=rnd()%4?rnd()&0xffff:rnd()*2654435761u; s32 r=st(cat,a,b,c,v); mix(r); mix(*(u8*)0x602ccc); }
  }
}
int main(int c,char**v){ h_init(); int runs=c>1?atoi(v[1]):500;
  patch(0x4daaa2,s_query); patch(0x4db2df,s_scan); patch(0x4dac97,s_cmd); patch(0x4db037,s_save); patch(0x4da20b,s_apply); patch(0x59e470,h_sprintf); patch(0x4ef02a,s_find); patch(0x4ecd46,s_setval); patch(0x48cd2a,s_text);
  Snap s0=snap(); int bad=0;
  for(int r=0;r<runs;r++){ restore(s0); run((GetFn)0x4dca88,(SetFn)0x4dcf42,r*977+1); uint64_t ho=acc; Snap o=snap(); restore(s0); run(Game_GetSetting,Game_SetSetting,r*977+1); uint64_t hn=acc;
    int d=cmp(o,0,3); if(d||ho!=hn){bad++;printf("BAD seed %d %llx %llx\n",r,ho,hn);} free(o.g);free(o.a); }
  printf("Game_Get/SetSetting: %d bad of %d\n",bad,runs);
  int eb=0; for(int r=0;r<runs;r++){ restore(s0); runExpl((ExplFn)0x4dd0d2,r*31+5); uint64_t ho=acc; Snap o=snap(); restore(s0); runExpl(Game_SetExplainLine,r*31+5); uint64_t hn=acc;
    int d=cmp(o,0,3); if(d||ho!=hn){eb++;printf("BAD expl seed %d %llx %llx\n",r,ho,hn);} free(o.g);free(o.a); }
  printf("Game_SetExplainLine: %d bad of %d\n",eb,runs); return bad||eb; }
