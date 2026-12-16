// differential harness: original code mapped at 0x400000 in a 32-bit Linux process
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <math.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <unistd.h>
#define __cdecl __attribute__((cdecl))
#define __stdcall __attribute__((stdcall))
#define __fastcall __attribute__((fastcall))
#define __thiscall __attribute__((thiscall))
#define ARENA 0x30000000u
#define ARENA_SZ 0x1000000u
#define GLO 0x5e8000u
#define GHI 0x7e1000u
static uint32_t* const brk_ = (uint32_t*)ARENA;
static void* __stdcall h_malloc(uint32_t n, uint32_t f){ uint32_t p=*brk_; n=(n+15)&~15u; *brk_+=n; if(*brk_>ARENA+ARENA_SZ){puts("arena full");exit(1);} return (void*)p; }
static void __stdcall h_free(void*p){ (void)p; }
static int nassert,softassert; static void __cdecl h_assert(const char*e,const char*f,int l){ nassert++; if(softassert)return; printf("ASSERT %s %s:%d\n",e,f,l); fflush(stdout); abort(); }
static void patch(uint32_t a, void* fn){ uint8_t*p=(uint8_t*)a; p[0]=0xe9; *(int32_t*)(p+1)=(int32_t)((uint32_t)fn-(a+5)); }
#include "re/hook.h"
// several source files are included into one test: make the registration names unique without relying on __LINE__
#undef RE_HOOK
#define RE_HOOK2(addr, fn, n) static re_HookReg RE_CAT(re_hook_, n) = {(uintptr_t)(addr), (void*)&(fn), #fn, 0}; \
    __attribute__((constructor)) static void RE_CAT(re_hookreg_, n)(void) { re_RegisterHook(&RE_CAT(re_hook_, n)); }
#define RE_HOOK(addr, fn) RE_HOOK2(addr, fn, __COUNTER__)
// RE_HOOK registers into a table; hooks_on() writes the JMPs over the original code (as the DLL does), hooks_off()
// restores the original bytes, so the "new" run goes through the real hook entry addresses.
static re_HookReg* hk[2048]; static int nhk; static uint8_t hsave[2048][5]; static int hon;
void re_RegisterHook(re_HookReg* h){ hk[nhk++]=h; }
void re_Log(const char* fmt, ...){ (void)fmt; }
static void hooks_on(void){ if(hon) return; hon=1; for(int i=0;i<nhk;i++){ memcpy(hsave[i],(void*)hk[i]->original,5); patch(hk[i]->original,hk[i]->replacement);} }
static void hooks_off(void){ if(!hon) return; hon=0; for(int i=0;i<nhk;i++) memcpy((void*)hk[i]->original,hsave[i],5); }
static void h_init(void){
  void*m=mmap((void*)0x400000,0x3e6000,7,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  if(m!=(void*)0x400000){perror("mmap");exit(1);}
  int fd=open(RE_ROOT "/work/bin/rogue_game.exe",O_RDONLY);
  struct{uint32_t va,n,off;}s[]={{0x401000,0x1bdf99,0x400},{0x5bf000,0x28220,0x1be400},{0x5e8000,0x5dc00,0x1e6800}};
  for(int i=0;i<3;i++) if(pread(fd,(void*)s[i].va,s[i].n,s[i].off)!=(ssize_t)s[i].n){perror("read");exit(1);}
  m=mmap((void*)ARENA,ARENA_SZ,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  if(m!=(void*)ARENA){perror("arena");exit(1);}
  *brk_=ARENA+16;
  patch(0x5846F0,h_malloc); patch(0x584960,h_free); patch(0x59DCF0,h_assert);
}
static void setcw(uint16_t cw){ __asm__ volatile("fninit; fldcw %0"::"m"(cw)); }
typedef struct { uint8_t* g; uint8_t* a; } Snap;
static Snap snap(void){ Snap s; s.g=malloc(GHI-GLO); s.a=malloc(ARENA_SZ); memcpy(s.g,(void*)GLO,GHI-GLO); memcpy(s.a,(void*)ARENA,ARENA_SZ); return s; }
static void restore(Snap s){ memcpy((void*)GLO,s.g,GHI-GLO); memcpy((void*)ARENA,s.a,ARENA_SZ); }
// compares the state with s; prints up to n diffs. float-aware: returns count of real diffs, ulp>tol
static int cmp(Snap s,int tol,int n){
  int bad=0; long soft=0; int maxulp=0;
  for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?s.a:s.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t base=r?ARENA:GLO,cnt=(r?ARENA_SZ:GHI-GLO)/4;
    if(r) cnt=(*brk_-ARENA+64)/4;
    for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]){ int d=(int)(x[i]-y[i]); if(d<0)d=-d; float fx=*(float*)&x[i];
      if(d<=tol&&fabsf(fx)>1e-30f&&fabsf(fx)<1e30f){soft++; if(d>maxulp)maxulp=d; continue;}
      if(bad++<n) printf("  diff %08x: orig %08x new %08x (%g %g)\n",base+i*4,x[i],y[i],fx,*(float*)&y[i]); } }
  printf("  %d diffs, %ld within %d ulp (max %d)\n",bad,soft,tol,maxulp); return bad; }
static uint32_t rs=1; static uint32_t rnd(void){ rs=rs*1664525u+1013904223u; return rs>>8; }
static float frnd(float a,float b){ return a+(b-a)*(rnd()%100000)/100000.0f; }
