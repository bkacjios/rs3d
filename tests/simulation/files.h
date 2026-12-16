// Resource and CRT stubs shared by t_sky and t_l3d: gsys_* file calls read work/extracted,
// sprintf and rand are local, allocations and frees are logged into H. Include after h.h.
#include <stdarg.h>
#define DATADIR RE_ROOT "/work/extracted/DATA_OUT/files/data/"
static uint32_t H; static void mix(const void*p,int n){ const uint8_t*b=p; while(n--)H=(H^*b++)*16777619u; }
static void mixs(const char*s){ if(s)mix(s,strlen(s)+1); else mix("\1",1); }
static void mix32(uint32_t v){ mix(&v,4); }
static int __cdecl h_sprintf(char*b,const char*f,...){va_list a;va_start(a,f);int r=vsprintf(b,f,a);va_end(a);return r;}
static char h_cur[512]; static long h_opened;
static FILE* h_open(const char*n){ char p[900]; snprintf(p,900,DATADIR "%s",n); return fopen(p,"rb"); }
static uint32_t __stdcall h_exists(int g,char*n){ FILE*f=h_open(n); if(f){fclose(f);return 1;} return 0; }
static uint32_t __stdcall h_size(int g,char*n){ FILE*f=h_open(n); if(!f){printf("no file %s\n",n);exit(1);} fseek(f,0,2); uint32_t r=ftell(f); fclose(f); return r; }
static uint32_t __stdcall h_len(int g,char*n){ return h_size(g,n)+0x40; }
static int __stdcall h_load(uint32_t t,uint16_t*a,int g,char*n,uint16_t fl){ snprintf(h_cur,512,"%s",n); mixs(n); h_opened++; return 7; }
static uint8_t __stdcall h_get(uint32_t t,uint16_t*a,int s,uint32_t o,uint32_t l,void*d){ FILE*f=h_open(h_cur); memset(d,0,l); if(f){ fread(d,1,l,f); fclose(f);} return 0; }
static uint8_t __stdcall h_unload(uint32_t t,int s){ return 1; }
static void __stdcall h_freelog(void*p){ mix32(0xf4ee); mix32((uint32_t)p); }
static uint32_t h_rs; static int __cdecl h_rand(void){ h_rs=h_rs*0x343fd+0x269ec3; return (h_rs>>16)&0x7fff; }
static uint32_t matn; static uint32_t __fastcall h_mat(void*m,void*t,uint32_t r){ return (matn++*37+5)&0x7ff; }
// Fills the free part of the arena with garbage, so that a field the original leaves unset matters.
static void h_garbage(void){ uint32_t s=12345; for(uint32_t*p=(uint32_t*)(ARENA+4096);(uint32_t)p<ARENA+ARENA_SZ;p++){ s=s*1664525u+1013904223u; *p=s; } *brk_=ARENA+4096; }
static void h_files(void){ patch(0x59e470,h_sprintf); patch(0x59dcb0,h_rand); patch(0x587390,h_exists); patch(0x5873f0,h_len); patch(0x587480,h_size);
  patch(0x586e60,h_load); patch(0x587500,h_get); patch(0x5872d0,h_unload); patch(0x584960,h_freelog); patch(0x5698b0,h_mat); }
