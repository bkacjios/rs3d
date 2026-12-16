// Glide logging stubs for the differential tests: every Glide call mixes its arguments (and result) into `acc`, so the
// original code and our C are compared by what they ask Glide to do. The function table lives at 006d1330..006d1510.
#include "h.h"
#include "renderer/glide.h"

static uint64_t acc; static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; }
static void mixf(float f){ uint32_t u; memcpy(&u,&f,4); mix(u); }
static long gcnt[160]; static int gcounting;
#define GID(n) do{ if(gcounting) gcnt[(n)&127]++; mix(0x1000+(n)); }while(0)
static uint32_t busyn, mapn;
static uint32_t tmuMin[2], tmuMax[2];

static void mixtex(GrTexInfo* t){ mix(t->smallLod); mix(t->largeLod); mix(t->aspectRatio); mix(t->format); mix((uint32_t)t->data); }
static uint32_t __stdcall g_TextureMemRequired(uint32_t eo, GrTexInfo* t){ GID(1); mix(eo); mixtex(t);
  int big=t->largeLod, small=t->smallLod; int ash = t->aspectRatio<=3? 3-t->aspectRatio : t->aspectRatio-3; // |log2 ratio|
  int wide = t->aspectRatio<=3; uint32_t bytes=1; switch(t->format){ case 8: case 0xb: case 0xc: case 0xd: case 0xe: case 0xa: bytes=2; break; default: bytes=1; }
  uint32_t total=0; for(int l=big;l<=small&&l<=8;l++){ uint32_t ls=256>>l; uint32_t ss=ls>>ash; if(!ss) ss=1; total+=ls*ss; } (void)wide;
  uint32_t r=total*bytes+64; mix(r); return r; }
static uint32_t __stdcall g_TexMinAddress(int tmu){ GID(2); mix(tmu); return tmuMin[tmu&1]; }
static uint32_t __stdcall g_TexMaxAddress(int tmu){ GID(3); mix(tmu); return tmuMax[tmu&1]; }
static int __stdcall g_SstIsBusy(void){ GID(4); busyn++; int r=(busyn%4)==1; mix(r); return r; }
static void __stdcall g_TexDownloadMipMap(int tmu,uint32_t start,uint32_t eo,GrTexInfo*t){ GID(5); mix(tmu); mix(start); mix(eo); mixtex(t); }
static void __stdcall g_TexDownloadTable(int tmu,int type,void*d){ GID(6); mix(tmu); mix(type); mix((uint32_t)d); if(d){ uint32_t*w=d; for(int i=0;i<16;i++) mix(w[i]); } }
static void __stdcall g_TexDownloadTablePartial(int tmu,int type,void*d,int s,int e){ GID(7); mix(tmu); mix(type); mix((uint32_t)d); mix(s); mix(e); if(d){ uint32_t*w=d; for(int i=0;i<16;i++) mix(w[i]); } }
static void install_tex_stubs(void){
  *(void**)0x6d14a8=g_TextureMemRequired; *(void**)0x6d1490=g_TexMinAddress; *(void**)0x6d148c=g_TexMaxAddress;
  *(void**)0x6d1424=g_SstIsBusy; *(void**)0x6d1470=g_TexDownloadMipMap; *(void**)0x6d147c=g_TexDownloadTable; *(void**)0x6d1480=g_TexDownloadTablePartial; }
