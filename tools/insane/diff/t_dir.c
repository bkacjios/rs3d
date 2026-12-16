// Differential test of the directory.c functions that were missed as library code: Directory_GetCwd (520df7), ParentDir
// (520e7d), MakePath (520f09), ListDrives (5210a1), Dos_Open/Close/GetFileTime (521148, 52117f, 52118e) and the gzio
// accessor Gz_GetStdioFile (5211d0). Every function is called at its ORIGINAL address (hooks off = original code, hooks on
// = our C). The CRT _getcwd/_getdrive/_chdrive (5a4600, 5a3260, 5a32c0) and the Win32 imports (patched into the EXE's import
// slots, and what our C links against) are stdcall/cdecl stubs that log their arguments and return canned values.
// Compared: return values, the whole heap and the globals, and the hash of every stub call.
// Run: tools/insane/diff/runh.sh t_dir [cases] [class]
#include "h.h"
#include "Libs/insane/source/FILE/file.h"
#include "Libs/insane/source/FILE/directory.c"
#include "Libs/zlib/gzio_file.c"

static uint64_t acc;
static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; }
static void mixs(const char*s){ mix(s?strlen(s):0xffff); if(s) for(;*s;s++) mix((u8)*s); }

// ---- canned state for the stubs
static const char* cwdText; static int cwdFail, curDrive; static int driveType[26]; static HANDLE openRet; static BOOL ftRet; static FILETIME ftW;
static char* __cdecl s_getcwd(char*buf,int max){ mix(11); mix((u32)buf); mix(max); if(cwdFail) return 0; strcpy(buf,cwdText); return buf; }
static int __cdecl s_getdrive(void){ mix(12); return curDrive; }
static int __cdecl s_chdrive(int d){ mix(13); mix(d); if(d>=1&&d<=26) curDrive=d; return 0; }
UINT WINAPI GetDriveTypeA(LPCSTR r){ mix(14); mixs(r); return driveType[(r[0]-'A')%26]; }
HANDLE WINAPI CreateFileA(LPCSTR p,DWORD a,DWORD s,void*sec,DWORD d,DWORD f,HANDLE t){ mix(15); mixs(p); mix(a); mix(s); mix((u32)sec); mix(d); mix(f); mix((u32)t); return openRet; }
BOOL WINAPI CloseHandle(HANDLE h){ mix(16); mix((u32)h); return 1; }
BOOL WINAPI GetFileTime(HANDLE h,FILETIME*c,FILETIME*a,FILETIME*w){ mix(17); mix((u32)h); mix(c!=a); mix(a!=w); mix(c!=w); *w=ftW; c->dwLowDateTime=a->dwLowDateTime=0x1234; return ftRet; }
BOOL WINAPI FileTimeToDosDateTime(const FILETIME*f,WORD*d,WORD*t){ mix(18); mix(f->dwLowDateTime); mix(f->dwHighDateTime); mix((u32)d); mix((u32)t); *d=(WORD)(f->dwLowDateTime>>3); *t=(WORD)(f->dwHighDateTime^0x55aa); return 1; }
HANDLE WINAPI FindFirstFileA(LPCSTR p,WIN32_FIND_DATAA*d){ return INVALID_HANDLE_VALUE; }
BOOL WINAPI FindNextFileA(HANDLE h,WIN32_FIND_DATAA*d){ return 0; }

static void setcwd(const char*s,int dr){ cwdText=s; cwdFail=0; curDrive=dr; }
static const char* cwds[]={"C:\\GAME","C:\\","D:\\a\\b\\","\\","","X:/foo","E:\\x:","C:\\dir/","Z:","relative","A:\\a\\b\\c\\d"};
static const char* tokens[]={"..",".","dir","a","bb","x.y","...","",".a","\\",":"};

static char* mkpath(int maxn){ char b[300]; int n=0; static const char* pre[]={"","","C:","d:","z:","1:","x","\\","\\\\","\\a","c:\\","C:\\a\\b\\","a:","A:","Z:"};
  n+=sprintf(b,"%s",pre[rnd()%15]); int k=rnd()%(maxn+1);
  for(int i=0;i<k;i++){ n+=sprintf(b+n,"%s",tokens[rnd()%11]); if(rnd()%5) n+=sprintf(b+n,"\\"); }
  if(rnd()%4==0&&n>0&&b[n-1]=='\\') b[--n]=0;
  char*p=h_malloc(n+16,0); memcpy(p,b,n+1); for(int i=n+1;i<n+16;i++) p[i]=rnd(); return p; }
static char* mkbuf(int n){ char*p=h_malloc(n,0); for(int i=0;i<n;i++) p[i]=rnd(); return p; }

static s32 (__cdecl*const A_GetCwd)(char*,s32)=(void*)0x520df7;
static s32 (__cdecl*const A_Parent)(char*,const char*)=(void*)0x520e7d;
static s32 (__cdecl*const A_Make)(char*,const char*,const char*,s32)=(void*)0x520f09;
static s32 (__cdecl*const A_Drives)(char(*)[30],s32)=(void*)0x5210a1;
static s32 (__cdecl*const A_Open)(const char*,u32,void**)=(void*)0x521148;
static void (__cdecl*const A_Close)(void*)=(void*)0x52117f;
static s32 (__cdecl*const A_Time)(void*,u16*,u16*)=(void*)0x52118e;
static void* (__cdecl*const A_Gz)(void*)=(void*)0x5211d0;

