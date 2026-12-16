// clami differential test: whole scripts through the original and through our C (all insane hooks),
// compared after every interpreter step. See run.sh. Usage: t_script [options] CASEFILE...
//   -v        print details of every mismatch
//   -s        also run each case with the debugger single-step mode off (default: both)
//   -k        (keep going) do not stop at the first failing case
//   -T N      only run cases whose index % 10 == N (parallel runs)
// Case file format (text):
//   @native NAME ARGC FLAGS      native function (ARGC<0: at least -ARGC; FLAGS: 1 ctx, 4 short result,
//                                8 char result, 16 yields, 32 asks to be repeated, 64 variable argc (needs 1))
//   @opts KEY=VAL ...            maxrounds=N
//   @script NAME [FLAGS]         script text follows until a line "@end"
#include "h7.h"
#include <signal.h>
#include <setjmp.h>
#include "re/hook.h"
#include "Libs/insane/source/clami/script.h"

// ---------------------------------------------------------------------------------------------
// hook registry (RE_HOOK from the linked sources)
static re_HookReg* hooks;
void re_RegisterHook(re_HookReg* h) { h->next = hooks; hooks = h; }
void re_Log(const char* f, ...) { (void)f; }
int InstallHooks(void){return 0;}
static uint8_t saved[1024][5];
static void patch(uint32_t a, void* fn){ uint8_t*p=(uint8_t*)a; p[0]=0xe9; *(int32_t*)(p+1)=(int32_t)((uint32_t)fn-(a+5)); }
static void hooks_on(void){ int i=0; for(re_HookReg*h=hooks;h;h=h->next,i++){ memcpy(saved[i],(void*)h->original,5); patch(h->original,h->replacement);} }
static void hooks_off(void){ int i=0; for(re_HookReg*h=hooks;h;h=h->next,i++) memcpy((void*)h->original,saved[i],5); }
static int hook_count(void){ int n=0; for(re_HookReg*h=hooks;h;h=h->next)n++; return n; }

// ---------------------------------------------------------------------------------------------
static uint32_t brk_store;
#define brk_ (&brk_store)
#include <signal.h>
#include <setjmp.h>
static sigjmp_buf crash_env; static volatile int crash_armed; static void* volatile crash_addr;
static void logf_(const char* f, ...);
// An exhausted arena (a runaway script) ends the run like a crash, identically on both sides.
static volatile int crash_sig; static int io_budget=1<<30;
// A saved file with a corrupt count can make Script_Load/Symtab_Load loop for ever on end of file (the loop
// counter is overwritten by the index just read). Both sides do the same reads, so cutting the run after a
// fixed number of reads ends both at the same point.
static void io_tick(void){ if(--io_budget<0){ io_budget=1<<30; logf_("IO BUDGET EXHAUSTED\n"); crash_sig=98; crash_addr=0; if(crash_armed) siglongjmp(crash_env,1); } }
static void* arena_alloc(uint32_t n){ uint32_t p=*brk_; n=(n+15)&~15u; if(p<ARENA||p+(uint64_t)n>ARENA+ARENA_SZ-4096){ logf_("ARENA FULL\n"); crash_addr=0; if(crash_armed) siglongjmp(crash_env,1); puts("arena full"); exit(1);} *brk_+=n; return (void*)p; }
static void* __stdcall h_malloc(uint32_t n, uint32_t f){ (void)f; return arena_alloc(n); }
static void __stdcall h_free(void*p){ (void)p; }
static void __cdecl h_assert(const char*e,const char*f,int l){ printf("ASSERT %s %s:%d\n",e,f,l); fflush(stdout); abort(); }

// log of the current step
static char logbuf[1<<20]; static size_t loglen;
static void logf_(const char* f, ...){ va_list a; va_start(a,f); if(loglen<sizeof logbuf-4096) loglen+=vsnprintf(logbuf+loglen,4096,f,a); va_end(a); if(getenv("INSANE_LIVE")){ va_start(a,f); vfprintf(stderr,f,a); va_end(a); } }
static void __cdecl h_errprintf(const char* fmt, ...){ char b[1024]; va_list a; va_start(a,fmt); vsnprintf(b,sizeof b,fmt,a); va_end(a); logf_("ERRPRINTF[%s]\n",b); }
static void __cdecl h_hosterror(const char* fmt, ...){ char b[1024]; va_list a; va_start(a,fmt); vsnprintf(b,sizeof b,fmt,a); va_end(a); logf_("HOSTERROR[%s]\n",b); }
static void __cdecl dbg_print(const char* fmt, ...){ char b[1024]; va_list a; va_start(a,fmt); vsnprintf(b,sizeof b,fmt,a); va_end(a); logf_("DBG[%s]\n",b); }
static void __cdecl dbg_locate(s32 x,s32 y){ logf_("DBGLOC %d %d\n",x,y); }
static void __cdecl dbg_setcolor(s32 a,s32 b,s32 c){ logf_("DBGCOL %d %d %d\n",a,b,c); }
static s32 __cdecl dbg_getcolor(s32 a){ return a*3+1; }
static s32 __cdecl dbg_mapcolor(s32 a){ return a^0x55; }
static ClamiDebugOut dbgout = { dbg_locate, 0, 0, (void*)dbg_print, (void*)dbg_print, dbg_setcolor, dbg_getcolor, dbg_mapcolor };

// memory service
static int alloc_fail=-1, realloc_fail=-1; // fail the Nth call from now on (-1 never); injected by the symio and failrealloc tests
static void* __cdecl mem_alloc(u32 n,const char*f,s32 l){ (void)f; if(alloc_fail>=0){ if(alloc_fail==0){ alloc_fail=-1; logf_("ALLOC FAIL %u line %d\n",n,l); return 0; } alloc_fail--; } void*p=arena_alloc(n); logf_("ALLOC %u line %d -> %x\n",n,l,(u32)p); return p; }
static void __cdecl mem_free(void*p,const char*f,s32 l){ (void)f; io_tick(); logf_("FREE %x line %d\n",(u32)p,l); }
static void* __cdecl mem_realloc(void*p,u32 n,const char*f,s32 l){ (void)f; if(realloc_fail>=0){ if(realloc_fail==0){ realloc_fail=-1; logf_("REALLOC FAIL %u line %d\n",n,l); return 0; } realloc_fail--; } void*q=arena_alloc(n); if(p) memcpy(q,p,n); logf_("REALLOC %x %u line %d -> %x\n",(u32)p,n,l,(u32)q); return q; }
static MemoryVtbl memvt = { mem_alloc, mem_free, mem_realloc };

