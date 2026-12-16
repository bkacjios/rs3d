// Differential test for src/pc/lec_main.c (LecMain*, LogMemory, CopyBytes, AddSleepEntries) against the
// original. All services are tracing stubs that hash their arguments (strings by content).
// Run: tools/platform/diff/run.sh t_lec [runs]
#include "h.h"
#include <stdarg.h>
#include "platform/base.h"
#include "pc/lec_main.c"

static uint64_t acc; static void mix(uint64_t v){ acc=acc*0x100000001b3ull+v+0x9e37; }
static void mixs(const char*s){ mix(s?strlen(s):999); if(s) for(;*s;s++) mix((u8)*s); }
static void __cdecl s_log(const char*f,...){ char b[256]; va_list a; va_start(a,f); vsnprintf(b,256,f,a); va_end(a); mix(1); mixs(b); }
static u32 __cdecl s_free(void){ mix(2); return rnd(); }
static void* __cdecl s_malloc(u32 n){ mix(3); mix(n); return h_malloc(n,0); }
static void __cdecl s_cfree(void*p){ mix(4); mix((u32)p); }
static s32 __cdecl s_sscanf(const char*s,const char*f,...){ mix(5); mixs(s); mixs(f); va_list a; va_start(a,f); s32*o=va_arg(a,s32*); va_end(a); *o=rnd(); mix(*o); return 1; }
static s32 __cdecl s_printf(const char*f,...){ char b[256]; va_list a; va_start(a,f); vsnprintf(b,256,f,a); va_end(a); mix(6); mixs(b); return 0; }
static LecHost* host;
static s32 __cdecl h_sub(void*l,const char*c){ mix(7); mix((u32)l); mix((u32)c); return rnd()%4==0; }
static s32 __cdecl h_unsub(void*l){ mix(8); mix((u32)l); return 0; }
static LecHost* __cdecl s_init(void*e,void*l,const char*d,const char*o){ mix(9); mix((u32)e); mix((u32)l); mixs(d); mixs(o); return rnd()%5==0?NULL:host; }
static s32 __cdecl s_startup(void){ mix(10); return rnd()%3==0; }
static s32 __cdecl s_shutdown(void){ mix(11); return 0; }
static s32 __cdecl s_unreg(void){ mix(12); return 0; }
static void __cdecl s_err(const char*f,...){ mix(13); mixs(f); }
static int popn; static char* __cdecl s_pop(s32 a){ mix(14); mix(a); static char*m[]={"err one","err two"}; return popn<2&&rnd()%2?m[popn++]:NULL; }
// config stubs: (tag, value) pairs until tag 0; stringTags is a bitmask of tags whose value is a string
static void cfg(int id,u32 strmask,s32 tag,va_list a){ mix(20+id); while(tag){ mix(tag); if(strmask>>tag&1) mixs(va_arg(a,const char*)); else mix(va_arg(a,u32)); tag=va_arg(a,s32);} }
static s32 __cdecl s_bundle(s32 t,...){ va_list a; va_start(a,t); cfg(0,(1<<2)|(1<<3),t,a); va_end(a); return 0; }
static s32 __cdecl s_zfil(s32 t,...){ va_list a; va_start(a,t); cfg(1,1<<1,t,a); va_end(a); return 0; }
static s32 __cdecl s_reg(s32 t,...){ va_list a; va_start(a,t); cfg(2,0x1e,t,a); va_end(a); return 0; }
static s32 __cdecl s_video(s32 t,...){ va_list a; va_start(a,t); cfg(3,0,t,a); va_end(a); return 0; }
static s32 __cdecl s_script(s32 t,...){ va_list a; va_start(a,t); cfg(4,0,t,a); va_end(a); return 0; }
static void __cdecl s_run(s32 argc,char**argv){ mix(30); mix(argc); for(int i=0;i<argc;i++) mixs(argv[i]); }
static void __cdecl s_initdef(void){ mix(31); }
static void __cdecl s_fettinit(s32 argc,char**argv){ mix(32); mix(argc); for(int i=0;i<argc;i++) mixs(argv[i]); }

