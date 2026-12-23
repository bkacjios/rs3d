// L3d_Load (with L3d_LinkZones, Map_AllocNode, L3d_MarkTiles*), L3d_UpdateTriggersAt and
// WorldActor_Handler on the actor files, maps and model packages of the 20 levels and the
// frontend scenes bridge, hangar and starwars. Seeds 1 and 2 use the file as it is, later ones change
// positions, types and flags of its records. usage: tests/simulation/run.sh t_l3d [seeds, default 6]
#include "h.h"
#include "files.h"
#include "world/l3d.c"
s32 g_FrameTicks = 1;   // GameLoop.c
static f32*viewer; static int mutate; static const char*lvname;
static u16*zones0;
ObjFrame* __cdecl Player_GetFrame(s32 p){ mix32(p); return (ObjFrame*)viewer; }
f32* __cdecl Cutscene_NoOp(void){ return viewer; }
static long nspawn; u16 __cdecl Actor_Spawn(void*a){ mix32(0x5a); mix32((u32)a); nspawn++; return 1; }
s32 __cdecl Actor_CheckSpawnCondition(void*a){ mix32((u32)a); return h_rand()%2; }
s32 __cdecl Actor_GetStageCount(void*a){ return ((s32(__cdecl*)(void*))0x4c12c3)(a); }
void __cdecl Actor_ApplyEventResult(void*a,u8 s){ mix32((u32)a+s); }
void __cdecl Radar_ClearMarkers(void){ mix32(0xc1); }
void __cdecl Radar_AddMarker(void*a){ mix32((u32)a); }
u16* __cdecl Player_GetZoneList(s32 p){ return zones0; }
static s32 __cdecl s_loadmodels(void){ mix32(0x10ad); mix32((u32)*(void**)0x704040); mix32(*(u32*)0x70405c); return 1; }
void __cdecl L3d_MarkTiles4000(f32 a,f32 b,f32 c,f32 d){ ((void(__cdecl*)(f32,f32,f32,f32))0x4d4e2b)(a,b,c,d); }
void __cdecl L3d_MarkTiles8000(f32 a,f32 b,f32 c,f32 d){ ((void(__cdecl*)(f32,f32,f32,f32))0x4d4c90)(a,b,c,d); }
const char* __cdecl Frontend_GetTurretModelName(u8 t){ return ((const char*(__cdecl*)(u8))0x432c4b)(t); }
static long nwreck;
u8 __cdecl Cutscene_CreateTurret(const char*n,char*d,void*o,s32 c){ mixs(n); mix32((u32)o); mix32(c); if(h_rand()%3)return 0; strcpy(d,n?n:"x"); nwreck++; return 1; }
u16 __cdecl List_Insert(u16 l,GameObj*o){ mix32(l); mix32((u32)o); mix32((u32)o->inst); return 5; }
static long ndel; void __cdecl Obj_Delete(u16 id){ mix32(0xde1); mix32(id); ndel++; }
u32 __cdecl Sfx_AttachCraftGlows(void*g,ModelInst*i){ mix32((u32)g); mix32((u32)i); *(u8*)g=h_rand()%2?0xff:0; return 1; }
void __cdecl Sfx_FreeGlows(void*g){ mix32((u32)g+1); }
void __cdecl Sfx_AnimateGlows(void*g,void*i,f32 dt){ mix32((u32)g+2); mix32((u32)i); mix(&dt,4); }
void __cdecl Sfx_DrawGlows(void*g,ModelInst*i,void*v){ mix32((u32)g+3); mix32((u32)i); mix32((u32)v); }
static s32 __cdecl s_draw(void*v,ModelInst*i,ObjFrame*f,f32 r){ mix32((u32)v); mix32((u32)i); mix32((u32)f); mix(&r,4); return h_rand()%3!=0; }
static void __fastcall s_print(const char*t){ mixs(t); }
// the file as read from disk, with changed records when mutate is set
static uint32_t ms; static uint32_t mr(void){ ms=ms*1664525u+1013904223u; return ms>>8; }
static f32 mf(void){ int k=mr()%4; f32 v=(f32)((int)(mr()%400)-200); return k==0?v*4:k==1?v:v*1.37f; }
static uint8_t __stdcall l_get(uint32_t t,uint16_t*a,int s,uint32_t o,uint32_t l,void*d){
  uint8_t r=h_get(t,a,s,o,l,d); int n=strlen(h_cur); if(!mutate||n<4||strcmp(h_cur+n-4,"/dat"))return r;
  static const uint16_t ty[]={0,0xc,0xd,0x13,0x14,0x21,0x28,0x2a,0x2b,0x2e,0x32,0x33,0x41,0x42,0x44,0x4a,0x4b,0x4c,0x18,0x60,0xffff};
  uint32_t*f=d; static const int tab[5]={0,4,6,12,14};
  for(int i=0;i<5;i++){ uint32_t c=f[tab[i]]; if(!c)continue; uint8_t*tb=(uint8_t*)d+f[tab[i]+1]; for(uint32_t k=0;k<c;k++){ uint8_t*rec=tb+((uint32_t*)tb)[k]; f32*p=(f32*)(rec+0x10);
    if(mr()%5==0){ p[0]=mf(); p[2]=mf(); }
    if(i==0){ if(mr()%3==0)*(uint16_t*)rec=ty[mr()%21]; if(mr()%6==0)*(uint32_t*)(rec+0x4c)^=4; if(mr()%12==0)*(uint32_t*)(rec+0x4c)^=2; if(mr()%12==0)*(uint32_t*)(rec+0x5c)=0; if(mr()%20==0&&*(u8*)0x7041cf)*(uint32_t*)(rec+0xc)=0; if(mr()%4==0){ f32*q=(f32*)(rec+0x28); q[mr()%3]=q[mr()%3]; q[mr()%3]=0.5f+mr()%8*0.3f; } }
    if(i==3){ if(mr()%3==0)*(uint16_t*)rec=4+mr()%2; if(mr()%4==0)*(uint32_t*)(rec+0x34)^=0x80; if(mr()%9==0&&*(u8*)0x7041cf)*(uint32_t*)(rec+0xc)=0; }
    if(i==4&&mr()%4==0)*(uint32_t*)(rec+0x20)^=4; } }
  return r; }
