// World_*, Water_*, TileLight_*/TileCache_* on the 20 real level maps, random camera. Arg: seeds per map.
#include "h.h"
#include <stdarg.h>
#include "world/tile_cache.c"
#include "world/tile_light.c"
u16 __cdecl List_Insert(u16 l,GameObj*o){ abort(); } void __cdecl Obj_Delete(u16 id){ abort(); }   // DLight_Handler: t_dlight.c
#include "world/world_draw.c"
#undef WORLD_C
#include "world/world_load.c"
#undef g_WaterHeights
#undef g_TileMap
#undef g_TileRecords
#undef g_MapWidth
#undef PlayerCraft
#include "world/world_water.c"
void* __cdecl TileCache_Free_(void);
void* __cdecl World_AgeTiles(void){ return ((void*(__cdecl*)(void))0x4d57d2)(); }
void __cdecl World_InitMapNodes(s32 n){ ((void(__cdecl*)(s32))0x4d8948)(n); }
s32 __cdecl World_ScanLeftEdge(HalVec3*a,HalVec3*b,s32 i){ return ((s32(__cdecl*)(HalVec3*,HalVec3*,s32))0x4d616a)(a,b,i); }
s32 __cdecl World_ScanRightEdge(HalVec3*a,HalVec3*b,s32 i){ return ((s32(__cdecl*)(HalVec3*,HalVec3*,s32))0x4d62b4)(a,b,i); }
void __cdecl World_UpdateLod(void*v){ ((void(__cdecl*)(void*))0x4d8aaf)(v); }
static void __cdecl h_textures(u8*map,u32 n,const char*nm){ u16*c=*(u16**)(map+12); for(u32 i=0;i<n;i++)c[i*2+1]=(i*7+strlen(nm))&0x7ff; }
void __cdecl WorldPc_LoadTextures(const WorldMap*m,u32 n,const char*nm){ h_textures((u8*)m,n,nm); }
static int __cdecl h_sprintf(char*b,const char*f,...){va_list a;va_start(a,f);int r=vsprintf(b,f,a);va_end(a);return r;}
#define B RE_ROOT "/work/extracted/DATA_OUT/files/data/"
static char cur[512]; static long H; static void mix(const void*p,int n){ const u8*b=p; while(n--)H=H*16777619^*b++; }
static FILE*op(const char*n){char p[900];snprintf(p,900,B "%s",n);return fopen(p,"rb");}
static u32 __stdcall h_len(int g,char*n){ FILE*f=op(n); if(!f){printf("no %s\n",n);exit(1);} fseek(f,0,2); u32 r=ftell(f); fclose(f); return r;}
static int __stdcall h_load(u32 t,u16*a,int g,char*n,u16 f){ strcpy(cur,n); return 7; }
static u8 __stdcall h_get(u32 t,u16*a,int s,u32 o,u32 l,void*d){ FILE*f=op(cur); fread(d,1,l,f); fclose(f); return 1;}
static u8 __stdcall h_unload(u32 t,int s){return 1;}
static int wdepth,wamp; static s32 actor[64];
static s32*__cdecl h_find(const char*n){ if(wdepth<0)return 0; actor[24]=wdepth; actor[25]=wamp; *(f32*)&actor[26]=0.7f; *(f32*)&actor[27]=-0.43f; return actor; }
static void __cdecl h_l3d(const char*n){ mix(n,strlen(n)); float X=*(f32*)0x703fc8,Z=*(f32*)0x703fd4,x0=*(f32*)0x703fc0,z0=*(f32*)0x703fcc;
 for(int i=0;i<6;i++){ float a=x0+frnd(0,X*0.8f),b=z0+frnd(0,Z*0.8f); ((void(__cdecl*)(f32,f32,f32,f32))(i&1?0x4d4c90:0x4d4e2b))(a,a+frnd(1,X/5),b,b+frnd(1,Z/5)); } }
