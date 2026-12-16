// Differential test for Texture_Load*, Object_GetWorldMatrix/GetBoundingSphere/RaySphereHit and
// Demo_ReadFrame/Demo_Start: original at 0x46c343 etc. against src/main/{hal_helper,main,demo}.c
// from the same state. Run: tools/platform/diff/run.sh t_misc [runs]
#include "h.h"
#include <stdarg.h>
#include "platform/base.h"
#include "platform/gsys.h"
#include "platform/input.h"
#include "platform/game.h"
#include "main/hal_helper.c"
#include "main/main.c"
#include "main/demo.c"

static int __cdecl h_sprintf(char*b,const char*f,...){va_list a;va_start(a,f);int r=vsprintf(b,f,a);va_end(a);return r;}
// resource stub: one blob served by name
static u8* blob; static u32 bloblen;
static u32 __stdcall h_len(int g,char*n){ return bloblen; }
static u32 __stdcall h_size(int g,char*n){ return bloblen; }
static int __stdcall h_load(u32 t,u16*a,int g,char*n,u16 f){ return 77; }
static u8 __stdcall h_get(u32 t,u16*a,int s,u32 o,u32 l,void*d){ memcpy(d,blob+o,l); return 1; }
static u8 __stdcall h_unload(u32 t,int s){return 1;}
static void* __cdecl h_dataload(char*n){ void*p=h_malloc(bloblen,0); memcpy(p,blob,bloblen); return p; }
static void __cdecl h_volapply(void){}
static uint32_t srand_seed; static void __cdecl h_srand(uint32_t x){ srand_seed=x; }
static uint64_t acc;
static void mix(uint64_t v){ acc=acc*0x100000001b3ull+v+0x9e37; }
static u32 __fastcall h_mat(HalMaterial*m,HalTexInfo*t,u32 r){
  mix(m->flags); mix(*(u32*)&m->scaleU); mix(*(u32*)&m->scaleV); mix(m->unk_0c); mix(m->unk_10);
  int n=strnlen(m->name,16); mix(n); for(int i=0;i<n;i++) mix((u8)m->name[i]);
  for(int i=0;i<8;i++) mix((u32)t->mip[i]); mix((u32)t->palette); mix(t->width); mix(t->height); mix(t->flags);
  n=strnlen(t->name,16); mix(n); for(int i=0;i<n;i++) mix((u8)t->name[i]);
  return (u32)(acc&0x7ff); }

// one bitmap record: size, HalTexInfo(0x34), name(16), pixels
static u32 mkrec(u8*p,int idx){ u32 pix=16*(1+rnd()%6); u32 sz=4+0x34+16+pix; memset(p,0,sz+8); *(u32*)p=sz; u8*t=p+4;
  for(int i=0;i<8;i++) ((u32*)t)[i]= rnd()%3?0x38+i*4:0; ((u32*)t)[8]=rnd()%2?0x34:0; ((u32*)t)[9]=0x34; // name offset
  *(u16*)(t+0x28)=1+rnd()%100; *(u16*)(t+0x2a)=8*(1+rnd()%12); t[0x2c]=1; *(u16*)(t+0x2e)=(rnd()%6)|(rnd()%2?0x8000:0)|(rnd()%3?0x2000:0);
  char nm[17]; snprintf(nm,17,"tx%d_%u",idx,rnd()%100000); memcpy(p+0x38,nm,16); return sz; }
static long retsum;
typedef struct{ u16(__cdecl*lr)(char*,char*,u16); u16*(__cdecl*ls)(char*,char*,u16*,u16,s32); void(__cdecl*lst)(char*,char*,u16,u16*,s32,u16);
  void*(__cdecl*wm)(void*,void*); f32*(__cdecl*bs)(s32*); f32(__cdecl*ray)(s32*,f32*,f32*); void(__cdecl*rf)(s32,u8*); void(__cdecl*ds)(s32);} Api;