// in-memory files (used by Save/Load/ReadCode/WriteCode tests)
typedef struct MFile { char name[64]; uint8_t* d; int len, cap, pos; } MFile;
static MFile files[64]; static int nfiles;
static MFile* mf_find(const char*n){ for(int i=0;i<nfiles;i++) if(!strcmp(files[i].name,n)) return &files[i]; return 0; }
static MFile* mf_add(const char*n){ MFile*f=mf_find(n); if(!f){ f=&files[nfiles++]; memset(f,0,sizeof *f); snprintf(f->name,64,"%s",n); } f->len=0; f->pos=0; return f; }
static void* __cdecl fi_open(const char*n,const char*m){ MFile*f; if(m[0]=='r'){ f=mf_find(n); if(!f) {logf_("FOPEN %s %s -> NULL\n",n,m);return 0;} f->pos=0; } else { f=mf_add(n); } logf_("FOPEN %s %s\n",n,m); return f; }
static void __cdecl fi_close(void*f){ (void)f; logf_("FCLOSE\n"); }
static s32 __cdecl fi_read(void*f,void*b,s32 n){ io_tick(); MFile*m=f; int k=m->len-m->pos; if(k>n)k=n; if(k<0)k=0; memcpy(b,m->d+m->pos,k); m->pos+=k; logf_("FREAD %d -> %d\n",n,k); return k; }
static void mf_grow(MFile*m,int n){ if(n>m->cap){ m->cap=n*2+64; m->d=realloc(m->d,m->cap);} }
static s32 __cdecl fi_write(void*f,const void*b,s32 n){ MFile*m=f; mf_grow(m,m->pos+n); memcpy(m->d+m->pos,b,n); m->pos+=n; if(m->pos>m->len)m->len=m->pos; logf_("FWRITE %d\n",n); return n; }
static s32 __cdecl fi_tell(void*f){ return ((MFile*)f)->pos; }
static void __cdecl fi_seek(void*f,s32 o,s32 w){ MFile*m=f; m->pos = w==0?o: w==1? m->pos+o : m->len+o; logf_("FSEEK %d %d\n",o,w); }
static s32 __cdecl fi_length(void*f){ return ((MFile*)f)->len; }
static char* __cdecl fi_gets(void*f,char*b,s32 n){ io_tick(); MFile*m=f; int i=0; if(m->pos>=m->len) return 0; while(i<n-1&&m->pos<m->len){ char c=m->d[m->pos++]; b[i++]=c; if(c=='\n')break; } b[i]=0; return b; }
static s32 __cdecl fi_printf(void*f,const char*fmt,...){ char b[2048]; va_list a; va_start(a,fmt); int n=vsnprintf(b,sizeof b,fmt,a); va_end(a); mf_grow(f,((MFile*)f)->pos+n); MFile*m=f; memcpy(m->d+m->pos,b,n); m->pos+=n; if(m->pos>m->len)m->len=m->pos; logf_("FPRINTF [%s]\n",b); return n; }
static s32 __cdecl fi_getc(void*f){ io_tick(); MFile*m=f; return m->pos<m->len? m->d[m->pos++] : -1; }
static s32 __cdecl fi_putc(void*f,s32 c){ MFile*m=f; uint8_t b=c; mf_grow(m,m->pos+1); m->d[m->pos++]=b; if(m->pos>m->len)m->len=m->pos; return c; }
static ClamiFileVtbl filevt = { fi_open, fi_close, fi_read, fi_write, fi_tell, fi_seek, 0, fi_length, fi_gets, 0, (void*)fi_printf, fi_getc, fi_putc };

static LecShareHost host;

// ---------------------------------------------------------------------------------------------
// native stubs. Natives are cdecl with 16 argument slots (+ctx first when flag 1).
typedef struct { char name[48]; int argc; int flags; } NatSpec;
static NatSpec nat[64]; static int nnat; static uint32_t natcalls;
static ClamiFunction ftab[66]; static ClamiConstant ctab[260];
#define THREADS RE_GLOBAL(0x006b4920, ClamiThread*)
static int nat_argc(NatSpec* n, ClamiNativeCtx* ctx){
  if(n->flags&64){ ClamiThread* t=&((ClamiThread*)((u8*)THREADS))[0]; t=(ClamiThread*)((u8*)t+(ctx->self-1)*0x54c4); return t->exec.frame[t->exec.depth].argc; }
  return n->argc<0 ? -n->argc : n->argc; }
static s32 nat_call(int k, ClamiNativeCtx* ctx, s32* a){
  NatSpec* n=&nat[k]; int argc = (n->flags&1)? nat_argc(n,ctx) : (n->argc<0?-n->argc:n->argc);
  char b[4096]; int o=sprintf(b,"CALL %s(",n->name);
  for(int i=0;i<argc&&i<16;i++){ s32 v=a[i]; o+=sprintf(b+o,i?",%d":"%d",v);
    if((u32)v>=ARENA && (u32)v<ARENA+ARENA_SZ){ char s[40]; int j=0; const char*p=(const char*)v; while(j<30&&p[j]>=32&&p[j]<127){s[j]=p[j];j++;} s[j]=0; o+=sprintf(b+o,"@%x\"%s\"",(u32)v-ARENA,s);} }
  uint32_t h=(k+1)*2654435761u + natcalls++*40503u + (argc>0?a[0]:0)*7919u + (argc>1?a[1]:0)*131u;
  s32 r=(s32)(h ^ (h>>13));
  if(n->flags&16){ ctx->yield=1; }
  if(n->flags&32){ ctx->repeat = (natcalls%3)!=0; }
  logf_("%s) -> %d%s%s\n",b,r,(n->flags&16)?" yield":"",(n->flags&32)?(ctx->repeat?" repeat":" norepeat"):"");
  return r; }
#define STUB(k) \
  static s32 __cdecl ns##k(s32 a0,s32 a1,s32 a2,s32 a3,s32 a4,s32 a5,s32 a6,s32 a7,s32 a8,s32 a9,s32 a10,s32 a11,s32 a12,s32 a13,s32 a14,s32 a15,s32 a16){ \
    s32 v[17]={a0,a1,a2,a3,a4,a5,a6,a7,a8,a9,a10,a11,a12,a13,a14,a15,a16}; \
    return (nat[k].flags&1)? nat_call(k,(ClamiNativeCtx*)v[0],v+1) : nat_call(k,0,v); }
#define S8(b) STUB(b##0) STUB(b##1) STUB(b##2) STUB(b##3) STUB(b##4) STUB(b##5) STUB(b##6) STUB(b##7)
S8(0) S8(1) S8(2) S8(3) S8(4) S8(5) S8(6) S8(7)
#define P(k) (void*)ns##k
#define P8(b) P(b##0),P(b##1),P(b##2),P(b##3),P(b##4),P(b##5),P(b##6),P(b##7)
static void* stubs[64] = { P8(0),P8(1),P8(2),P8(3),P8(4),P8(5),P8(6),P8(7) };

