// World_LineOfSight, World_LosStep, World_GetHeight and World_GetHeightEx against the original: random rays over random hills (smooth, so that rays both hit and
// miss), starting on the ground as the shadow test does, or in the air. Compares the result, the hit record and all memory.
// usage: tests/simulation/run.sh t_los [rays, default 300000]
#include "h.h"
#include "world/world.c"
void* __cdecl TileCache_Age(void){ return 0; } void __cdecl TileCache_Nop3(void){} void __cdecl TileCache_Free(void){}
typedef s32(__cdecl* LosFn)(HalVec3*, HalVec3*, void*, WorldHit*);
static f32 hill(int x, int z){ return 60*sinf(x*0.13f)*cosf(z*0.11f)+25*sinf(x*0.41f+z*0.3f); }
int main(int argc,char**argv){
  int n=argc>1?atoi(argv[1]):300000, bad=0; long hits[2]={0,0}; h_init(); rs=77; enum{W=40};
  h_malloc(4096,0); u16* tiles=h_malloc(W*W*2+4096,0); u8* recs=h_malloc(W*W*0x1e,0);
  for(int z=0;z<W;z++)for(int x=0;x<W;x++){ int i=z*W+x; tiles[i]=i; u8*r=recs+i*0x1e; memset(r,0,0x1e); s8 lo=127,hi=-128;
    for(int b=0;b<5;b++)for(int a=0;a<5;a++){ s8 h=(s8)hill(x*4+a,z*4+b); r[5+b*5+a]=h; if(h<lo)lo=h; if(h>hi)hi=h; } r[3]=lo; r[4]=hi; }
  world_hmap.tiles=tiles; world_hmap.recs=(void*)recs; g_MapWidth=W; g_MapHeight=W; g_LevelBoxMinX=-40; g_LevelBoxMinZ=-40; g_LevelBoxMaxX=40; g_LevelBoxMaxZ=40; g_HeightBase=0; g_HeightScale=8;

  LosFn O=(LosFn)0x4C9973; void*cache=(void*)0x7064A4;
  for(int cw=0;cw<2;cw++){ setcw(cw?0x007f:0x027f);
    for(int i=0;i<n;i++){
      HalVec3 p={frnd(-39,39),0,frnd(-39,39)}, d={frnd(-30,30),frnd(-6,1),frnd(-30,30)};
      if(i%5==0){ d.x=frnd(-2,2); d.z=frnd(-2,2); }
      p.y=((f32(__cdecl*)(f32,f32,void*,void*))0x4C8BA0)(p.x,p.z,cache,NULL); if(i%3==0) p.y-=frnd(0,2);
      WorldHit a,b; memset(&a,0x55,sizeof a); memset(&b,0x55,sizeof b);
      s32 r1=O(&p,&d,cache,i&1?&a:NULL), r2=World_LineOfSight(&p,&d,cache,i&1?&b:NULL);
      hits[r1!=0]++;
      if(r1!=r2||memcmp(&a,&b,sizeof a)){ if(bad++<8) printf("ray %d: orig %d new %d  from %g %g %g delta %g %g %g dist %g %g\n",i,r1,r2,p.x,p.y,p.z,d.x,d.y,d.z,a.dist,b.dist); }
    } }
  // the height queries, inside and outside the map
  typedef f32(__cdecl* HeightFn)(f32,f32,void*,void*); long hb=0; volatile f32 worst=0;
  for(int cw=0;cw<2;cw++){ setcw(cw?0x007f:0x027f); for(int i=0;i<n;i++){ f32 x=frnd(-39.5f,39.5f), z=frnd(-39.5f,39.5f);
    for(int k=0;k<2;k++){ u8 a[64],b[64]; memset(a,0x55,64); memset(b,0x55,64);
      f32 r1=((HeightFn)(k?0x4C8FB1:0x4C8BA0))(x,z,cache,a), r2=(k?(HeightFn)World_GetHeightEx:(HeightFn)World_GetHeight)(x,z,cache,b);
      int far=memcmp(&r1,&r2,4)!=0; for(int q=0;q<16;q++){ if(!memcmp(a+4*q,b+4*q,4)) continue; f32 d=fabsf(((f32*)a)[q]-((f32*)b)[q]); if(!(d<=(k?2.5e-7f:0.0f))) far=1; if(d>worst) worst=d; }
      if(far){ if(hb++<4) { printf("height%s %g %g: %.9g %.9g;",k?"Ex":"",x,z,r1,r2); for(int q=0;q<8;q++) printf(" %g/%g",((f32*)a)[q],((f32*)b)[q]); puts(""); }; } } } }
  printf("heights: %ld bad of %d, largest difference %g (the smooth normal of World_GetHeightEx may differ in the last digit)\n",hb,4*n,worst);
  printf("%ld clear, %ld blocked, %d bad\n",hits[0],hits[1],bad); return bad!=0||hb!=0; }