typedef void(__cdecl*F0)(void); typedef void(__cdecl*F1)(void*); typedef void(__cdecl*F3)(void*,void*,s32);
typedef void(__cdecl*FM)(s32,char**); typedef void(__cdecl*FR)(s32,char**,s32);
static void scenario(int which,void*fn,uint32_t seed){
  rs=seed; acc=1; popn=0;
  host=h_malloc(0x30,0); host->BatchSubscribe=h_sub; host->BatchUnsubscribe=h_unsub;
  void**db=h_malloc(0x40,0); db[8]=s_run; *(void***)0x708638=db;
  *(s32*)0x658828=rnd()%100; *(s32*)0x658824=rnd();
  *(s32*)0x658830=rnd()%2; *(s32*)0x658834=rnd()%2; *(s32*)0x658838=rnd()%2; *(s32*)0x65883c=rnd()%2; *(s32*)0x658840=rnd()%2;
  memset((void*)0x658848,0,0x200); if(rnd()%2) strcpy((char*)0x658848,"PRE ");
  if(which==0){ ((F1)fn)((void*)0x60d7f4); mix(*(s32*)0x658828); }
  else if(which==1){ int n=rnd()%70; u8*s=h_malloc(100,0),*d=h_malloc(100,0); for(int i=0;i<100;i++){ s[i]=rnd(); d[i]=rnd(); }
    if(rnd()%4==0){ for(int i=0;i<100;i+=8) if(rnd()%2){ *(u32*)(s+i+4)=0x7ff40000|rnd()%0xffff; } }
    ((F3)fn)(d+rnd()%8,s+rnd()%8,n); }
  else if(which==2){ for(int k=0;k<rnd()%3+1;k++){ int n=rnd()%5; LecSleepEntry*e=h_malloc(8*(n+1),0); for(int i=0;i<n;i++){ e[i].name=(const char*)(0x60d7f4+i); e[i].fn=(void*)rnd(); } e[n].name=0; e[n].fn=(void*)0x12345678;
      ((F1)fn)(e); } mix((u32)*(void**)0x658844); LecSleepEntry*t=*(void**)0x658844; for(int i=0;t&&t[i].name;i++){ mix((u32)t[i].name); mix((u32)t[i].fn); } }
  else { int argc=rnd()%5; char**argv=h_malloc(40,0); const char*opts[]={"game","/lpath","/v1ff","/x","-l","/l","/v"}; for(int i=0;i<argc;i++){ char*s=h_malloc(16,0); strcpy(s,opts[rnd()%7]); argv[i]=s; }
    *(void**)0x658844=NULL; *(void**)0x708614=(which==4)?(void*)host:NULL;
    if(which==3) ((FM)fn)(argc,argv); else if(which==4){ ((F0)fn)(); } else ((FR)fn)(argc,argv,rnd()%2);
    mix((u32)*(void**)0x708614); mixs((char*)0x658848); mixs((char*)0x658948); }
}
int main(int c,char**v){ h_init(); int runs=c>1?atoi(v[1]):500;
  patch(0x587a50,s_log); patch(0x584b00,s_free); patch(0x59f720,s_malloc); patch(0x5a00f0,s_cfree); patch(0x5a24a0,s_sscanf); patch(0x5a2560,s_printf);
  patch(0x50b720,s_init); patch(0x50b840,s_startup); patch(0x50b93d,s_shutdown); patch(0x50b79c,s_unreg); patch(0x550950,s_err); patch(0x5509c2,s_pop);
  patch(0x51e765,s_bundle); patch(0x51e061,s_zfil); patch(0x552461,s_reg); patch(0x4e7696,s_video); patch(0x50dbce,s_script);
  patch(0x4da876,s_initdef); patch(0x4ea9f0,s_fettinit);
  const char*nm[]={"LogMemory","CopyBytes","AddSleepEntries","LecMain","Shutdown","Restart"};
  void*orig[]={(void*)0x4ea1e6,(void*)0x4ea239,(void*)0x4ea2f0,(void*)0x4ea42c,(void*)0x4ea707,(void*)0x4ea726};
  void*port[]={LecMain_LogMemory,LecMain_CopyBytes,LecMain_AddSleepEntries,LecMain,LecMain_Shutdown,LecMain_Restart};
  Snap s0=snap(); int tot=0;
  for(int w=0;w<6;w++){ int bad=0;
    for(int r=0;r<runs;r++){ restore(s0); scenario(w,orig[w],r*977+w); uint64_t ho=acc; Snap o=snap(); restore(s0); scenario(w,port[w],r*977+w); uint64_t hn=acc;
      int d=cmp(o,0,3); if(d||ho!=hn){bad++; if(bad<4)printf("BAD %s seed %d %llx %llx diffs %d\n",nm[w],r,ho,hn,d);} free(o.g);free(o.a); }
    printf("%s: %d bad of %d\n",nm[w],bad,runs); tot+=bad; }
  return tot!=0; }