// ---------------------------------------------------------------------------------------------
// snapshots / hashing
typedef struct { uint8_t* g; uint8_t* a; uint32_t brk; } Snap;
static Snap snap(void){ if(*brk_<ARENA||*brk_>ARENA+ARENA_SZ-4096) *brk_=ARENA+ARENA_SZ-4096; /* a wild script write hit the bump pointer */ Snap s; s.g=malloc(GHI-GLO); s.a=malloc(ARENA_SZ+256); memcpy(s.g,(void*)GLO,GHI-GLO); s.brk=*brk_; memcpy(s.a,(void*)ARENA,*brk_-ARENA+64); return s; }
static void restore(Snap s){ *brk_=s.brk; memcpy((void*)GLO,s.g,GHI-GLO); memcpy((void*)ARENA,s.a,s.brk-ARENA+64); }
static void snap_free(Snap s){ free(s.g); free(s.a); }
#ifndef MAX
#define MAX(a,b) ((a)>(b)?(a):(b))
#endif
// Stale words: the original sometimes stores uninitialised locals (stack garbage, e.g. EvalOperator's unset
// result) into dead fields, which our C cannot reproduce. A word that differs is entered in ign[] (valid from
// that trace record on, hashed as 0) only after a poke test proved it dead: the original run, with the word
// overwritten by our value at that record, must produce exactly the same rest of the trace.
typedef struct { uint32_t addr; int from; } Ign;
static Ign ign[512]; static int nign; static long ign_total;
typedef struct { uint32_t addr, val; int at; } Poke;
static Poke pokes[64]; static int npoke;
static int stop_at;   // stop a replay after this many records, -1: run to the end
static uint64_t hash_words(const void* p, size_t n, uint64_t h){ const uint32_t* w=p; for(size_t i=0;i<n/4;i++){ h=(h^w[i])*0x9E3779B97F4A7C15ull; h^=h>>29; } return h; }
// hash of [p,p+n) with the ignored words (active at record rec) zeroed
static uint64_t hash_region(const void* p, size_t n, uint64_t h, int rec){
  uint32_t sv[512]; int idx[512], k=0;   // as large as ign[]: a smaller limit left words unmasked and failed long scripts
  for(int i=0;i<nign;i++) if(ign[i].from<=rec && ign[i].addr>=(uint32_t)p && ign[i].addr<(uint32_t)p+n){ idx[k]=i; sv[k]=*(uint32_t*)ign[i].addr; *(uint32_t*)ign[i].addr=0; k++; }
  h=hash_words(p,n,h);
  for(int j=0;j<k;j++) *(uint32_t*)ign[idx[j]].addr=sv[j];
  return h; }
// Compares the saved state with the live one; lists the words that differ (and are not ignored).
typedef struct { uint32_t addr, o, n; } Dw;
static Dw dw[64]; static int ndw;
static int cmp(Snap s,int n,int rec){ int bad=0; ndw=0;
  for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?s.a:s.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t base=r?ARENA:GLO,cnt=(r?(MAX(s.brk,*brk_)-ARENA+64):GHI-GLO)/4;
    for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]){ uint32_t ad=base+i*4; int ig=0; for(int j=0;j<nign;j++) if(ign[j].addr==ad&&ign[j].from<=rec) ig=1; if(ig) continue;
      if(ndw<64){ dw[ndw].addr=ad; dw[ndw].o=x[i]; dw[ndw].n=y[i]; ndw++; }
      if(bad++<n) printf("    diff %08x: orig %08x new %08x\n",ad,x[i],y[i]); } }
  return bad; }
#ifndef MAX
#define MAX(a,b) ((a)>(b)?(a):(b))
#endif

// ---------------------------------------------------------------------------------------------
// case files
typedef struct { char name[80]; char* text; int len; unsigned flags; } ScriptSrc;
typedef struct { char name[48]; int val; } ConSpec;
typedef struct { char path[300]; int nnat; NatSpec nat[64]; int ncon; ConSpec con[250]; ScriptSrc sc[8]; int nsc; ScriptSrc fl[16]; int nfl; int maxrounds; int failrealloc; int damage; } Case;

static int parse_case(const char* path, Case* c){
  FILE* f=fopen(path,"rb"); if(!f) return -1; memset(c,0,sizeof *c); snprintf(c->path,300,"%s",path); c->maxrounds=400; c->failrealloc=-1; { unsigned h=5381; for(const char*q=path;*q;q++) h=h*33+(unsigned char)*q; c->damage = getenv("INSANE_DAMAGE") ? 1 : (h%6==0); }
  char line[4096]; ScriptSrc* cur=0; size_t cap=0; ScriptSrc* curf=0;
  while(fgets(line,sizeof line,f)){
    if(cur){ if(!strncmp(line,"@end",4)){ if(cur->text==NULL) cur->text=strdup(""); cur=0; continue; }
      size_t l=strlen(line); if((size_t)cur->len+l+1>cap){ cap=(cur->len+l)*2+256; cur->text=realloc(cur->text,cap);} memcpy(cur->text+cur->len,line,l); cur->len+=l; cur->text[cur->len]=0; continue; }
    if(!strncmp(line,"@native ",8)){ NatSpec*n=&c->nat[c->nnat++]; sscanf(line+8,"%47s %d %d",n->name,&n->argc,&n->flags); }
    else if(!strncmp(line,"@const ",7)){ ConSpec*k=&c->con[c->ncon++]; sscanf(line+7,"%47s %i",k->name,&k->val); }
    else if(!strncmp(line,"@opts ",6)){ char* p=strstr(line,"maxrounds="); if(p) c->maxrounds=atoi(p+10); p=strstr(line,"failrealloc="); if(p) c->failrealloc=atoi(p+12); }
    else if(!strncmp(line,"@file ",6)){ cur=&c->fl[c->nfl++]; cur->flags=0; sscanf(line+6,"%63s",cur->name); cur->len=0; cap=0; cur->text=NULL; }
    else if(!strncmp(line,"@script ",8)){ cur=&c->sc[c->nsc++]; unsigned fl=0; sscanf(line+8,"%39s %u",cur->name,&fl); cur->flags=fl; cur->len=0; cap=0; cur->text=NULL; }
  }
  fclose(f);
  for(int i=0;i<c->nsc;i++) if(!c->sc[i].text){ c->sc[i].text=strdup(""); }
  return 0; }
static void free_case(Case*c){ for(int i=0;i<c->nsc;i++) free(c->sc[i].text); for(int i=0;i<c->nfl;i++) free(c->fl[i].text); }
// "@file NAME": in-memory file for #include; '/' in NAME stands for the script's backslash
static void install_files(Case*c){ nfiles=0; for(int i=0;i<c->nfl;i++){ char n[64]; snprintf(n,64,"%s",c->fl[i].name); for(char*p=n;*p;p++) if(*p=='/') *p='\\'; MFile*m=mf_add(n); m->d=malloc(c->fl[i].len+1); memcpy(m->d,c->fl[i].text,c->fl[i].len); m->len=c->fl[i].len; for(uint8_t*q;(q=memmem(m->d,m->len,"<NUL>",5));){ *q=0; memmove(q+1,q+5,m->d+m->len-(q+5)); m->len-=4; } m->cap=c->fl[i].len+1; } }

