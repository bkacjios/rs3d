// Glide logging stubs for the differential tests: every Glide call mixes its arguments (and result) into `acc`, so the
// original code and our C are compared by what they ask Glide to do. The function table lives at 006d1330..006d1510.
#include "h.h"
#include "glide_glue/glide.h"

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

// ---- device / frame stubs (t_gdev): behaviour driven by a private LCG that is reset per run
static uint32_t sst; static uint32_t srnd(void){ sst=sst*1103515245u+12345u; return sst>>8; }
static void __stdcall g_BufferSwap(int i){ GID(10); mix(i); }
static void __stdcall g_FogColorValue(uint32_t c){ GID(11); mix(c); }
static int __stdcall g_BufferNumPending(void){ GID(12); int r=srnd()%4==0; mix(r); return r; }
static void __stdcall g_SstWinClose(void){ GID(13); }
static int __stdcall g_SstWinOpen(uint32_t hw,int res,int refresh,int cf,int origin,int ncol,int naux){ GID(14); mix(hw); mix(res); mix(refresh); mix(cf); mix(origin); mix(ncol); mix(naux); int r=srnd()%5!=0; mix(r); return r; }
static void __stdcall g_GammaCorrectionValue(float f){ GID(15); mixf(f); }
static int __stdcall g_SstQueryBoards(GrHwConfiguration*c){ GID(16); int r=srnd()%6!=0; if(r){ memset(c,0,sizeof*c); c->num_sst=1+srnd()%3; for(int i=0;i<4;i++){ c->SSTs[i].type=srnd()%4; c->SSTs[i].board.fbRam=2<<(srnd()%3); c->SSTs[i].board.fbiRev=srnd()%2?0x1000:0; c->SSTs[i].board.nTexelfx=1+srnd()%2; c->SSTs[i].board.sliDetect=srnd()%2; } } mix(r); return r; }
static void __stdcall g_GlideInit(void){ GID(17); }
static int __stdcall g_SstQueryHardware(GrHwConfiguration*c){ GID(18); int r=srnd()%6!=0; mix(r); return r; }
static void __stdcall g_SstSelect(int w){ GID(19); mix(w); }
static void __stdcall g_GlideShutdown(void){ GID(20); }
static int __stdcall g_SstControl(int c){ GID(21); mix(c); return 1; }
static int __stdcall g_LfbLock(int type,int buf,int wm,int org,int pp,GrLfbInfo_t*i){ GID(22); mix(type); mix(buf); mix(wm); mix(org); mix(pp); mix(i->size); int r=srnd()%5!=0; if(r){ i->lfbPtr=(void*)(0x20000000+(srnd()&0xffff)*16); i->strideInBytes=2048+(srnd()%4)*512; i->writeMode=0; i->origin=0; } mix(r); return r; }
static int __stdcall g_LfbUnlock(int type,int buf){ GID(23); mix(type); mix(buf); return 1; }
static void __fastcall s_LogLine(const char*s){ GID(24); mix(strlen(s)); for(const char*p=s;*p;p++) mix(*p); }
static int __cdecl s_putenv(const char*s){ GID(25); mix((uint32_t)s); for(const char*p=s;*p;p++) mix(*p); return 0; }
static uint8_t __cdecl s_IsDllPresent(void){ GID(26); int r=srnd()%7!=0; mix(r); return r; }
static int __cdecl s_LoadDll(void){ GID(27); int r=srnd()%4!=0; mix(r); return r; }
static uint8_t __fastcall s_ExecDL(uint8_t*dl){ GID(28); mix((uint32_t)dl); return srnd(); }
static void install_dev_stubs(void){
  *(void**)0x6d1364=g_BufferSwap; *(void**)0x6d13c4=g_FogColorValue; *(void**)0x6d1360=g_BufferNumPending; *(void**)0x6d1454=g_SstWinClose; *(void**)0x6d1458=g_SstWinOpen;
  *(void**)0x6d13d0=g_GammaCorrectionValue; *(void**)0x6d1430=g_SstQueryBoards; *(void**)0x6d13dc=g_GlideInit; *(void**)0x6d1434=g_SstQueryHardware; *(void**)0x6d1444=g_SstSelect;
  *(void**)0x6d13e8=g_GlideShutdown; *(void**)0x6d141c=g_SstControl; *(void**)0x6d13f8=g_LfbLock; *(void**)0x6d1400=g_LfbUnlock; *(void**)0x6d1424=g_SstIsBusy; }
