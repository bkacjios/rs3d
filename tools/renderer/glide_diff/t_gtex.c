// Differential test of the Glide texture cache and textures (glide_tex.c, 0056f780..005711e0): random sequences of
// texture creates / frees / binds / locks / palette rotations / frame steps on small TMU pools (so blocks get evicted
// and coalesced), original code against our C hooked over it by address. After every step the digest of all Glide calls
// and of the memory (arena + globals) is compared; a crash (the original dereferences NULL when it has to evict every
// block) must happen at the same step in both runs.
// Run: tools/renderer/glide_diff/run.sh t_gtex [seeds] [steps]
#include <signal.h>
#include <sys/time.h>
#include <setjmp.h>
#include "g.h"
#include "glide_glue/glide_tex.c"

#define RT(addr,ret,cc,name,args) static ret (cc*const name)args=(void*)addr
RT(0x571090,void,__cdecl,oInit,(void)); RT(0x5711e0,void,__cdecl,oShutdown,(void)); RT(0x570fd0,void,__cdecl,oMemReset,(void));
RT(0x570960,u16,__fastcall,oCreate,(u16,u8**,u8*,u16,u16,u16,u8,u8,u32*,char*));
RT(0x5708f0,void,__fastcall,oFree,(u16)); RT(0x570c80,void,__fastcall,oGetSize,(u16,u16*,u16*)); RT(0x570cc0,u8,__fastcall,oFlagsEqual,(u16,u16));
RT(0x570ce0,void,__fastcall,oLock,(u16,HalTexLock*)); RT(0x570d60,void,__fastcall,oUnlock,(HalTexLock*,u8*));
RT(0x570e80,void,__fastcall,oFormat,(u16,HalPixelFormatDesc*)); RT(0x570fb0,u16,__fastcall,oFlags,(u16)); RT(0x5708d0,u16,__fastcall,oPalIdx,(u16));
RT(0x570800,u8,__fastcall,oRotate,(u16,u8,u16,s8)); RT(0x570090,void,__cdecl,oNextFrame,(void)); RT(0x56fd90,u8,__fastcall,oBind,(GlideTexture*));
RT(0x5705e0,GuTexPalette*,__fastcall,oPalGet,(u16)); RT(0x570e60,u8,__fastcall,oResident,(GlideTexture*));

static sigjmp_buf jb; static int crashed;
static void onsegv(int s){ crashed=s==SIGALRM?2:1; siglongjmp(jb,1); }
static int nhang;
static void arm(int ms){ struct itimerval t={{0,0},{ms/1000,(ms%1000)*1000}}; setitimer(ITIMER_REAL,&t,0); }
static int ncrash, nops[32];
static int ceillog2(int v){ int n=0; v--; while(v>0){ n++; v>>=1; } return n; }

static void* rbuf(int n){ u8*p=h_malloc(n,0); for(int i=0;i<n;i++) p[i]=rnd(); return p; }
static u16 rkind_flags(void){
  u16 f=rnd()%6; if(rnd()%40==0) f=6+rnd()%3;
  static const u16 pool[]={0x100,0x200,0x400,0x800,0x1000,0x2000,0x4000,0x8000,0x8000,0x4000};
  int n=rnd()%3; for(int i=0;i<n;i++) f|=pool[rnd()%10]; return f; }
static void setup(uint32_t seed){
  memset((void*)0x72dfa4,0,0x2000+0x1100+0x20); memset((void*)0x732500,0,0x2000); memset((void*)0x72e500,0,0x4000);
  GrHwConfiguration*hw=&g_glideHwConfig; memset(hw,0,sizeof*hw);
  hw->num_sst=2; for(int b=0;b<2;b++){ hw->SSTs[b].type=rnd()%5; if(rnd()%2) hw->SSTs[b].type=seed%4==0?0:hw->SSTs[b].type; hw->SSTs[b].board.nTexelfx=1+rnd()%3;
    *(s32*)((u8*)&hw->SSTs[b].board+4)=1+rnd()%3; }
  hw->SSTs[0].type=seed%5; g_glideBoard=rnd()%2; g_glideDriverCaps=(rnd()%2)?0x1000:0;
  tmuMin[0]=rnd()%3*0x1000; tmuMin[1]=rnd()%3*0x800; uint32_t pool=0x8000*(1+rnd()%6); if(seed%2) pool*=4; tmuMax[0]=tmuMin[0]+pool; tmuMax[1]=tmuMin[1]+pool+0x2000*(rnd()%4);
  busyn=rnd()%4; acc=1;
  install_tex_stubs(); oInit(); }