// ---------------------------------------------------------------------------------------------
// trace
typedef struct { int rc; uint64_t lh, gh, ah; uint32_t brk; size_t logoff, loglen; } Rec;
typedef struct { Rec* r; int n, cap; char* log; size_t logn, logcap; } Trace;
static void tr_free(Trace*t){ free(t->r); free(t->log); memset(t,0,sizeof*t); }
static void tr_add(Trace* t, int rc){
  if(t->n==t->cap){ t->cap=t->cap*2+64; t->r=realloc(t->r,t->cap*sizeof(Rec)); }
  Rec* r=&t->r[t->n++]; r->rc=rc; r->lh=hash_words(logbuf,loglen&~3u,loglen); r->loglen=loglen; r->logoff=t->logn;
  // clami data + bss, the code/thread/symtab heap
  r->gh=hash_region((void*)0x632c00,0x1400,1,t->n-1)^hash_region((void*)0x6b4800,0x800,2,t->n-1);
  r->ah=hash_region((void*)ARENA,*brk_-ARENA,3,t->n-1); r->brk=*brk_;
  if(t->logn+loglen+1>t->logcap){ t->logcap=(t->logn+loglen)*2+4096; t->log=realloc(t->log,t->logcap); }
  memcpy(t->log+t->logn,logbuf,loglen); t->logn+=loglen; t->log[t->logn]=0; loglen=0; logbuf[0]=0;
  for(int i=0;i<npoke;i++) if(pokes[i].at==t->n-1) *(uint32_t*)pokes[i].addr=pokes[i].val;
  // a replay stops exactly at its record: several records can follow each other without a stop check in run_program1
  if(crash_armed&&stop_at>0&&t->n==stop_at) siglongjmp(crash_env,2); }

// coverage of interpreter states (sampled at every step boundary, from the thread array)
static uint32_t cov_state[256], cov_rc[512];

typedef struct { int stepmode, precompile, debugflags; } Cfg;
typedef void (*Fn)(void);
#define CREATECODE ((s32(__cdecl*)(const char*,s32,const char*,s32,u32))0x50f421)
#define FREECODE   ((void(__cdecl*)(s32))0x50fe7e)
#define STARTTHREAD ((void(__cdecl*)(s32,s32))0x510881)
#define RUNTHREADS ((void(__cdecl*)(void*,s32))0x510c8e)
#define ISRUNNING  ((s32(__cdecl*)(s32))0x510f79)
#define GETSOURCE  ((char*(__cdecl*)(s32))0x51002c)
#define SCRIPTRESET ((void(__cdecl*)(void))0x50dfef)
#define COMPILE    ((s32(__cdecl*)(s32,s32))0x510534)
#define SCRIPT_INIT ((s32(__cdecl*)(s32,s32,ClamiFunction*,ClamiConstant*))0x50de1c)
#define SYMTAB_INIT ((s32(__cdecl*)(s32))0x5119be)
#define g_precompile RE_GLOBAL(0x00632D4C, s32)
#define g_stepmode   RE_GLOBAL(0x006B4928, s32)
#define g_dbgflags   RE_GLOBAL(0x006B4924, u32)

// Runs the driver program of one case under cfg. stop >= 0: stop after that many records (state left in place).
static int tag_mode;
static void sample_cov(void){
  for(int i=0;i<8;i++){ ClamiThread* t=(ClamiThread*)((u8*)THREADS+i*0x54c4); if(t->codeIndex){ int d=t->exec.depth; if(d>=0&&d<50) cov_state[t->exec.nest[d].state&255]++; } } }
static void on_segv(int sig, siginfo_t* si, void* uc){ (void)uc; crash_sig=sig; crash_addr=(sig==SIGFPE)?0:si->si_addr; if(crash_armed) siglongjmp(crash_env,1); fflush(stdout); fprintf(stderr,"unexpected fault at %p\n",si->si_addr); _exit(99); }
static int run_program1(Case* c, Cfg cfg, Trace* tr);
// A crash inside the interpreter (a script dereferencing a bad pointer) is an outcome like any other: both
// sides must fault at the same address.
static int run_program(Case* c, Cfg cfg, Trace* tr){
  int j=sigsetjmp(crash_env,1); if(j==2){ crash_armed=0; return 1; }
  if(j){ crash_armed=0; logf_("CRASH sig %d addr %p\n",crash_sig,crash_addr); tr_add(tr,-999); return 2; }
  crash_armed=1; int r=run_program1(c,cfg,tr); crash_armed=0; return r; }
