// Differential test of the Glide device and frame functions (glide_dev.c): swap, depth normalisation, fog, flush, SetMode,
// Init / Shutdown, gamma, activation, frame buffer lock. Original code against our C hooked over it by address;
// every Glide call, log line and environment write is mixed into a digest together with the memory.
// Run: tools/renderer/glide_diff/run.sh t_gdev [seeds] [steps]
#include "g.h"
#include "glide_glue/glide_dev.c"

#define RT(addr,ret,cc,name,args) static ret (cc*const name)args=(void*)addr
RT(0x573d50,void,__cdecl,oSwap,(void)); RT(0x573d70,float,__stdcall,oNorm,(float)); RT(0x573d90,uint8_t,__fastcall,oRender,(uint8_t*));
RT(0x576630,void,__fastcall,oFogCol,(uint8_t,uint8_t,uint8_t)); RT(0x576660,void,__stdcall,oFogRange,(float,float)); RT(0x576680,void,__cdecl,oFogUpd,(void));
RT(0x5766d0,void,__cdecl,oFlush,(void)); RT(0x576710,uint8_t,__fastcall,oSetMode,(int16_t,int16_t,int32_t,int16_t,int16_t,uint8_t));
RT(0x5777a0,uint8_t,__fastcall,oInit,(int16_t,int16_t,int32_t,int16_t,int16_t,uint8_t,uint8_t)); RT(0x577950,void,__cdecl,oShutdown,(void));
RT(0x5779b0,uint8_t,__stdcall,oGamma,(float)); RT(0x5779e0,void,__cdecl,oDeact,(void)); RT(0x5779f0,void,__cdecl,oAct,(void));
RT(0x577a00,uint8_t,__fastcall,oLfbLock,(uint8_t,HalFrameBufferInfo*)); RT(0x577ac0,uint8_t,__cdecl,oLfbUnlock,(void));
static int nops[16];
static uint32_t rbits(void){ return rnd()|(rnd()<<12); }
static float rfloat(void){ switch(rnd()%8){ case 0: return 0; case 1: return -1.5f; case 2: { uint32_t u=0x7fc00000; float f; memcpy(&f,&u,4); return f; } case 3: return frnd(-1000,1000); default: return frnd(0,100); } }
static void setup(uint32_t seed){
  sst=seed*2654435761u+1; busyn=seed; acc=1;
  memset((void*)0x72dfa4,0,0x1d0); memset((void*)0x6d12f8,0,8);
  install_dev_stubs(); install_tex_stubs(); patch_dev_callees();
  g_glideHwConfig.num_sst=1+rnd()%3; for(int i=0;i<4;i++){ g_glideHwConfig.SSTs[i].type=rnd()%4; }
  g_glideBoard=rnd()%3; g_glideCurRes=rnd()%3==0?0xff:rnd()%16; g_glideFlags=rbits()&0x80010018; g_glideNear=frnd(0.1,10); g_glideFar=g_glideNear+frnd(0,5000);
  g_glideFogStart=rfloat(); g_glideFogEnd=rfloat(); *(uint16_t*)0x7907e0=640; *(uint16_t*)0x7907e2=480; *(uint32_t*)0x796628=0x1234;
  *(uint8_t*)0x6d1514=rnd()%2; g_glideBorderTop=rnd()%100; }
static uint64_t digest(void){ uint64_t h=acc; uint32_t*a=(uint32_t*)ARENA; uint32_t n=(*brk_-ARENA+64)/4; for(uint32_t i=0;i<n;i++) h=(h^a[i])*0x100000001b3ull;
  for(uint32_t i=0x72dfa4;i<0x72e500;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; for(uint32_t i=0x6d12f8;i<0x6d1300;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; return h; }
static void run(uint32_t seed,int steps,uint64_t*dig){
  rs=seed; setup(seed);
  for(int st=0; st<steps; st++){
    int op=rnd()%16; nops[op]++;
    switch(op){
    case 0: oSwap(); break;
    case 1: { float r=oNorm(rfloat()); uint32_t u; memcpy(&u,&r,4); mix(u); } break;
    case 2: { uint8_t r=oRender((uint8_t*)(0x30001000+rnd()%1000)); mix(r); } break;
    case 3: oFogCol(rnd(),rnd(),rnd()); break;
    case 4: oFogRange(rfloat(),rfloat()); break;
    case 5: if(rnd()%3==0){ g_glideFogEnd=g_glideFogStart; } oFogUpd(); break;
    case 6: oFlush(); break;
    case 7: case 8: { static const int16_t w[]={320,400,512,640,800,1024,640,640,800}; static const int16_t h[]={200,240,384,480,600,768,400,350,500};
        int k=rnd()%9; int16_t bt=rnd()%4?(rnd()%4)*20:rnd()%100, bb=rnd()%4?(rnd()%4)*20:rnd()%100; if(rnd()%5==0){ bt=bb=0; }
        uint8_t r=oSetMode(w[k],h[k]-(rnd()%2?bt+bb:0),16,bt,bb,rnd()); mix(r); } break;
    case 9: case 10: { uint8_t r=oInit(640,480-(rnd()%2)*80,16,rnd()%2*40,rnd()%2*40,rnd(),rnd()%4); mix(r); } break;
    case 11: oShutdown(); break;
    case 12: { uint8_t r=oGamma(rfloat()); mix(r); } break;
    case 13: if(rnd()%2) oAct(); else oDeact(); break;
    case 14: { HalFrameBufferInfo fb; memset(&fb,0x55,sizeof fb); uint8_t r=oLfbLock(rnd(),&fb); mix(r); for(int i=0;i<sizeof fb;i++) mix(((uint8_t*)&fb)[i]); } break;
    case 15: { uint8_t r=oLfbUnlock(); mix(r); } break;
    }
    dig[st]=digest();
  }
  dig[steps]=digest(); }
int main(int c,char**v){ h_init(); softassert=0; int seeds=c>1?atoi(v[1]):300, steps=c>2?atoi(v[2]):60;
  Snap s0=snap(); int bad=0; uint64_t*dO=malloc(8*(steps+2)),*dN=malloc(8*(steps+2));
  for(int sd=0; sd<seeds; sd++){ uint32_t seed=sd*7919+3; setcw(0x27f);
    restore(s0); hooks_off(); run(seed,steps,dO); Snap o=snap(); restore(s0); hooks_on(); gcounting=1; run(seed,steps,dN); gcounting=0; hooks_off();
    int first=-1; for(int i=0;i<=steps;i++) if(dO[i]!=dN[i]){ first=i; break; }
    int d=cmp(o,0,2); if(first>=0||d){ bad++; printf("BAD seed %u: first diff at step %d, final mem diffs %d\n",seed,first,d); }
    free(o.g); free(o.a); }
  printf("hooks %d; ops:",nhk); for(int i=0;i<16;i++) printf(" %d",nops[i]/2); printf("\n");
  printf("calls: swap %ld fogcol %ld pend %ld winclose %ld winopen %ld gamma %ld boards %ld init %ld hw %ld select %ld shutdown %ld ctrl %ld lfblock %ld unlock %ld log %ld putenv %ld exec %ld\n",gcnt[10],gcnt[11],gcnt[12],gcnt[13],gcnt[14],gcnt[15],gcnt[16],gcnt[17],gcnt[18],gcnt[19],gcnt[20],gcnt[21],gcnt[22],gcnt[23],gcnt[24],gcnt[25],gcnt[28]);
  printf("%d seeds x %d steps, %d bad\n",seeds,steps,bad); return bad!=0; }