typedef struct Class { const char*name; void (*call)(s32*res); } Class;
static void c_getcwd(s32*res){ setcwd(cwds[rnd()%11],1+rnd()%26); cwdFail=rnd()%6==0; int max=rnd()%4==0?rnd()%12:100; char*b=mkbuf(128); *res=A_GetCwd(b,max); for(int i=0;i<128;i++) mix((u8)b[i]); }
static void c_parent(s32*res){ char*p=mkpath(6); char*o=mkbuf(300); if(rnd()%3==0) o=p; *res=A_Parent(o,p); for(int i=0;i<24;i++) mix((u8)o[i]); mixs(o); }
static void c_make(s32*res){ setcwd(cwds[rnd()%11],1+rnd()%26); cwdFail=rnd()%10==0; char*base=mkpath(5),*rel=mkpath(7); char*out=mkbuf(512); if(rnd()%3==0){ out=h_malloc(512,0); strcpy(out,base); base=out; }
  int size=rnd()%8==0?rnd()%10:200; *res=A_Make(out,base,rel,size); for(int i=0;i<80;i++) mix((u8)out[i]); mix(curDrive); }
static void c_drives(s32*res){ for(int i=0;i<26;i++) driveType[i]=rnd()%3==0?rnd()%7:(rnd()%2?3:1+rnd()%2); int max=rnd()%5==0?rnd()%30:26+rnd()%5; if(rnd()%8==0) for(int i=0;i<26;i++) driveType[i]=1;
  char(*o)[30]=(void*)mkbuf(30*30); *res=A_Drives(o,max); for(int i=0;i<30*30;i++) mix(((u8*)o)[i]); }
static void c_dos(s32*res){ int k=rnd()%6; static const HANDLE hs[]={0,(HANDLE)-1,(HANDLE)0x1234,(HANDLE)0x80000};
  openRet=hs[rnd()%4]; ftRet=rnd()%3?1:0; ftW.dwLowDateTime=rnd()*2654435761u; ftW.dwHighDateTime=rnd();
  char*name=mkpath(4); void**h=h_malloc(16,0); h[0]=(void*)0xdeadbeef; u16*d=h_malloc(16,0); d[0]=d[1]=d[2]=d[3]=0x7777;
  if(k<2){ *res=A_Open(name,rnd(),h); mix((u32)h[0]); }
  else if(k<3){ A_Close((void*)(u32)rnd()); *res=0; }
  else if(k<5){ *res=A_Time((void*)(u32)rnd(),d,d+1); for(int i=0;i<4;i++) mix(d[i]); }
  else { u8*gz=mkbuf(0x80); *res=(s32)A_Gz(gz)==*(s32*)(gz+0x40); mix(*(u32*)(gz+0x40)); mix((u32)A_Gz(gz)-(u32)gz); }
}
static Class classes[]={{"getcwd",c_getcwd},{"parent",c_parent},{"makepath",c_make},{"drives",c_drives},{"dos",c_dos}};
#define NCLASS (int)(sizeof classes/sizeof*classes)
static void run(Class*cl,uint32_t seed){ rs=seed; acc=1; for(int i=0;i<3;i++){ s32 r=0; cl->call(&r); mix(r); } }

static int cmpq(Snap s){ int bad=0; for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?s.a:s.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t base=r?ARENA:GLO,cnt=r?(*brk_-ARENA+64)/4:(GHI-GLO)/4; for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]){ if(bad++<3) printf("  diff %08x: orig %08x new %08x\n",base+i*4,x[i],y[i]); } } return bad; }
int main(int c,char**v){ setvbuf(stdout,0,_IOLBF,0); h_init(); softassert=0; int cases=c>1?atoi(v[1]):100; const char*only=c>2?v[2]:0;
  patch(0x5a4600,s_getcwd); patch(0x5a3260,s_getdrive); patch(0x5a32c0,s_chdrive);
  *(void**)0x5bf09c=(void*)GetDriveTypeA; *(void**)0x5bf0b0=(void*)GetFileTime; *(void**)0x5bf0b8=(void*)CloseHandle; *(void**)0x5bf0bc=(void*)FileTimeToDosDateTime; *(void**)0x5bf20c=(void*)CreateFileA;
  Snap s0=snap(); int bad=0,tot=0;
  for(int k=0;k<NCLASS;k++){ if(only&&strcmp(only,classes[k].name)) continue; int kb=0;
    for(int sd=0;sd<cases;sd++){ uint32_t seed=sd*7919+k*131+3; setcw(0x27f);
      restore(s0); hooks_off(); run(&classes[k],seed); uint64_t a0=acc; Snap o=snap();
      restore(s0); hooks_on(); run(&classes[k],seed); uint64_t a1=acc; hooks_off();
      int d=cmpq(o); tot++;
      if(a0!=a1||d){ kb++; if(kb<=3) printf("BAD %s seed %u: trace %s, memory diffs %d\n",classes[k].name,seed,a0==a1?"equal":"DIFFERENT",d); }
      free(o.g); free(o.a); }
    printf("%s: %d bad of %d cases\n",classes[k].name,kb,cases); bad+=kb; }
  printf("hooks %d\ntotal %d cases, %d bad\n",nhk,tot,bad); return bad!=0; }