static void patch_dev_callees(void){ patch(0x587a10,s_LogLine); patch(0x5a3ee0,s_putenv); patch(0x576850,s_IsDllPresent); patch(0x576bd0,s_LoadDll); patch(0x573da0,s_ExecDL); }

// ---- drawing stubs (t_gdraw): every vertex handed to Glide is hashed with its full 0x3c bytes
static void mixv(const GrVertex* v){ const uint32_t* w=(const uint32_t*)v; for(int i=0;i<15;i++) mix(w[i]); }
static void __stdcall g_ConstantColorValue(uint32_t c){ GID(30); mix(c); }
static void __stdcall g_DrawTriangle(GrVertex*a,GrVertex*b,GrVertex*c){ GID(31); mixv(a); mixv(b); mixv(c); }
static void __stdcall g_DrawPolygon(int n,int*il,GrVertex*vl){ GID(32); mix(n); for(int i=0;i<n;i++){ mix(il[i]); mixv(vl+il[i]); } }
static void __stdcall g_DrawPolygonVertexList(int n,GrVertex*vl){ GID(33); mix(n); for(int i=0;i<n;i++) mixv(vl+i); }
static void __stdcall g_DrawPlanarPolygonVertexList(int n,GrVertex*vl){ GID(34); mix(n); for(int i=0;i<n;i++) mixv(vl+i); }
static void __stdcall g_CullMode(int m){ GID(36); mix(m); }
static int shade_n=4;
static void __fastcall s_ShadeVertices(float*out,const uint16_t*vtx,const void*rgba,const uint16_t*nrm,uint32_t flags){ GID(35); mix((uint32_t)vtx>0x10000); mix(flags); mix(vtx?vtx[0]:0); mix(rgba?*(const uint32_t*)rgba:0);
  for(int i=0;i<shade_n*4;i++){ float f=((int)(srnd()%4000)-500)/10.0f; out[i]=f; mixf(f); } }
static void install_draw_stubs(void){
  *(void**)0x6d1380=g_ConstantColorValue; *(void**)0x6d13bc=g_DrawTriangle; *(void**)0x6d13b4=g_DrawPolygon; *(void**)0x6d13b8=g_DrawPolygonVertexList; *(void**)0x6d13ac=g_DrawPlanarPolygonVertexList;
  *(void**)0x6d1388=g_CullMode; patch(0x581510,s_ShadeVertices); }