Api O={(void*)0x46c343,(void*)0x46c416,(void*)0x46c68d,(void*)0x465e03,(void*)0x465e74,(void*)0x465feb,(void*)0x4663c8,(void*)0x46625a},
    N={Texture_LoadResource,Texture_LoadSet,Texture_LoadStrip,Object_GetWorldMatrix,Object_GetBoundingSphere,Object_RaySphereHit,Demo_ReadFrame,Demo_Start};
// stack addresses stored in heap records (dangling name pointers) differ between runs
static void scrub(void){ uint32_t*w=(uint32_t*)ARENA; for(uint32_t i=0;i<(*brk_-ARENA)/4+8;i++) if((w[i]>>24)>=0xf0) w[i]=0; }
static void hashmem(void*p,int n){ for(int i=0;i<n;i++) mix(((u8*)p)[i]); }
static void run(Api*a,uint32_t seed,int kind){
  rs=seed; acc=1; g_LevelResGroup=4; g_GameThreadId=5;
  if(kind==0){ // Texture_LoadResource
    blob=malloc(512); bloblen=mkrec(blob,0); char nm[20]; snprintf(nm,20,"newname%u",rnd()%1000);
    u16 id=a->lr("res",rnd()%2?nm:NULL,rnd()%2?rnd()&0xffff:0); mix(id);
  } else if(kind==1){ // LoadSet
    int n=1+rnd()%8; blob=malloc(8192); u32 off=0; for(int i=0;i<n;i++){ u32 sz=mkrec(blob+off,i); off+=(sz+7)&~3u; } bloblen=off+(rnd()%16); memset(blob+off,0,16);
    u16*ids=NULL; if(rnd()%2) ids=h_malloc(64,0); int share=rnd()%3==0?0:(int)(rnd()%4);
    char fmt[8]; snprintf(fmt,8,"set%u",rnd()%10);
    u16*r=a->ls("set",rnd()%3?fmt:NULL,ids,rnd()%2?rnd()&0xffff:0,share); mix((u32)r); for(int i=0;i<n+1;i++) mix(r[i]);
  } else if(kind==2){ // LoadStrip
    blob=malloc(8192); u32 sz=mkrec(blob,0); u16 fh=8*(1+rnd()%4); *(u16*)(blob+4+0x2a)=fh*(1+rnd()%7); bloblen=sz+64*0; memset(blob+sz,0,8);
    u16*ids=h_malloc(64,0); a->lst("strip","anim",fh,ids,1+rnd()%9,rnd()%2?rnd()&0xffff:0); for(int i=0;i<10;i++) mix(ids[i]);
  } else if(kind==3){ // Object_GetWorldMatrix
    int depth=rnd()%6; u8*prev=NULL; u8*nodes[8]; for(int i=0;i<=depth;i++){ u8*nd=h_malloc(0x60,0); memset(nd,0,0x60); for(int k=0;k<12;k++) *(f32*)(nd+0x1c+k*4)=frnd(-3,3); nodes[i]=nd; }
    for(int i=0;i<depth;i++) *(u8**)(nodes[i]+8)=nodes[i+1];
    u8*scr=h_malloc(0x60,0); memset(scr,0xcc,0x60); u8*r=a->wm(nodes[0],scr); mix((u32)r); hashmem(r,0x30);
  } else if(kind==4||kind==5){ // bounding sphere / ray
    u8*model=h_malloc(0x60,0); memset(model,0,0x60); *(f32*)(model+0x48)=frnd(0,50); for(int k=0;k<3;k++) *(f32*)(model+0x4c+k*4)=frnd(-20,20);
    int cnt=rnd()%4==0?0:rnd()%0x7f; g_SphereFreeCount=cnt; for(int i=0;i<128;i++) g_SphereSlotStack[i]=1+rnd()%64;
    for(int i=0;i<64*4;i++) g_SphereCache[i]=frnd(-1,1); g_SphereOverflow[0]=1;
    int n=3; for(int o=0;o<n;o++){ u8*ob=h_malloc(0x80,0); memset(ob,0,0x80); *(u8**)ob=model; *(u16*)(ob+8)=(rnd()%2?0x40:0)|(rnd()&0x3f); ob[0xb]=rnd()%4==0?1+rnd()%64:0;
      for(int k=0;k<12;k++) *(f32*)(ob+0x28+k*4)=frnd(-3,3);
      for(int c=0;c<2;c++){
        if(kind==4){ f32*s=a->bs((s32*)ob); mix((u32)s); hashmem(s,16); }
        else { f32 org[3]={frnd(-40,40),frnd(-40,40),frnd(-40,40)}, dir[3]={frnd(-5,5),frnd(-5,5),frnd(-5,5)}; if(rnd()%5==0){ org[0]=*(f32*)(ob+0x28+36);org[1]=*(f32*)(ob+0x28+40);org[2]=*(f32*)(ob+0x28+44);} 
          f32 r=a->ray((s32*)ob,org,dir); mix(*(u32*)&r); if(getenv("DBG")) printf("  ray %08x %g\n",*(u32*)&r,r); } } }
    mix(g_SphereFreeCount);
  } else if(kind==6){ // Demo_ReadFrame
    u8*demo=h_malloc(900*12,0); for(int i=0;i<900*12;i++) demo[i]=rnd(); int pad=rnd()%4;
    int fr[]={0,5,0x347,0x348,0x349,899,900,950}; g_DemoFrame=rnd()%3?fr[rnd()%8]:(int)(rnd()%900);
    for(int p=0;p<4;p++){ g_JoystickStates[p].buttons=rnd()%2?rnd():0; g_JoystickStates[p].valid=rnd()%3?1:rnd()%3; g_JoystickStates[p].x=rnd(); g_JoystickStates[p].axisMask=rnd(); }
    g_MouseState.buttons=rnd()%3==0?rnd():0; g_KeyboardState.charCount=rnd()%3==0?rnd():0; g_LoopEvents=rnd(); g_MissionResult=rnd();
    a->rf(pad,demo);
  } else if(kind==7){ // Demo_Start
    blob=malloc(900*12+16); bloblen=900*12+16; for(u32 i=0;i<bloblen;i++) blob[i]=rnd(); g_GameInfo.flags=rnd(); g_GameInfo.cheatFlags=rnd(); *(u32*)&g_GameInfo.volume[0]=rnd();
    g_JoystickStates[0].x=5; a->ds(rnd()%6);
  }
}
int main(int c,char**v){ h_init(); softassert=1; int runs=c>1?atoi(v[1]):300; int only=c>2?atoi(v[2]):-1;
  patch(0x59e470,h_sprintf); patch(0x5873f0,h_len); patch(0x587480,h_size); patch(0x586e60,h_load); patch(0x587500,h_get); patch(0x5872d0,h_unload);
  patch(0x469116,h_dataload); patch(0x5698b0,h_mat); patch(0x43bd11,h_volapply); patch(0x59dca0,h_srand);
  Snap s0=snap(); int bad=0,tot=0; const char*nm[]={"LoadResource","LoadSet","LoadStrip","WorldMatrix","BoundingSphere","RaySphereHit","Demo_ReadFrame","Demo_Start"};
  for(int kind=0;kind<8;kind++){ int kb=0; for(int r=0;r<runs;r++){ uint32_t seed=r*7919+kind*131+1; for(int cw=0;cw<2;cw++){
      setcw(cw?0x7f:0x27f); restore(s0); run(&O,seed,kind); scrub(); uint64_t ro=acc; Snap o=snap(); restore(s0); run(&N,seed,kind); scrub(); uint64_t rn=acc;
      int d=cmp(o,0,3); tot++; if(d||ro!=rn){ kb++; printf("BAD %s seed %u cw %d hash %llx %llx\n",nm[kind],seed,cw,ro,rn);} free(o.g);free(o.a); } }
    printf("%s: %d bad of %d\n",nm[kind],kb,runs*2); bad+=kb; }
  printf("total %d runs, %d bad\n",tot,bad); return bad!=0; }