static u16 __cdecl h_glow(char*n){ mix(n,strlen(n)); return 0; }
static u8 __fastcall h_border(u32 r,u32 g,u32 b){ u8 x[3]={r,g,b}; mix(x,3); return 1; }
static u8 __fastcall h_fogon(u32 r){ u8 x=r; mix(&x,1); return 1; }
static u32 __fastcall h_fog(u32 r,u32 g,u32 b,f32 s,f32 e){ u8 x[3]={r,g,b}; mix(x,3); mix(&s,4); mix(&e,4); return 0; }
static u16 __cdecl h_create(void*h,void*p,u16 f,s32 pr){ s8 q=pr; mix(&h,4);mix(&p,4);mix(&f,2);mix(&q,1); return 0x123; }
static s32 __cdecl h_send(u32 l,u32 m,void*d){ u16 a[2]={l,m}; mix(a,4);mix(&d,4); return 1; }
static u8 __cdecl h_ready(void){ return 1; } static u8 __cdecl h_tow(void){ return rnd()%2; }
typedef struct{void(__cdecl*init)(s32);void(__cdecl*upd)(f32);HeightPatch*(__cdecl*draw)(HalVec3*,HeightPatch**,f32);s32(__cdecl*handler)(GameObj*,s16,DrawMsgArgs*);}Api;
Api O={(void*)0x4d7be6,(void*)0x4d92a3,(void*)0x4d5543,(void*)0x4d4fc6},N={World_Init,Water_Update,World_Draw,World_Handler};
static long nt,nn;
static void run(Api*a,int lev,uint32_t seed,int steps){ rs=seed; H=1; nt=nn=0;
  g_CurrentLevelId=lev; *(u8*)0x7041cf=seed%4==3; *(u32*)0x70423c=seed%3==0?0x10000000:0; *(u32*)0x704240=0;
  wdepth=seed%3==1||lev==10?-1:1+rnd()%100; wamp=rnd()%9;
  {int q=rnd()%4; a->init(q==0?40:q==1?150:1000); if(q==2)g_WorldMaxTiles=9;};
  u8*cam=h_malloc(0x100,0); memset(cam,0,0x100); g_ViewCamera=(void*)cam; f32*m=(f32*)(cam+0x28);
  HalView*v=h_malloc(0x100,0); memset(v,0,0x100);
  GameObj*ob=h_malloc(64,0); memset(ob,0,64); HalNode*root=h_malloc(0x4c,0); memset(root,0,0x4c); HalNode**hd=h_malloc(16,0); *hd=root; DrawMsgArgs*msg=h_malloc(sizeof*msg,0); memset(msg,0,sizeof*msg); msg->view=v; msg->drawList[VPLIST_SECOND]=hd;
  a->handler(ob,1,0);
  WorldMap*w=&world_hmap; HeightPatch**far=h_malloc(16,0);
  for(int s=0;s<steps;s++){ *(u32*)0x704fe4=s;
    if(s%6<3){ float y=frnd(-3.2f,3.2f),p=frnd(-1.2f,1.2f); if(rnd()%5==0)p*=1.3f; if(rnd()%7==0){y=0;p=0;}
    float cy=cosf(y),sy=sinf(y),cp=cosf(p),sp=sinf(p); f32 R[9]={cy,sy*sp,sy*cp, 0,cp,-sp, -sy,cy*sp,cy*cp}; memcpy(m,R,36); }
    m[9]=w->boxMinX+frnd(-10,w->boxSizeX+10); m[10]=w->origin.y+frnd(-1,w->heightScale*1.3f); m[11]=w->boxMinZ+frnd(-10,w->boxSizeZ+10);
    if(rnd()%9==0)*(f32*)0x6507f4=frnd(0.5f,1.0f);
    a->upd(frnd(0.01f,0.2f)); v->fovDeg=frnd(30,80);
    if(s&1){ HalVec3 c={0}; far[0]=0; HeightPatch*q=0; if(lev!=10)q=a->draw(&c,far,v->fovDeg); mix(&q,4);mix(&c,12); for(;q;q=q->next)nt++; for(q=far[0];q;q=q->next)nn++; }
    else{ *hd=root; a->handler(ob,4,msg); }
  } }
int main(int ac,char**av){ h_init(); patch(0x59e470,h_sprintf);patch(0x5873f0,h_len);patch(0x586e60,h_load);patch(0x587500,h_get);patch(0x5872d0,h_unload);
 patch(0x4cba48,h_find);patch(0x4cab56,h_l3d);patch(0x414850,h_glow);patch(0x56ea70,h_border);patch(0x56ea60,h_fogon);patch(0x56e9e0,h_fog);patch(0x46db96,h_create);patch(0x46d80a,h_send);patch(0x573d40,h_ready);patch(0x41e33c,h_tow);patch(0x4d8c87,h_textures);
 softassert=0; Snap s0=snap(); int bad=0,tot=0; int ns=ac>1?atoi(av[1]):3;
 for(int cw=0;cw<2;cw++)for(int lev=0;lev<20;lev++)for(uint32_t sd=1;sd<=(uint32_t)ns;sd++){ uint32_t seed=sd*7+lev; setcw(cw?0x7f:0x27f);
   restore(s0); run(&O,lev,seed,60); long h1=H,a=nt,b=nn; Snap o=snap(); restore(s0); run(&N,lev,seed,60);
   printf("cw%d lev%d seed%u %s tiles %ld/%ld near %ld/%ld",cw,lev,seed,h1==H?"ok":"HASH",a,nt,b,nn); int d=cmp(o,0,6); tot++; bad+=d||h1!=H; fflush(stdout); free(o.g);free(o.a); }
 printf("tot %d bad %d\n",tot,bad); return bad!=0; }