typedef struct{ void*(__cdecl*load)(const char*); s32(__cdecl*h)(GameObj*,s16,void*); void(__cdecl*trig)(const f32*); }Api;
static Api O={(void*)0x4cab56,(void*)0x4cc0fc,(void*)0x4cbbcc},N={L3d_Load,WorldActor_Handler,L3d_UpdateTriggersAt};
static long nobj,nnoinst,npend,nactors;
static void run(Api*a,int sd){ rs=sd*31+7; h_rs=sd; H=1; matn=0; mutate=sd>2; ms=sd*977; nspawn=nwreck=ndel=nobj=nnoinst=0;
  int scene=lvname[0]=='f'; *(u8*)0x7041cf=scene||sd%4==0; *(u8*)0x7041e0=scene||sd%8==7; *(u8*)0x704200=rnd()%2; *(u32*)0x705508=rnd()%3;
  for(int i=0;i<3;i++)((f32*)0x704000)[i]=frnd(0.2f,1);
  ((void(__cdecl*)(void))0x46f820)();
  ((void(__cdecl*)(s32))0x4d8948)(sd%5==4?20:6000);
  void*r=a->load(lvname); mix32((u32)r); if(r){ nactors=*(u32*)r; return; }
  LevelFile*f=*(LevelFile**)0x704040; npend=g_PendingCount; nactors=f->numActors;
  for(int i=0;i<6;i++){ f32 p[3]={frnd(g_TrigGridX-20,g_TrigGridMaxX+20),0,frnd(g_TrigGridZ-20,g_TrigGridMaxZ+20)}; a->trig(p); }
  GameObj*o=h_malloc(64*sizeof*o,0); u8*mem=h_malloc(64*128,0); memset(o,0,64*sizeof*o); int n=0; f32*dt=h_malloc(4,0); u32*dm=h_malloc(64,0); ObjHitMsg*hit=h_malloc(sizeof*hit,0);
  for(u32 i=0;i<f->numActors&&n<64;i++){ ObjectActor*act=f->actors.ptr[i].ptr; if(act->flags&2||rnd()%4==0&&f->numActors>80)continue; if(act->model&&(u32)act->model<0x400000)continue; if(!act->model)continue;
    o[n].data=mem+n*128; o[n].id=n+50; s32 q=a->h(&o[n],1,act); mix32(q); if(q)n++; else nnoinst++; }
  nobj=n;
  for(int s=0;s<60;s++){ if(s%25==0&&n){ f32*p=(f32*)(o[rnd()%n].data+8); for(int k=0;k<3;k++)viewer[k]=p[k]+frnd(-20,20); if(s==25)viewer[0]+=5000; }
    for(int i=0;i<n;i++){ if(o[i].id==0xffff)continue; void*d; int m=rnd()%12; *dt=frnd(0.01f,0.1f); dm[0]=rnd(); hit->sourceId=rnd()%3?rnd():-1;
      s16 msg=m<8?3:m<10?4:m<11?5:6; d=msg==3?(void*)dt:msg==4?(void*)dm:(void*)hit; long dd=ndel; mix32(a->h(&o[i],msg,d)); mix32(hit->sourceId); if(dd!=ndel||rnd()%200==0)mix32(a->h(&o[i],2,NULL)); } }
}
static char nb[23][32];
int main(int ac,char**av){ h_init(); h_files(); patch(0x587500,l_get);
  static const struct{uint32_t a;void*f;}P[]={{0x4d9d30,Player_GetFrame},{0x42a0a8,Cutscene_NoOp},{0x4c0cb6,Actor_Spawn},{0x4c17fd,Actor_ApplyEventResult},{0x4c1435,Actor_CheckSpawnCondition},{0x477981,Radar_ClearMarkers},{0x47798f,Radar_AddMarker},{0x4d9d6a,Player_GetZoneList},{0x4c0100,s_loadmodels},{0x42edb4,Cutscene_CreateTurret},{0x46d459,List_Insert},{0x46e051,Obj_Delete},{0x4815a1,Sfx_AttachCraftGlows},{0x481b7b,Sfx_FreeGlows},{0x481c4e,Sfx_AnimateGlows},{0x481d18,Sfx_DrawGlows},{0x4715b2,s_draw},{0x56f5c0,s_print}};
  for(unsigned i=0;i<sizeof P/sizeof*P;i++)patch(P[i].a,P[i].f);
  *(u16*)(0x7071a0+0x14)=0x0a0a; h_garbage(); Snap s0=snap(); int bad=0,tot=0,asr=0,ns=ac>1?atoi(av[1]):6; long to=0,ta=0,tp=0,tw=0,tn=0,td=0,ts=0;
  for(int lev=0;lev<23;lev++){ if(lev<20)sprintf(nb[lev],"level/lv_%c","0123456789abcdefghij"[lev]); else strcpy(nb[lev],lev==20?"frontend/bridge":lev==21?"frontend/hangar":"frontend/starwars"); lvname=nb[lev];
    restore(s0); setcw(0x27f); *(s32*)0x704264=lev<20?lev:0;
    // the map as World_Load sets it up
    { viewer=h_malloc(64,0); zones0=h_malloc(0x80,0); memset(viewer,0,64); }
    if(lev<20){ char p[64]; sprintf(p,"level/lv_%c/hmp","0123456789abcdefghij"[lev]); uint32_t sz=h_size(0,p); u8*hm=h_malloc(sz+64,0); FILE*fp=h_open(p); fread(hm,1,sz,fp); fclose(fp);
      u16 w=*(u16*)(hm+0x24),h=*(u16*)(hm+0x26); u8**g=(u8**)0x703fa0; g[0]=hm+0x28; g[1]=hm+*(u32*)(hm+0x1c); *(u16*)0x703fd8=w; *(u16*)0x703fda=h;
      f32 x=*(f32*)hm,z=*(f32*)(hm+8); f32*b=(f32*)0x703fc0; b[0]=x;b[2]=w*2.0f;b[1]=x+b[2]; b[3]=z;b[5]=h*2.0f;b[4]=z+b[5]; *(f32*)0x703fb0=*(f32*)(hm+0x10); }
    else { *(u16*)0x703fd8=0; *(u16*)0x703fda=0; memset((void*)0x703fc0,0,24); }
    Snap s1=snap();
    for(int cw=0;cw<2;cw++)for(int sd=1;sd<=ns;sd++){ setcw(cw?0x7f:0x27f); softassert=0;
      restore(s1); run(&O,sd); uint32_t h=H; Snap o=snap(); restore(s1); run(&N,sd);
      printf("cw%d %s seed%d %s actors %ld pending %ld objects %ld unknown models %ld deleted %ld spawned %ld",cw,lvname,sd,h==H?"ok":"HASH",nactors,npend,nobj,nnoinst,ndel,nspawn); int d=cmp(o,0,6); tot++; bad+=d||h!=H; fflush(stdout);
      to+=nobj; ta+=nactors; tw+=nwreck; tn+=nnoinst; td+=ndel; ts+=nspawn; tp+=npend; free(o.g);free(o.a); }
    free(s1.g);free(s1.a); }
  printf("tot %d bad %d; records %ld, pending %ld, spawned %ld; WorldActors %ld (wreck models %ld, unknown models %ld, deletions %ld)\n",tot,bad,ta,tp,ts,to,tw,tn,td); return bad!=0; }
