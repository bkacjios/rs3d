// Differential test of AddCraft_LoadKoelsch (0x4d9d92): the original at its address (hooks off) against our C (hooks on),
// with crafted "koelsch_HMT" resources (a sound table, and one field at a time broken: offset, count, either record word
// zero / unaligned / beyond the size, table cut short by the size, records reaching past the buffer). The gsys resource
// calls (GetResourceLength, LoadResource, GetData, UnloadResource) are tracing stubs serving the blob; malloc/free are
// the harness's. Compared: the result, the heap (the buffer is read past its end, so the whole arena counts), the globals
// and the call hash. Not covered: gsys_malloc returning NULL (the assert, then a crash in both).
// Run: tools/insane/diff/runh.sh t_koelsch [cases]
#include "h.h"
#include "add_craft/add_craft.c"

static uint64_t acc;
static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; }
static u8* blob; static u32 bloblen;
static u32 __stdcall s_len(int g,const char*n){ mix(1); mix(g); for(;*n;n++) mix((u8)*n); return bloblen; }
static int __stdcall s_load(u32 t,u16*a,int g,const char*n,u16 f){ mix(2); mix(t); mix((u32)a); mix(g); for(;*n;n++) mix((u8)*n); mix(f); return 41; }
static u8 __stdcall s_data(u32 t,u16*a,int s,u32 o,u32 l,void*d){ mix(3); mix(t); mix((u32)a); mix(s); mix(o); mix(l); memcpy(d,blob+o,l); return 1; }
static u8 __stdcall s_unload(u32 t,int s){ mix(4); mix(t); mix(s); return 1; }
static void w32(u8*p,u32 v){ memcpy(p,&v,4); }
static s32 (__cdecl*const A_Load)(s32)=(void*)0x4d9d92;

static void mkblob(void){
  int n=rnd()%6==0?rnd()%0x2a:1+rnd()%5; if(rnd()%10==0) n=0x28+rnd()%3;
  u32 toff=(8+rnd()%8)&~3u; bloblen=toff+0x34*(n+1)+4*(rnd()%4);
  blob=h_malloc(bloblen+0x400,0); for(u32 i=0;i<bloblen+0x400;i++) blob[i]=rnd();
  w32(blob+4,toff); *(u16*)(blob+toff)=n;
  for(int i=0;i<n;i++){ u8*r=blob+toff+0x34*i; w32(r+4,(4*(1+rnd()%(bloblen/4)))); w32(r+0x28,(4*(1+rnd()%(bloblen/4)))); }
  int k=rnd()%14; if(n==0x28&&rnd()%2) k=0; u32 ri=n?rnd()%n:0; u8*r=blob+toff+0x34*ri;
  switch(k){ case 1: w32(blob+4,toff+1+rnd()%3); break; case 2: w32(blob+4,bloblen+4*(rnd()%3)); break; case 3: w32(blob+4,bloblen); break;
    case 4: *(u16*)(blob+toff)=0x29+rnd()%3; break; case 5: w32(r+4,0); break; case 6: w32(r+4,4*(rnd()%8)+1+rnd()%3); break; case 7: w32(r+4,bloblen+4*(1+rnd()%3)); break;
    case 8: w32(r+0x28,0); break; case 9: w32(r+0x28,2+4*(rnd()%8)); break; case 10: w32(r+0x28,bloblen+4*(1+rnd()%3)); break;
    case 11: bloblen=toff+0x34*(rnd()%(n+1))+rnd()%0x34; break; case 12: w32(r+4,bloblen); w32(r+0x28,bloblen); break; default: break; }
  if(k==13) *(u16*)(blob+toff)=rnd()%0x2a; if(rnd()%12==0) bloblen=rnd()%16; }
static void run(uint32_t seed,int*res){ rs=seed; acc=1; mkblob();
  // what the buffer's neighbour holds matters when a record reaches past the end: often fill it with plausible words
  if(rnd()%2){ u8*b=(u8*)*brk_; for(u32 i=0;i<bloblen+0x600;i+=4) w32(b+i,4*(1+rnd()%((bloblen|4)/4))); } *res=A_Load((s32)(rnd()%5==0?0:rnd())); mix(*res); }
static int cmpq(Snap s){ int bad=0; for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?s.a:s.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t base=r?ARENA:GLO,cnt=r?(*brk_-ARENA+64)/4:(GHI-GLO)/4; for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]){ if(bad++<3) printf("  diff %08x: orig %08x new %08x\n",base+i*4,x[i],y[i]); } } return bad; }
int main(int c,char**v){ setvbuf(stdout,0,_IOLBF,0); h_init(); softassert=1; int cases=c>1?atoi(v[1]):300;
  patch(0x5873f0,s_len); patch(0x586e60,s_load); patch(0x587500,s_data); patch(0x5872d0,s_unload);
  Snap s0=snap(); int bad=0,tot=0,ok=0;
  for(int sd=0;sd<cases;sd++){ uint32_t seed=sd*7919+3; setcw(0x27f); int r0,r1;
    restore(s0); hooks_off(); run(seed,&r0); uint64_t a0=acc; Snap o=snap();
    restore(s0); hooks_on(); run(seed,&r1); uint64_t a1=acc; hooks_off();
    int d=cmpq(o); tot++; if(r0) ok++;
    if(a0!=a1||d||r0!=r1){ bad++; if(bad<=4) printf("BAD seed %u: result %d/%d trace %s, memory diffs %d\n",seed,r0,r1,a0==a1?"equal":"DIFFERENT",d); }
    free(o.g); free(o.a); }
  printf("hooks %d, %d of %d results non-zero\ntotal %d cases, %d bad\n",nhk,ok,tot,tot,bad); return bad!=0; }