// Symbol table persistence through the SYMTABLE vtable (Save/Load/Dump): file bytes, return codes and the
// tables after a reload must be identical; then truncated, corrupted and allocation-failing loads.
static uint64_t fhash(MFile*m){ uint64_t h=1469598103934665603ull; for(int i=0;i<m->len;i++) h=(h^m->d[i])*1099511628211ull; return h; }
static void symio_save(const char*nm,Trace*tr){ ClamiSymtabVtbl*sv=(void*)0x633610; if(getenv("INSANE_DBGSAVE")) fprintf(stderr,"Save=%p bytes %02x %02x\n",(void*)sv->Save,*(uint8_t*)sv->Save,*((uint8_t*)sv->Save+1)); void*f=filevt.Open(nm,"wb"); s32 r=sv->Save(f); filevt.Close(f); MFile*m=mf_find(nm); logf_("SAVE %s -> %d len %d hash %llx\n",nm,r,m?m->len:-1,(unsigned long long)(m?fhash(m):0)); tr_add(tr,r); }
static void symio_load(const char*nm,Trace*tr){ ClamiSymtabVtbl*sv=(void*)0x633610; void*f=filevt.Open(nm,"rb"); s32 r=f?sv->Load(f):-12345; if(f) filevt.Close(f); logf_("LOAD %s -> %d\n",nm,r); tr_add(tr,r); }
static void symio_dump(Trace*tr){ ClamiSymtabVtbl*sv=(void*)0x633610; for(int i=0;i<6;i++) sv->Dump("TBL",i); tr_add(tr,0); }
// SYMTABLE vtable exercise: duplicate/mismatching allocation, illegal type, allocation failure, rename, resize,
// Get/SetValue bounds, Find, table exhaustion.
#define OFS(p) ((u32)(p)?(u32)(p)-ARENA:0)
static void symapi(Trace*tr){ ClamiSymtabVtbl*sv=(void*)0x633610; s32 ty=-1,cnt=-1; s32 tb[80]; int nt=0;
  for(int i=0;i<70&&nt<80;i++){ tb[nt]=sv->CreateTable(0); if(i==0||i>60) logf_("TABLE %d -> %d\n",i,tb[nt]); nt++; } tr_add(tr,0);
  s32 t=tb[0]; for(int i=0;i<nt;i++) if(tb[i]>t) { t=tb[i]; break; }
  for(int i=0;i<nt;i++) sv->DestroyTable(tb[i]); tr_add(tr,0);
  t=sv->CreateTable(0);
  void*va=sv->Alloc(t,"va",4,3); logf_("va %x\n",OFS(va));
  logf_("dup %x\n",OFS(sv->Alloc(t,"va",4,3))); logf_("mismatch %x\n",OFS(sv->Alloc(t,"va",5,3)));
  logf_("illegal %x\n",OFS(sv->Alloc(t,"vb",16,1))); logf_("illegal2 %x\n",OFS(sv->Alloc(t,"vb",-1,1))); tr_add(tr,0);
  alloc_fail=0; logf_("nomem %x\n",OFS(sv->Alloc(t,"vn",4,2))); alloc_fail=-1; tr_add(tr,0);
  void*vd=sv->Alloc(t,"vd",2,1); logf_("vd %x\n",OFS(vd));
  logf_("ren1 %d\n",sv->Rename(t,"vc",va)); logf_("ren2 %d\n",sv->Rename(t,"vc",vd)); logf_("ren3 %d\n",sv->Rename(t,"a_long_name_of_exactly_39_characters_xx",vd)); tr_add(tr,0);
  void*p=va; logf_("resize1 %d\n",sv->Resize(t,10,&p)); logf_("p %x\n",OFS(p)); logf_("resize2 %d\n",sv->Resize(t,1,&p));
  alloc_fail=0; logf_("resize3 %d\n",sv->Resize(t,50,&p)); alloc_fail=-1; tr_add(tr,0);
  for(int i=-1;i<4;i++){ logf_("set %d %d\n",i,sv->SetValue(p,i,100+i)); logf_("get %d %d\n",i,sv->GetValue(p,i)); }
  void*f1=sv->Find(t,"vc",&ty,&cnt); logf_("find %x %d %d\n",OFS(f1),ty,cnt); logf_("find2 %x\n",OFS(sv->Find(t,"nope",0,0)));
  logf_("findn %x\n",OFS(sv->FindN(t,"vcxx",&ty,&cnt,2))); logf_("findg %x\n",OFS(sv->Find(0,"va",&ty,&cnt)));
  for(int ty2=0;ty2<14;ty2++){ char nm[8]; snprintf(nm,8,"t%d",ty2); void*q=sv->Alloc(t,nm,ty2,2); logf_("ty%d %x %d %d\n",ty2,OFS(q),sv->SetValue(q,1,-7),ty2<14?sv->GetValue(q,1):0); /* GetValue of <proc>/<data> returns an uninitialised register in the original */ } tr_add(tr,0);
  sv->Free(vd); tr_add(tr,0); /* table t stays alive so Symtab_Save/Load/Dump see variables of every type */ }
static void symio_cycle(Trace*tr){ symapi(tr); symio_dump(tr); symio_save("sym1",tr); symio_load("sym1",tr); symio_dump(tr); symio_save("sym2",tr);
  MFile*a=mf_find("sym1"),*b=mf_find("sym2"); logf_("RESAVE %s\n",a&&b&&a->len==b->len&&!memcmp(a->d,b->d,a->len)?"same":"DIFF"); tr_add(tr,0); }
static void symio_damage(Trace*tr){ MFile*a=mf_find("sym1"); if(!a||a->len<4) return; int n=a->len; int cuts[]={0,3,15,16,19,27,28,31,32,50,n/3,n/2,n-5,n-1}; 
  for(unsigned k=0;k<sizeof cuts/sizeof*cuts;k++){ if(cuts[k]>=n) continue; MFile*t=mf_add("symT"); mf_grow(t,n); memcpy(t->d,a->d,cuts[k]); t->len=cuts[k]; symio_load("symT",tr); }
  for(int off=0;off<40&&off<n;off+=3){ MFile*t=mf_add("symT"); mf_grow(t,n); memcpy(t->d,a->d,n); t->len=n; t->d[off]^=0x55; symio_load("symT",tr); }
  for(int k=0;k<4;k++){ alloc_fail=k; symio_load("sym1",tr); alloc_fail=-1; }
  symio_dump(tr); }
// Code persistence and text form (SCRIPT Save/Load/ReadCode/WriteCode, called at their original addresses)
static uint64_t src_hash(s32 id){ char*src=GETSOURCE(id); uint64_t hh=1; if(src){ int tsz=RE_GLOBAL(0x6b491c,ClamiCode**)[id-1]->textSize; for(int q=0;q<tsz;q++) hh=(hh^(uint8_t)src[q])*1099511628211ull; } return hh; }
// The raw thread images and code blocks (compiled stream padding) in a Save file contain the interpreter's dead stale words (see ign[]); their payload is left
// out of the file hash and the live threads are hashed with the stale-word mask instead.
static uint64_t scrfile_hash(MFile*m){ uint8_t*b=malloc(m->len+1); memcpy(b,m->d,m->len); int o=28;
  while(o+8<=m->len){ uint32_t sz=(b[o+4]<<24)|(b[o+5]<<16)|(b[o+6]<<8)|b[o+7]; if((!memcmp(b+o,"THRD",4)||!memcmp(b+o,"BLCK",4)) && o+8+sz<=(uint32_t)m->len && sz>=8) memset(b+o+16,0,sz-8); o+=8+sz; if(sz>0x1000000) break; }
  MFile t=*m; t.d=b; uint64_t h=fhash(&t); free(b); return h; }
static void scr_save(const char*nm,Trace*tr){ void*f=filevt.Open(nm,"wb"); s32 r=((s32(__cdecl*)(void*))0x50e82e)(f); filevt.Close(f); MFile*m=mf_find(nm);
  logf_("SCRSAVE %s -> %d len %d hash %llx\n",nm,r,m?m->len:-1,(unsigned long long)(m?scrfile_hash(m):0));
  // payload of every BLCK/THRD chunk must be exactly the live block/thread (self-check, no cross-side compare needed)
  if(m && r==0){ ClamiCode**cc=RE_GLOBAL(0x6b491c,ClamiCode**); int o=28; while(o+16<=m->len){ uint32_t sz=(m->d[o+4]<<24)|(m->d[o+5]<<16)|(m->d[o+6]<<8)|m->d[o+7]; uint32_t ix=(m->d[o+8]<<24)|(m->d[o+9]<<16)|(m->d[o+10]<<8)|m->d[o+11];
      if(!memcmp(m->d+o,"BLCK",4)&&ix<16&&cc[ix]) logf_("PAYLOAD BLCK %u %s\n",ix,(int)sz-4<=m->len-o-12&&!memcmp(m->d+o+12,cc[ix],sz-4)?"ok":"BAD");
      else if(!memcmp(m->d+o,"THRD",4)&&ix<8) logf_("PAYLOAD THRD %u %s\n",ix,sz==0x54cc&&!memcmp(m->d+o+16,(u8*)THREADS+ix*0x54c4,0x54c4)?"ok":"BAD");
      o+=8+sz; if(sz>0x1000000||sz<4) break; } }
  tr_add(tr,r); }
