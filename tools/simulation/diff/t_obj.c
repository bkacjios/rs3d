// object.c on real packages. stdin: paths of *_HOB files. Run it as
//   find ../work/extracted -name '*_HOB' | sort | tools/simulation/diff/run.sh t_obj
// (exit status 2 and a usage message when stdin names no package).
#include "h.h"
#include <stdarg.h>
#include "main/object.c"
static int __cdecl h_sprintf(char*b,const char*f,...){va_list a;va_start(a,f);int r=vsprintf(b,f,a);va_end(a);return r;}
static char base[512]; static char cur[512];
static FILE* op(const char*n){ char p[900]; snprintf(p,900,"%s/%s",base,n); FILE*f=fopen(p,"rb"); snprintf(cur,512,"%s",n); return f; }
static u32 __stdcall h_exists(int g,char*n){ FILE*f=op(n); if(f){fclose(f);return 1;} return 0;}
static u32 __stdcall h_len(int g,char*n){ FILE*f=op(n); if(!f){printf("no %s\n",n);exit(1);} fseek(f,0,2); u32 r=ftell(f)+0x40; fclose(f); return r;}
static int __stdcall h_load(u32 t,u16*a,int g,char*n,u16 f){ strcpy(cur,n); return g*100+7; }
static u8 __stdcall h_get(u32 t,u16*a,int s,u32 o,u32 l,void*d){ FILE*f=op(strdup(cur)); memset(d,0,l); fread(d,1,l,f); fclose(f); return 1;}
static u8 __stdcall h_unload(u32 t,int s){return 1;}
static u32 matn; static u32 __fastcall h_mat(HalMaterial*m,HalTexInfo*t,u32 r){ return (matn++*37+(u32)(t?t->width+(u32)t->name%977+(u32)t->mip[0]%1009:0)+m->flags)&0x7ff; }
typedef struct{void(__cdecl*load)(char*,void*,u32,u32);ModelInst*(__cdecl*ci)(char*);s32(__cdecl*draw)(void*,ModelInst*,ObjFrame*,f32);s32(__cdecl*grow)(void*,ModelInst*,ObjFrame*,f32,f32);}Api;
Api O={(void*)0x46fa6c,(void*)0x4706d7,(void*)0x4715b2,(void*)0x4719c9},N={Model_LoadPackage,Model_CreateInst,Model_Draw,Model_DrawGrowing};
static long rets;
static void run(Api*a,char*name,uint32_t seed){ rs=seed;rets=0;matn=0; f32 tint[3]={frnd(0,2),frnd(0,2),frnd(0,2)};
  g_OpkgType=seed%3==0?1:0; g_LevelResGroup=4; g_RenderFrameCount=rnd()%100; g_inFrontend=seed%5==4;
  ((void(__cdecl*)(void))0x46f820)();
  a->load(name,rnd()%2?tint:NULL,rnd()%8,rnd()%2?rnd()&0xff0000:0);
  ModelInst*in[64];int n=0; ObjFrame*fr=h_malloc(64*sizeof*fr,0); u32*view=h_malloc(0x100,0); memset(view,0,0x100);
  *(f32*)&view[8]=60; *(f32*)&view[9]=0.1f;*(f32*)&view[10]=90; view[4]=640;view[5]=480;view[6]=320;view[7]=240;
  f32*m=(f32*)&view[11]; m[0]=m[4]=m[8]=1;
  ((void(__cdecl*)(void*))0)==0?0:0;
  for(int b=0;b<25;b++)for(u16 e=g_modelBuckets[b];e!=0xffff;e=g_modelDir[e].next){ char nm[17]={0};memcpy(nm,g_modelDir[e].def,16); for(int k=0;k<2&&n<60;k++){in[n]=a->ci(nm); rets=rets*31+(u32)in[n]; if(in[n])in[n]->flags|=rnd()%2?8:0; if(in[n]&&rnd()%4==0)in[n]->sphereSlot=g_sphereSlotStack[g_SphereFreeCount--]; n++;} }
  rets=rets*31+(u32)a->ci("nosuchmodel");
  for(int f=0;f<40;f++){ view[0]=0; g_RenderFrameCount++; for(int i=0;i<n;i++)if(in[i]){ fr[i].pos=(HalVec3){frnd(-30,30),frnd(-30,30),frnd(-30,120)}; fr[i].fwd=(HalVec3){0,0,1};fr[i].up=(HalVec3){0,1,0};
     rets=rets*31+((i&3)==3?a->grow(view,in[i],&fr[i],frnd(0.1f,2),frnd(0,3)):a->draw(view,in[i],&fr[i],frnd(0.1f,4))); } }
}
int main(int c,char**v){ h_init(); softassert=1; patch(0x59e470,h_sprintf);patch(0x587390,h_exists);patch(0x5873f0,h_len);patch(0x586e60,h_load);patch(0x587500,h_get);patch(0x5872d0,h_unload);patch(0x5698b0,h_mat);
  Snap s0=snap(); long vis=0;
  char ln[900]; int tot=0,bad=0,asr=0; uint32_t seed=1; while(fgets(ln,900,stdin)){ ln[strcspn(ln,"\n")]=0; char*q=strstr(ln,"_HOB"); if(!q)continue; *q=0; char*sl=strstr(ln,"/files/"); *sl=0; snprintf(base,512,"%s/files",ln); char*name=sl+7; 
   for(int cw=0;cw<2;cw++){ seed++; setcw(cw?0x7f:0x27f); restore(s0); run(&O,name,seed); long r=rets; Snap o=snap(); restore(s0); run(&N,name,seed); int d=0; printf("%s seed %u rets %ld %ld used %x\n",name,seed,r,rets,*brk_-ARENA); d=cmp(o,0,5); fflush(stdout); free(o.g);free(o.a); tot++; if(nassert)asr++; else if(d||r!=rets){bad++;fprintf(stderr,"BAD %s %u\n",name,seed);} nassert=0; } }
  if(!tot){ fprintf(stderr,"t_obj: no *_HOB paths on stdin. usage: find ../work/extracted -name '*_HOB' | sort | tools/simulation/diff/run.sh t_obj\n"); return 2; }
  fprintf(stderr,"tot %d bad %d asserted %d\n",tot,bad,asr); return bad!=0; }
