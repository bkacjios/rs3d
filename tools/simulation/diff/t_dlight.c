// DLight_Handler / DLight_AddToMap on random maps: up to 40 lights created, moved, recoloured and
// destroyed between cached tiles (kind 0 nodes) and static lights (kind 2), with node pools from
// ample to nearly empty. usage: tools/simulation/diff/run.sh t_dlight [seeds, default 60]
#include "h.h"
#include "world/tile_cache.c"
#include "world/tile_light.c"
u32* __cdecl Water_TileLevel(void* t){ return ((u32*(__cdecl*)(void*))0x4D98ED)(t); }
static uint32_t H; static void mix(uint32_t v){ for(int i=0;i<4;i++){H=(H^(v&255))*16777619u; v>>=8;} }
u16 __cdecl List_Insert(u16 l,GameObj*o){ mix(l); mix((u32)o); return 5; }
static long deleted;
void __cdecl Obj_Delete(u16 id){ mix(0xde1); mix(id); deleted++; }
typedef s32 (__cdecl*Fn)(GameObj*,s16,void*);
static long full64,nofree,placed;
static void run(Fn f,uint32_t seed){
  rs=seed; H=1; deleted=full64=nofree=placed=0; softassert=1;
  int pool=seed%3==0?100:seed%3==1?400:6000;
  ((void(__cdecl*)(s32))0x4d8948)(pool); h_malloc(0x100000,0);          // the unguarded store lands here
  ((void(__cdecl*)(s32))0x4cf5e0)(60);
  for(int i=0;i<40;i++){ CachedTile*t=((CachedTile*(__cdecl*)(s32,s32,s32))0x4cf9a6)(rnd()%40,rnd()%40,1); (void)t; }
  TileLightRec*L=h_malloc(8*sizeof*L,0);
  for(int i=0;i<8;i++){ L[i].color[0]=L[i].color[1]=L[i].color[2]=9; L[i].area=i&1; L[i].negative=0; L[i].type=1; L[i].pos=(HalVec3){frnd(0,80),frnd(-3,1),frnd(0,80)}; L[i].radius=frnd(1,8); if(pool>100)((s32(__cdecl*)(TileLightRec*,s32))0x4d2ba7)(&L[i],1); }
  u8*pal=h_malloc(1024,0); for(int i=0;i<1024;i++)pal[i]=rnd();
  GameObj*o=h_malloc(40*sizeof*o,0); u8*mem=h_malloc(40*256,0); DLightParams*p=h_malloc(sizeof*p,0); f32*dt=h_malloc(4,0);
  for(int i=0;i<40*256;i++)mem[i]=rnd();
  memset(o,0,40*sizeof*o); int live[40]={0};
  for(int s=0;s<400;s++){ int i=rnd()%40; s16 msg;
    o[i].mem=mem+i*256; o[i].id=i+100; o[i].flags=rnd()%20==0;
    memset(p,0xcd,sizeof*p); p->pos=(HalVec3){frnd(-8,88)+g_WorldMap.origin.x,frnd(-16,14)+g_WorldMap.origin.y,frnd(-8,88)+g_WorldMap.origin.z};
    if(rnd()%4==0){ p->pos.x=2*floorf(p->pos.x/2); p->pos.z=floorf(p->pos.z); }   // exact cell borders and centres
    p->radius=rnd()%5==0?frnd(8,30):frnd(0.5f,8); if(rnd()%4==0)p->radius=2*(1+rnd()%5); p->flags=(rnd()&3)|(rnd()%2?0x100:0)|(rnd()%3?0:0x200)|(rnd()&0x1c00);
    if(p->flags&0x100){ p->palette=(void*)pal; p->first=rnd()%100; p->end=p->first+1+rnd()%30; p->rate=frnd(1,60); } else { p->rgb[0]=rnd(); p->rgb[1]=rnd(); p->rgb[2]=rnd(); }
    void*d=p;
    if(!live[i]){ msg=1; live[i]=1; if(rnd()%10==0)d=NULL; } else switch(rnd()%10){ case 0: msg=2; live[i]=0; d=NULL; break; case 1: case 2: case 3: msg=0x1000; if(rnd()%20==0)d=NULL; break; case 4: msg=4+rnd()%9; break; default: msg=3; *dt=frnd(0,0.5f); d=dt; }
    long dd=deleted; mix(f(&o[i],msg,d)); mix(nassert); nassert=0;
    if(msg==3){ u16*n=((DLightVars*)o[i].mem)->nodes; int k=0; while(k<64&&n[k]!=0xffff)k++; placed+=k; full64+=k==64; nofree+=g_MapNodeFree==0xffff; }
    if(deleted!=dd){ mix(f(&o[i],2,NULL)); live[i]=0; }
  }
}
int main(int ac,char**av){ int seeds=ac>1?atoi(av[1]):60; h_init(); patch(0x46d459,List_Insert); patch(0x46e051,Obj_Delete);
  WorldMap*m=&g_WorldMap; rs=77;
  m->width=40;m->height=37; m->tiles=h_malloc(3200,0);m->recs=h_malloc(64*sizeof(TileRec),0);m->cells=h_malloc(3200,0);m->codes=h_malloc(4096,0);
  memset(m->cells,0xff,3200); m->origin=(HalVec3){-124,5.5f,78};
  for(int i=0;i<64;i++){TileRec*r=&m->recs[i]; r->anim=i%7==0?0xffff:rnd()%500; r->flags=0; r->minH=127;r->maxH=-128; for(int k=0;k<25;k++){r->h[k]=rnd()%200-100; if(i%2)r->h[k]/=8; if(r->h[k]<r->minH)r->minH=r->h[k]; if(r->h[k]>r->maxH)r->maxH=r->h[k];}}
  for(int i=0;i<1600;i++)m->tiles[i]=(rnd()&0xc000)|rnd()%64;
  for(int i=0;i<2048;i++)m->codes[i]=rnd()%2048;
  m->heightScale=13.7f; *(u16*)0x7071d6=0x1b1b; g_WorldMaxTiles=60;
  Snap s0=snap(); int runs=0,bad=0; long tp=0,tf=0,tn=0,td=0;
  for(int cw=0;cw<2;cw++) for(int seed=1;seed<=seeds;seed++){ setcw(cw?0x007f:0x027f);
    restore(s0); run((Fn)0x4d40e1,seed); uint32_t h=H; long a=full64,b=nofree,c=deleted,e=placed; Snap o=snap();
    restore(s0); run(DLight_Handler,seed); runs++; int n=cmp(o,0,4); if(n||h!=H){ bad++; printf("cw%d seed %d BAD hash %08x %08x\n",cw,seed,h,H); }
    tf+=a; tn+=b; td+=c; tp+=e; free(o.g); free(o.a); }
  printf("tot %d bad %d; nodes after updates %ld, 64-node lights %ld, updates with an empty free list %ld, expired %ld\n",runs,bad,tp,tf,tn,td); return bad!=0; }