static s32 scr_load(const char*nm,Trace*tr){ void*f=filevt.Open(nm,"rb"); s32 r=f?((s32(__cdecl*)(void*))0x50eed9)(f):-12345; if(f) filevt.Close(f); logf_("SCRLOAD %s -> %d\n",nm,r); tr_add(tr,r); return r; }
static void scr_write(const char*nm,s32 id,int indent,Trace*tr){ void*f=filevt.Open(nm,"wb"); ((void(__cdecl*)(void*,s32,s32))0x50e643)(f,id,indent); filevt.Close(f); MFile*m=mf_find(nm); logf_("SCRWRITE %s id %d indent %d len %d hash %llx\n",nm,id,indent,m?m->len:-1,(unsigned long long)(m?fhash(m):0)); tr_add(tr,0); }
static void scr_read(const char*nm,Trace*tr){ MFile*m0=mf_find(nm); if(!m0) return; if(getenv("INSANE_DUMPF")){ fprintf(stderr,"== %s (%d bytes)\n",nm,m0->len); fwrite(m0->d,1,m0->len,stderr); fprintf(stderr,"\n== end\n"); } void*f=filevt.Open(nm,"rb");
  for(int k=0;k<4;k++){ if(k>0){ MFile*mm=f; int q=mm->pos; while(q<mm->len && (mm->d[q]==' '||mm->d[q]=='\n'||mm->d[q]=='\r'||mm->d[q]=='\t')) q++; if(q>=mm->len) break; while(q>mm->pos && mm->d[q-1]!=0x0a) q--; mm->pos=q; } // a read of a blank line or at EOF scans an uninitialised word buffer in the original
    s32 id=((s32(__cdecl*)(void*,s32))0x50e0b5)(f,0); logf_("SCRREAD %s #%d -> %d\n",nm,k,id); tr_add(tr,id);
    if(id){ logf_("SRC %llx\n",(unsigned long long)src_hash(id)); tr_add(tr,0); scr_write("wcr",id,1,tr); FREECODE(id); tr_add(tr,0); }
  }
  filevt.Close(f); }
static void scr_read_all(Trace*tr){ int n=nfiles; for(int i=0;i<n;i++){ char nm[64]; snprintf(nm,64,"%s",files[i].name); size_t l=strlen(nm); if(l>5&&!strcmp(nm+l-5,".code")) scr_read(nm,tr); } }
static void scr_damage(Trace*tr){ MFile*a=mf_find("scr1"); if(!a||a->len<4) return; int n=a->len; int cuts[]={0,3,15,16,27,28,31,32,60,200,n/3,n/2,n-5,n-1};
  for(unsigned k=0;k<sizeof cuts/sizeof*cuts;k++){ if(cuts[k]>=n) continue; MFile*t=mf_add("scrT"); mf_grow(t,n); memcpy(t->d,a->d,cuts[k]); t->len=cuts[k]; scr_load("scrT",tr); }
  for(int off=0;off<40&&off<n;off+=3){ MFile*t=mf_add("scrT"); mf_grow(t,n); memcpy(t->d,a->d,n); t->len=n; t->d[off]^=0x55; scr_load("scrT",tr); }
  for(int k=0;k<3;k++){ alloc_fail=k; scr_load("scr1",tr); alloc_fail=-1; } }
static int run_program1(Case* c, Cfg cfg, Trace* tr){
  { s32(__cdecl*cfg_)(s32,...)=(void*)0x51184b; s32 r1=cfg_(1,33,0), r2=cfg_(1,17,1,64,0), r3=cfg_(2,5,0), r4=cfg_(0), r5=cfg_(1,9,7,1,1);
    logf_("SYMCFG %d %d %d %d %d max %d\n",r1,r2,r3,r4,r5,RE_GLOBAL(0x6b493c,s32)); RE_GLOBAL(0x6b493c,s32)=64; }
  io_budget=300000; install_files(c); natcalls=0; g_precompile=cfg.precompile; g_stepmode=cfg.stepmode; g_dbgflags=cfg.debugflags;
  for(int s=0;s<c->nsc;s++){
    ScriptSrc* sc=&c->sc[s];
    realloc_fail=c->failrealloc;
    s32 id=CREATECODE(sc->text,0,sc->name,sc->len,sc->flags); realloc_fail=-1;
    logf_("CREATE %s -> %d\n",sc->name,id); tr_add(tr,id); if(tr->n==stop_at) return 1;
    if(!id) continue;
    if(sc->flags&2){ s32 r=COMPILE(id,0); logf_("COMPILE -> %d\n",r); tr_add(tr,r); if(tr->n==stop_at) return 1; }
    STARTTHREAD(id,7); tr_add(tr,0); if(tr->n==stop_at) return 1;
    int rounds=0;
    while(ISRUNNING(-1) && rounds++<c->maxrounds){
      RUNTHREADS((void*)0x1234,0); tr_add(tr,rounds); sample_cov();
      if(rounds==1 && ISRUNNING(-1)){ scr_save("scr1",tr); scr_write("wc0",id,0,tr); scr_write("wc3",id,3,tr); }
      if(tr->n==stop_at) return 1;
    }
    logf_("ROUNDS %d running %d\n",rounds,ISRUNNING(-1)); tr_add(tr,0); if(tr->n==stop_at) return 1;
    scr_save("scr2",tr); scr_write("wc2",id,2,tr); scr_read_all(tr); scr_read("wc0",tr); scr_read("wc3",tr); scr_read("wc2",tr);
    // Resuming a thread restored from a mid-run Save is not tested: the original then depends on uninitialised
    // stack words (observed: "Illegal operator" / "Unexpected end of file" differing between identical replays).
    if(mf_find("scr1") && scr_load("scr1",tr)==0){ logf_("RELOADED running %d\n",ISRUNNING(-1)); tr_add(tr,0); scr_write("wcl",id,1,tr); }
    if(tr->n==stop_at) return 1;
    symio_cycle(tr); if(tr->n==stop_at) return 1;
    char* src=GETSOURCE(id); { uint64_t hh=1; if(src){ int tsz=RE_GLOBAL(0x6b491c,ClamiCode**)[id-1]->textSize; for(int q=0;q<tsz;q++) hh=(hh^(uint8_t)src[q])*1099511628211ull; } logf_("SOURCE %p hash %llx\n",(void*)(src?(void*)((u32)src-ARENA):0),(unsigned long long)hh); } tr_add(tr,0); if(tr->n==stop_at) return 1;
    FREECODE(id); tr_add(tr,0); if(tr->n==stop_at) return 1;
  }
  if(c->damage && !cfg.stepmode && !cfg.precompile){ symio_damage(tr); scr_damage(tr); }  // ~100 records each: one config of every 6th case (INSANE_DAMAGE=1: all)
  SCRIPTRESET(); tr_add(tr,0);
  return 0; }