// ---- display list interpreter stubs (t_gexec): generic logging stubs for the state setting Glide calls
#define SA(a) mix(a)
static void __stdcall e_ClipWindow(uint32_t a,uint32_t b,uint32_t c,uint32_t d){ GID(40); SA(a);SA(b);SA(c);SA(d); }
static void __stdcall e_ColorMask(uint32_t a,uint32_t b){ GID(41); SA(a);SA(b); }
static void __stdcall e_DepthMask(uint32_t a){ GID(42); SA(a); }
static void __stdcall e_BufferClear(uint32_t a,uint32_t b,uint32_t c){ GID(43); SA(a);SA(b);SA(c); }
static void __stdcall e_DepthBufferMode(uint32_t a){ GID(44); SA(a); }
static void __stdcall e_AlphaTestRef(uint32_t a){ GID(45); SA(a); }
static void __stdcall e_Hints(uint32_t a,uint32_t b){ GID(46); SA(a);SA(b); }
static void __stdcall e_TexFilterMode(uint32_t a,uint32_t b,uint32_t c){ GID(47); SA(a);SA(b);SA(c); }
static void __stdcall e_FogMode(uint32_t a){ GID(48); SA(a); }
static void __stdcall e_DitherMode(uint32_t a){ GID(49); SA(a); }
static void __stdcall e_DepthBufferFunction(uint32_t a){ GID(50); SA(a); }
static void __stdcall e_ColorCombine(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){ GID(51); SA(a);SA(b);SA(c);SA(d);SA(e); }
static void __stdcall e_AlphaCombine(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t e){ GID(52); SA(a);SA(b);SA(c);SA(d);SA(e); }
static void __stdcall e_AlphaTestFunction(uint32_t a){ GID(53); SA(a); }
static void __stdcall e_AlphaBlendFunction(uint32_t a,uint32_t b,uint32_t c,uint32_t d){ GID(54); SA(a);SA(b);SA(c);SA(d); }
static void __stdcall e_TexSource(uint32_t a,uint32_t b,uint32_t c,uint32_t*info){ GID(55); SA(a);SA(b);SA(c); for(int i=0;i<5;i++) SA(info[i]); SA((uint32_t)info&0xfff); }
static void __stdcall e_TexClampMode(uint32_t a,uint32_t b,uint32_t c){ GID(56); SA(a);SA(b);SA(c); }
static void __stdcall e_TexCombine(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t e,uint32_t f,uint32_t g){ GID(57); SA(a);SA(b);SA(c);SA(d);SA(e);SA(f);SA(g); }
static void __stdcall e_TexMipMapMode(uint32_t a,uint32_t b,uint32_t c){ GID(58); SA(a);SA(b);SA(c); }
static void __cdecl e_TimerStart(void){ GID(59); }
static void __cdecl e_TimerStop(void){ GID(60); }
static uint8_t __fastcall e_TexBind(void*t){ GID(61); mix((uint32_t)t&0xfff); int r=srnd()%6!=0; mix(r); return r; }
static void __cdecl e_LightInitPool(void){ GID(62); }
static void __fastcall e_LightSetAmbient(void*c){ GID(63); mix((uint32_t)c); }
static void __fastcall e_LightSetVertexArrays(void*a,void*b,uint8_t c,void*d,void*e,uint8_t f){ GID(64); mix((uint32_t)a&0xfffff); mix((uint32_t)b); mix(c); mix((uint32_t)d&0xfffff); mix((uint32_t)e&0xfffff); mix(f); }
static void __cdecl e_LightPrepare(void){ GID(65); }
static void __fastcall e_LightAdd(void*a,uint8_t b){ GID(66); mix(*(uint32_t*)a); mix(b); }
static void __cdecl e_LightFree(void){ GID(67); }
static void __fastcall e_LightSetMatrix(void*m){ GID(68); mix(*(uint32_t*)m); }
#define SLOT(m,fn) (*(void**)&(m)=(void*)(fn))
static void install_exec_stubs(void){
  SLOT(grClipWindow,e_ClipWindow); SLOT(grColorMask,e_ColorMask); SLOT(grDepthMask,e_DepthMask); SLOT(grBufferClear,e_BufferClear); SLOT(grDepthBufferMode,e_DepthBufferMode);
  SLOT(grAlphaTestReferenceValue,e_AlphaTestRef); SLOT(grHints,e_Hints); SLOT(grTexFilterMode,e_TexFilterMode); SLOT(grFogMode,e_FogMode); SLOT(grDitherMode,e_DitherMode);
  SLOT(grDepthBufferFunction,e_DepthBufferFunction); SLOT(grColorCombine,e_ColorCombine); SLOT(grAlphaCombine,e_AlphaCombine); SLOT(grAlphaTestFunction,e_AlphaTestFunction);
  SLOT(grAlphaBlendFunction,e_AlphaBlendFunction); SLOT(grTexSource,e_TexSource); SLOT(grTexClampMode,e_TexClampMode); SLOT(grTexCombine,e_TexCombine); SLOT(grTexMipMapMode,e_TexMipMapMode);
  patch(0x569f10,e_TimerStart); patch(0x569f20,e_TimerStop); patch(0x56fd90,e_TexBind); patch(0x581ed0,e_LightInitPool); patch(0x581ec0,e_LightSetAmbient);
  patch(0x581e50,e_LightSetVertexArrays); patch(0x581fb0,e_LightPrepare); patch(0x581f60,e_LightAdd); patch(0x581f10,e_LightFree); patch(0x581e90,e_LightSetMatrix); }
