// Tile cache and terrain light on a random map.
#include "h.h"
#include "world/tile_cache.c"
#include "world/tile_light.c"
u16 __cdecl List_Insert(u16 l,GameObj*o){ abort(); } void __cdecl Obj_Delete(u16 id){ abort(); }   // DLight_Handler: t_dlight.c
u32* __cdecl Water_TileLevel(void* t){ return ((u32*(__cdecl*)(void*))0x4D98ED)(t); }
typedef struct { void (__cdecl*init)(s32); CachedTile*(__cdecl*get)(s32,s32,s32); void(__cdecl*touch)(CachedTile*,f32);
 void*(__cdecl*age)(void); void(__cdecl*upd)(CachedTile*); s32(__cdecl*add)(TileLightRec*,s32); } Api;
Api O={(void*)0x4cf5e0,(void*)0x4cf9a6,(void*)0x4d01ca,(void*)0x4d079b,(void*)0x4d3205,(void*)0x4d2ba7};
Api N={TileCache_Init,TileCache_Get,TileCache_Touch,TileCache_Age,TileLight_UpdateTile,TileLight_AddToMap};
static long rets;
static void run(Api*a,uint32_t seed,int steps){
  rs=seed; rets=0;
  ((void(__cdecl*)(s32))0x4d8948)(4000);
  a->init(200);
  TileLightRec*L=h_malloc(40*sizeof*L,0);
  for(int i=0;i<40;i++){ for(int c=0;c<3;c++)L[i].color[c]=frnd(0,300); L[i].area=i%5==0; L[i].pos=(HalVec3){frnd(-5,90),frnd(-3,1),frnd(-5,90)}; L[i].radius=frnd(0.5f,14); rets=rets*31+a->add(&L[i],0); if(i<30) rets=rets*31+a->add(&L[i],1); }
  for(int s=0;s<steps;s++){
    a->age(); g_DynColorFree=rnd()%g_DynColorMax; g_DynColorBuf=tile_dcol_bufs[s&1];
    int cx=rnd()%44-2,cz=rnd()%44-2, r=1+rnd()%5;
    for(int z=cz-r;z<=cz+r;z++)for(int x=cx-r;x<=cx+r;x++){ CachedTile*t=a->get(x,z,1); if(!t){rets++;continue;} a->touch(t,1.0f); rets=rets*31+t->index;
      t->patch.lod=rnd()%3;
      if(!(t->flags&TILEF_COPY)&&rnd()%4==0&&map_nodes_pool[t->mapNode].next==0xffff){ // dynamic light node
        u16 n=g_MapNodeFree; g_MapNodeFree=map_nodes_pool[n].next; if(g_MapNodeFree!=0xffff)map_nodes_pool[g_MapNodeFree].prev=0xffff;
        map_nodes_pool[n].prev=t->mapNode; map_nodes_pool[n].next=0xffff; map_nodes_pool[n].kind=1; map_nodes_pool[n].data=&L[30+rnd()%10]; map_nodes_pool[t->mapNode].next=n; }
      a->upd(t); if(t->patch.colors>=(u8*)ARENA)for(int k=0;k<25;k++)rets=rets*31+t->patch.colors[k*4+1]; }
    if(s%7==0){ a->touch(a->get(5,5,1)?:&cached_tiles_pool[cached_tiles_pool[3].next],0.6f);}
  }
}
int main(void){ int bad=0; h_init(); WorldMap*m=&world_hmap; rs=77;
  m->width=40;m->height=40; m->tiles=h_malloc(3200,0);m->recs=h_malloc(64*sizeof(TileRec),0);m->omap=h_malloc(3200,0);m->tcache=h_malloc(4096,0);
  memset(m->omap,0xff,3200);
  for(int i=0;i<64;i++){TileRec*r=&m->recs[i]; r->anim=i%7==0?0xffff:rnd()%500; r->flags=i%9==0?8:i%11==0?16:0; r->minH=127;r->maxH=-128; for(int k=0;k<25;k++){r->h[k]=rnd()%200-100; if(r->h[k]<r->minH)r->minH=r->h[k]; if(r->h[k]>r->maxH)r->maxH=r->h[k];}}
  for(int i=0;i<1600;i++)m->tiles[i]=(rnd()&0xc000)|rnd()%64;
  for(int i=0;i<2048;i++)m->tcache[i]=rnd()%2048; for(int i=0;i<500;i++)if(rnd()%5==0)m->tcache[i*2]=0x8000|rnd()%500;
  m->heightScale=13.7f; m->ambient[0]=40;m->ambient[1]=50;m->ambient[2]=60.5f; m->sun[0]=h_malloc(64,0); m->sun[0]->color[0]=180;m->sun[0]->color[1]=150;m->sun[0]->color[2]=99; m->sun[0]->pos=(HalVec3){0.5f,0.7f,-0.4f};
  *(s32*)0x703dc0=20; for(int i=0;i<4*0xb8;i++)((u8*)0x652a50)[i]=rnd();
  Snap s0=snap();
  for(int cw=0;cw<2;cw++) for(uint32_t seed=1;seed<12;seed++){ setcw(cw?0x007f:0x027f);
    restore(s0); run(&O,seed,60); long r1=rets; Snap o=snap(); restore(s0); run(&N,seed,60);
    printf("cw %d seed %u rets %ld %ld\n",cw,seed,r1,rets); bad+=r1!=rets||cmp(o,2,5); free(o.g);free(o.a);}
  printf("bad %d\n",bad); return bad!=0;
}