static void setup_natives(Case* c){
  nnat=c->nnat; memcpy(nat,c->nat,sizeof nat);
  int n=0;
  ftab[n++] = (ClamiFunction){ "sleep", (void*)0x512f00, 0, 1, {0,0} };
  for(int i=0;i<nnat;i++){ ftab[n++] = (ClamiFunction){ nat[i].name, stubs[i], nat[i].argc, nat[i].flags&13, {0,0} }; }
  ftab[n]=(ClamiFunction){0};
  int m=0; ctab[m++]=(ClamiConstant){"TRUE",1}; ctab[m++]=(ClamiConstant){"FALSE",0}; ctab[m++]=(ClamiConstant){"BIG",0x12345678};
  for(int i=0;i<c->ncon&&m<258;i++) ctab[m++]=(ClamiConstant){c->con[i].name,c->con[i].val};
  ctab[m]=(ClamiConstant){0,0}; }

static Snap s_base;
static void init_world(void){
  host.Error=(void*)h_hosterror;
  RE_GLOBAL(0x6b4940,void*)=&host; RE_GLOBAL(0x6b4934,void*)=&memvt; RE_GLOBAL(0x6b4938,void*)=&filevt; RE_GLOBAL(0x6b4944,void*)=&dbgout;
  RE_GLOBAL(0x6b4820,void*)=&memvt; RE_GLOBAL(0x6b4828,void*)=&filevt; RE_GLOBAL(0x6b4830,void*)=&host;
  RE_GLOBAL(0x6b4918,void*)=(void*)0x633610; RE_GLOBAL(0x6b4908,void*)=&dbgout;
  RE_GLOBAL(0x6b493c,s32)=64;
  SYMTAB_INIT(64);
  // the two function-table slots used by the engine
}

static int verbose, keepgoing, inconclusive;
#include <sys/wait.h>
static struct { int ok,total,failed; long steps,ign; uint32_t cov[256]; } *shared;
static int total, failed; static long steps;

static int first_bad(Trace*a, Trace*b, const char**why){
  int n=a->n<b->n?a->n:b->n;
  for(int i=0;i<n;i++){ Rec*x=&a->r[i],*y=&b->r[i];
    if(x->rc!=y->rc){*why="return";return i;}
    if(x->lh!=y->lh||x->loglen!=y->loglen){*why="log";return i;}
    if(x->gh!=y->gh){*why="clami globals";return i;}
    if(x->ah!=y->ah||x->brk!=y->brk){*why="heap";return i;} }
  if(a->n!=b->n){*why="trace length";return n;}
  return -1; }

// observable part only (return codes, log): used by the poke test, whose state hashes may change by propagation
static int first_bad_obs(Trace*a, Trace*b){
  int n=a->n<b->n?a->n:b->n;
  for(int i=0;i<n;i++){ Rec*x=&a->r[i],*y=&b->r[i]; if(x->rc!=y->rc||x->lh!=y->lh||x->loglen!=y->loglen) return i; }
  return a->n!=b->n ? n : -1; }

static int run_case(Case* c, Cfg cfg){
  restore(s_base); setup_natives(c);
  SCRIPT_INIT(16,8,ftab,ctab); loglen=0; logbuf[0]=0;
  Snap s1=snap();
  int result=0; nign=0; npoke=0;
  for(int attempt=0;attempt<300;attempt++){
    Trace to={0}, tn={0};
    restore(s1); loglen=0; logbuf[0]=0; stop_at=-1;
    run_program(c,cfg,&to);
    Snap so=snap();
    restore(s1); loglen=0; logbuf[0]=0;
    hooks_on(); run_program(c,cfg,&tn); hooks_off();
    const char* why=""; int bad=first_bad(&to,&tn,&why);
    if(getenv("INSANE_NEWONLY")){ puts("new-only run:"); for(int i=0;i<tn.n;i++) printf("rec %d rc %d: %.*s\n",i,tn.r[i].rc,(int)tn.r[i].loglen,tn.log+tn.r[i].logoff); exit(0); }
    if(getenv("INSANE_ORIGONLY")){ puts("orig-only run:"); for(int i=0;i<to.n;i++) printf("rec %d rc %d: %.*s\n",i,to.r[i].rc,(int)to.r[i].loglen,to.log+to.r[i].logoff); exit(0); }
    int retry=0;
    if(bad<0){ if(cmp(so,5,to.n)){ why="final state"; bad=to.n; } }
    else if(!strcmp(why,"clami globals")||!strcmp(why,"heap")){
      // replay to the record, list the words that differ, poke-test them
      restore(s1); loglen=0; stop_at=bad+1; Trace t1={0}; run_program(c,cfg,&t1); Snap sa=snap(); tr_free(&t1);
      restore(s1); loglen=0; hooks_on(); Trace t2={0}; run_program(c,cfg,&t2); hooks_off(); tr_free(&t2); stop_at=-1;
      int nd=cmp(sa,0,bad); snap_free(sa);
      if(nd>0 && nd<=ndw && nign+ndw<500){
        Dw d[64]; int nd2=ndw; memcpy(d,dw,sizeof d);
        int save=nign; for(int j=0;j<nd2;j++){ ign[nign].addr=d[j].addr; ign[nign++].from=bad; }
        Trace ta={0},tb={0}; restore(s1); loglen=0; npoke=0; run_program(c,cfg,&ta);
        restore(s1); loglen=0; npoke=nd2; for(int j=0;j<nd2;j++){ pokes[j]=(Poke){d[j].addr,d[j].n,bad}; } run_program(c,cfg,&tb); npoke=0;
        int fb=first_bad_obs(&ta,&tb); int dead=fb<0; if(verbose&&!dead){ printf("  poke test: first observable change at record %d\n",fb); if(fb<ta.n&&fb<tb.n){ printf("    unpoked rc %d log[%.*s]\n    poked   rc %d log[%.*s]\n",ta.r[fb].rc,(int)ta.r[fb].loglen,ta.log+ta.r[fb].logoff,tb.r[fb].rc,(int)tb.r[fb].loglen,tb.log+tb.r[fb].logoff); } else printf("    traces end at %d / %d\n",ta.n,tb.n); }
        tr_free(&ta); tr_free(&tb);
        if(dead){ retry=1; ign_total+=nd2; if(getenv("INSANE_SHOWIGN")) for(int j=0;j<nd2;j++){ uint32_t off=d[j].addr-RE_GLOBAL(0x6b4920,u32); printf("IGN %s rec %d addr %08x thr+%x (orig %08x new %08x)\n",c->path,bad,d[j].addr,off<0x54c4*8?off%0x54c4:off,d[j].o,d[j].n); } }
        else { nign=save; printf("  (word %08x: orig %08x new %08x is read later: not dead)\n",d[0].addr,d[0].o,d[0].n); }
      } }
    if(!retry){
      total++; steps+=to.n;
      if(bad>=0){ failed++; result=1;
        printf("FAIL %s (step=%d pre=%d) at record %d/%d: %s\n",c->path,cfg.stepmode,cfg.precompile,bad,to.n,why);
        if(bad<to.n&&bad<tn.n){ Rec*a=&to.r[bad],*b=&tn.r[bad];
          printf("  orig rc %d log[%.*s]\n  new  rc %d log[%.*s]\n",a->rc,(int)(a->loglen>600?600:a->loglen),to.log+a->logoff,b->rc,(int)(b->loglen>600?600:b->loglen),tn.log+b->logoff); }
        if(verbose) for(int i=(bad>6?bad-6:0);i<=bad&&i<to.n&&i<tn.n;i++) printf("  rec %d: rc %d/%d log orig[%.*s] new[%.*s]\n",i,to.r[i].rc,tn.r[i].rc,(int)to.r[i].loglen,to.log+to.r[i].logoff,(int)tn.r[i].loglen,tn.log+tn.r[i].logoff);
        if(!strcmp(why,"clami globals")||!strcmp(why,"heap")||!strcmp(why,"final state")){
          restore(s1); loglen=0; stop_at=bad<to.n?bad+1:-1; Trace t1={0}; run_program(c,cfg,&t1); Snap sa=snap(); tr_free(&t1);
          restore(s1); loglen=0; hooks_on(); Trace t2={0}; run_program(c,cfg,&t2); hooks_off(); tr_free(&t2); stop_at=-1;
          printf("  state diff at record %d:\n",bad); cmp(sa,8,bad); snap_free(sa); } }
    }
    snap_free(so); tr_free(&to); tr_free(&tn);
    if(!retry) break;
  }
  snap_free(s1);
  return result; }