static uint64_t digest(void){ uint64_t h=acc; uint32_t*a=(uint32_t*)ARENA; uint32_t n=(*brk_-ARENA+64)/4; for(uint32_t i=0;i<n;i++) h=(h^a[i])*0x100000001b3ull;
  for(uint32_t i=0x72dfa4;i<0x734500;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; return h; }
static GlideTexture* pickTex(u16*idx){ for(int t=0;t<20;t++){ u16 i=rnd()%0x40; if(g_glideTextures[i]){ *idx=i; return g_glideTextures[i]; } } for(u16 i=0;i<0x800;i++) if(g_glideTextures[i]){ *idx=i; return g_glideTextures[i]; } return 0; }
static void run(uint32_t seed,int steps,uint64_t*dig){
  rs=seed; crashed=0; setup(seed);
  if(sigsetjmp(jb,1)){ arm(0); ncrash++; if(crashed==2) nhang++; mix(0xdead+crashed); for(int i=0;i<=steps;i++) if(!dig[i]) dig[i]=digest(); return; }
  for(int st=0; st<steps; st++){
    arm(200); int op=rnd()%20; u16 idx=0; GlideTexture*t=0; nops[op]++;
    switch(op){
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: { // create
      u16 f=rkind_flags(); u16 w=1+rnd()%100, h=1+rnd()%100; if(rnd()%4==0){ w=1<<(rnd()%7); h=1<<(rnd()%7); }
      int big=ceillog2(w>h?w:h); int maxl=big+1<4?big+1:4; u8 lods=1+rnd()%maxl; u8 shift=rnd()%3;
      u8**mip=h_malloc(12*4,0); int sz=w*h*4+300; for(int i=0;i<lods+2;i++) mip[i]=rbuf(sz);
      u8*pal=rbuf(1024); u32 key=rnd()|(rnd()<<16); char name[20]; int nl=rnd()%16; for(int i=0;i<nl;i++) name[i]='a'+rnd()%26; name[nl]=0;
      u16 rep=0xffff; if(rnd()%4==0){ pickTex(&rep); if(!g_glideTextures[rep]) rep=0xffff; }
      u16 r=oCreate(rep,mip,pal,w,h,f,lods,shift,&key,name); mix(r); } break;
    case 7: case 8: if((t=pickTex(&idx))&&rnd()%2) { oFree(idx); mix(idx); } break;
    case 9: case 10: if((t=pickTex(&idx))){ u8 r=oBind(t); mix(r); } break;
    case 11: if((t=pickTex(&idx))){ u16 f=oFlags(idx); mix(f); mix(oFlagsEqual(idx,rnd()%2?f:rnd())); mix(oPalIdx(idx)); u16 w,h; oGetSize(idx,&w,&h); mix(w); mix(h); mix(oResident(t)); }
      else { u16 w=77,h=77; oGetSize(rnd()%0x800,&w,&h); mix(w); mix(h); mix(oFlagsEqual(rnd()%0x800,5)); mix(oPalIdx(rnd()%0x800)); } break;
    case 12: if((t=pickTex(&idx))){ HalPixelFormatDesc d; memset(&d,0xcc,sizeof d); oFormat(idx,&d); mix(d.type); for(int i=4;i<13;i++) mix(((u8*)&d)[i]); } break;
    case 13: case 14: if((t=pickTex(&idx))){ u16 pi=oPalIdx(idx); if(pi!=0xffff){ u8 r=oRotate(pi,rnd()%40,rnd()%40,rnd()%2?-1:1); mix(r); mix((uint32_t)oPalGet(pi)); } } break;
    case 15: case 16: oNextFrame(); break;
    case 17: if((t=pickTex(&idx))){ HalTexLock lk; memset(&lk,0x77,sizeof lk); u16 m=1+rnd()%40; lk.matIdx=m; oLock(idx,&lk); mix(lk.bufferSize); mix(lk.texFlags); mix(lk.ownsBuffer); mix(*(u32*)lk.colourKey); mix(lk.texIdx);
        g_halMaterials[m].texture=idx; u8*buf=rbuf(lk.bufferSize+8); oUnlock(&lk,buf); } break;
    case 18: oMemReset(); break;
    case 19: if(rnd()%12==0){ oShutdown(); oInit(); } break;
    }
    arm(0); dig[st]=digest();
  }
  arm(200); oShutdown(); arm(0); dig[steps]=digest(); }
int main(int c,char**v){ h_init(); softassert=0; int seeds=c>1?atoi(v[1]):300, steps=c>2?atoi(v[2]):60;
  struct sigaction sa; memset(&sa,0,sizeof sa); sa.sa_handler=onsegv; sa.sa_flags=SA_NODEFER; sigaction(SIGSEGV,&sa,0); sigaction(SIGALRM,&sa,0);
  Snap s0=snap(); int bad=0; uint64_t*dO=malloc(8*(steps+2)),*dN=malloc(8*(steps+2)); long total=0;
  int sd0=getenv("SD0")?atoi(getenv("SD0")):0; for(int sd=sd0; sd<seeds; sd++){ uint32_t seed=sd*7919+3; setcw(0x27f); if(getenv("GT")) fprintf(stderr,"seed %u\n",seed);
    memset(dO,0,8*(steps+2)); memset(dN,0,8*(steps+2));
    restore(s0); hooks_off(); if(getenv("ONLYNEW")){} else run(seed,steps,dO); Snap o=snap(); long crO=ncrash; restore(s0); hooks_on(); gcounting=1; run(seed,steps,dN); gcounting=0; hooks_off(); long crN=ncrash-crO;
    (void)crN; int first=-1; for(int i=0;i<=steps;i++) if(dO[i]!=dN[i]){ first=i; break; }
    int d=cmp(o,0,2); if(first>=0||d){ bad++; printf("BAD seed %u: first diff at step %d, final mem diffs %d\n",seed,first,d); }
    free(o.g); free(o.a); total+=steps; }
  printf("hooks %d; calls: texmem %ld min %ld max %ld busy %ld dlmip %ld dltable %ld dlpart %ld; crashes(both runs) %d, of which hangs %d\n",nhk,gcnt[1],gcnt[2],gcnt[3],gcnt[4],gcnt[5],gcnt[6],gcnt[7],ncrash,nhang);
  printf("ops:"); for(int i=0;i<20;i++) printf(" %d",nops[i]/2); printf("\n");
  printf("%d seeds x %d steps, %d bad\n",seeds,steps,bad); return bad!=0; }