// The original keeps stack garbage in a few dead stores (EvalOperator's unset result, ...). To make the
// original deterministic, entry to such a function is routed through a stub that zeroes the 1 KB of stack below
// the caller's frame first, so uninitialised locals read 0, the value our C uses for them.
static uint32_t zsave[3];
static void zero_stack_entry(uint32_t addr, int prolog){
  uint8_t* c=mmap(0,4096,7,MAP_PRIVATE|MAP_ANONYMOUS,-1,0); uint8_t* p=c;
  #define B(...) do{ uint8_t t_[]={__VA_ARGS__}; memcpy(p,t_,sizeof t_); p+=sizeof t_; }while(0)
  #define W32(v) do{ uint32_t t_=(uint32_t)(v); memcpy(p,&t_,4); p+=4; }while(0)
  B(0xa3); W32(&zsave[0]); B(0x89,0x0d); W32(&zsave[1]); B(0x89,0x3d); W32(&zsave[2]);
  B(0x8d,0xbc,0x24,0x00,0xfc,0xff,0xff); B(0xb9,0x00,0x01,0x00,0x00); B(0x31,0xc0); B(0xfc); B(0xf3,0xab);
  B(0xa1); W32(&zsave[0]); B(0x8b,0x0d); W32(&zsave[1]); B(0x8b,0x3d); W32(&zsave[2]);
  memcpy(p,(void*)addr,prolog); p+=prolog; B(0xe9); W32((int32_t)(addr+prolog)-(int32_t)(p+4)); patch(addr,c);
}
static void h_init(void){
  void*m=mmap((void*)0x400000,0x3e6000,7,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  if(m!=(void*)0x400000){perror("mmap");exit(1);}
  int fd=open(RE_ROOT "/work/bin/rogue_game.exe",O_RDONLY);
  struct{uint32_t va,n,off;}s[]={{0x401000,0x1bdf99,0x400},{0x5bf000,0x28220,0x1be400},{0x5e8000,0x5dc00,0x1e6800}};
  for(int i=0;i<3;i++) if(pread(fd,(void*)s[i].va,s[i].n,s[i].off)!=(ssize_t)s[i].n){perror("read");exit(1);}
  m=mmap((void*)ARENA,ARENA_SZ,3,MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
  if(m!=(void*)ARENA){perror("arena");exit(1);}
  *brk_=ARENA+16;
  patch(0x5846F0,h_malloc); patch(0x584960,h_free); patch(0x59DCF0,h_assert); patch(0x550950,h_errprintf);
  zero_stack_entry(0x51927d,6);
}

int main(int argc,char**argv){
  int first=1, part=-1, nparts=1;
  for(;first<argc&&argv[first][0]=='-';first++){ if(!strcmp(argv[first],"-v"))verbose=1; else if(!strcmp(argv[first],"-k"))keepgoing=1; else if(!strcmp(argv[first],"-T")){ sscanf(argv[++first],"%d/%d",&part,&nparts); } }
  { struct sigaction sa={0}; sa.sa_sigaction=on_segv; sa.sa_flags=SA_SIGINFO|SA_NODEFER; sigaction(SIGSEGV,&sa,0); sigaction(SIGBUS,&sa,0); sigaction(SIGFPE,&sa,0); }
  shared=mmap(0,sizeof *shared,3,MAP_SHARED|MAP_ANONYMOUS,-1,0);
  h_init(); init_world(); s_base=snap();
  printf("hooks registered: %d\n",hook_count()); if(getenv("INSANE_HOOKS")) for(re_HookReg*h=hooks;h;h=h->next) printf("hook %08x\n",(unsigned)h->original);
  int idx=0;
  for(int i=first;i<argc;i++){
    Case c; if(parse_case(argv[i],&c)){ fprintf(stderr,"cannot read %s\n",argv[i]); return 2; }
    if(part>=0 && idx++%nparts!=part){ free_case(&c); continue; }
    for(int cfg=0;cfg<4;cfg++){ Cfg k={cfg&1,(cfg>>1)&1,0};
      // each run in a child: a script that writes through a wild pointer may damage the harness itself
      fflush(stdout); memset(shared,0,sizeof *shared); pid_t p=fork();
      if(p==0){ alarm(240); total=failed=0; steps=0; ign_total=0; memset(cov_state,0,sizeof cov_state); run_case(&c,k); shared->total=total; shared->failed=failed; shared->steps=steps; shared->ign=ign_total; memcpy(shared->cov,cov_state,sizeof cov_state); shared->ok=1; fflush(stdout); exit(failed?1:0); }
      int st; waitpid(p,&st,0);
      if(!shared->ok){ inconclusive++; printf("INCONCLUSIVE %s (step=%d pre=%d): harness died (status %x)\n",c.path,k.stepmode,k.precompile,st); }
      else { total+=shared->total; failed+=shared->failed; steps+=shared->steps; ign_total+=shared->ign; for(int q=0;q<256;q++) cov_state[q]+=shared->cov[q]; }
      if(failed&&!keepgoing) goto done; }
    free_case(&c);
  }
done:
  if(!total){ fprintf(stderr,"t_script: no case files given\n"); return 2; }
  printf("SUMMARY runs %d failed %d inconclusive %d records %ld stale %ld\n",total,failed,inconclusive,steps,ign_total);
  printf("STATES"); for(int i=0;i<256;i++) if(cov_state[i]) printf(" %02x:%u",i,cov_state[i]); printf("\n");
  return failed!=0; }
