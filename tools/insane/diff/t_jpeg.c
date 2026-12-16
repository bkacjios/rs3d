// Differential test of the INSANE JPEG reader readjpeg.c (536d90..537455, 11 functions). Every function is called at its
// ORIGINAL address (hooks off = original code, hooks on = our C). The libjpeg entry points in the EXE (CreateDecompress,
// read_header, start_decompress, read_scanlines, ...), the LecShare host, MEMORY.workspace, FILE.io, BITMAP.work,
// ImgAuto_CountChain/ChainName and Bitmap_Blit are tracing stubs patched over the original addresses (every call is hashed
// with its arguments; the libjpeg stubs fill the decoder struct and produce scan lines from a seed). The string and
// CRT functions run as the EXE's own code. Compared: return values, the whole heap and the globals, the call hash.
// Run: tools/insane/diff/runh.sh t_jpeg [cases] [class]
#include "h.h"
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/image/readjpeg.c"

static uint64_t acc;
static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; }
static void mixs(const char*s){ if(!s){ mix(0xffff); return; } mix(strlen(s)); for(;*s;s++) mix((u8)*s); }
static int failAlloc, failFile, failBmp, svcMissing;   // injected failures
static int nexcl;

// ---- libjpeg stubs (cdecl, called by address)
static void __cdecl j_setmem(void*m){ mix(31); mix((u32)m); }
static void __cdecl j_setfile(void*f){ mix(32); mix((u32)f); }
static void* __cdecl j_stderr(void*e){ mix(33); mix((u32)e); return (void*)0x6c52d0 /* returned as is */; }
static u8** __cdecl j_sarray(void*ci,s32 pool,u32 w,u32 n){ mix(34); mix((u32)ci); mix(pool); mix(w); mix(n); u8**r=h_malloc(8,0); u8*row=h_malloc(w+16,0); for(u32 i=0;i<w+16;i++) row[i]=rnd(); r[0]=row; return r; }
static JpegMemMgr* mgr;
static void __cdecl j_create(JpegDecompress*c,s32 ver,u32 size){ mix(35); mix((u32)c); mix(ver); mix(size); void*err=c->err; mix((u32)err);
  c->mem=mgr; c->image_width=1+rnd()%20; c->image_height=1+rnd()%12; static const int cs[]={1,2,3,3,3,4}; c->jpeg_color_space=cs[rnd()%6]; c->num_components=c->jpeg_color_space==1?1:c->jpeg_color_space==4?4:3; }
static void __cdecl j_src(JpegDecompress*c,void*f){ mix(36); mix((u32)c); mix((u32)f); }
static s32 __cdecl j_header(JpegDecompress*c,s32 req){ mix(37); mix((u32)c); mix(req); mix(c->image_width); mix(c->image_height); return 1; }
static s32 __cdecl j_start(JpegDecompress*c){ mix(38); mix((u32)c); c->output_width=c->image_width; c->output_height=c->image_height; c->output_components=c->jpeg_color_space==3?3:c->jpeg_color_space==1?1:c->num_components; c->output_scanline=0; return 1; }
static u32 __cdecl j_scan(JpegDecompress*c,u8**rows,u32 max){ mix(39); mix((u32)c); mix(max); mix(c->output_scanline); u32 n=c->output_width*c->output_components; for(u32 i=0;i<n;i++) mix(rows[0][i]); c->output_scanline++; return 1; }
static s32 __cdecl j_finish(JpegDecompress*c){ mix(40); mix((u32)c); return 1; }
static void __cdecl j_destroy(JpegDecompress*c){ mix(41); mix((u32)c); }
// ---- services
static void* __cdecl m_alloc(u32 n,const char*f,s32 l){ mix(1); mix(n); mixs(f); mix(l); if(failAlloc) return 0; u8*p=h_malloc(n,0); for(u32 i=0;i<n;i++) p[i]=rnd(); return p; }
static void __cdecl m_free(void*p,const char*f,s32 l){ mix(2); mix((u32)p); mixs(f); mix(l); }
static void* __cdecl f_open(const char*n,const char*m){ mix(3); mixs(n); mixs(m); if(failFile) return 0; return h_malloc(16,0); }
static void __cdecl f_close(void*f){ mix(4); mix((u32)f); }
static s32 __cdecl b_create(InsaneBitmap**bm,s32 w,s32 h,s32 t){ mix(5); mix(w); mix(h); mix(t); if(failBmp){ *bm=0; return -0x65; }
  InsaneBitmap*b=h_malloc(sizeof*b,0); memset(b,0,sizeof*b); b->width=w; b->height=h; b->bytesPerPixel=3; b->pitch=w*3; b->bits=h_malloc(w*h*9+64,0); for(int i=0;i<w*h*9+64;i++) b->bits[i]=rnd(); *bm=b; return 0; }
static void __cdecl b_free(InsaneBitmap**bm){ mix(6); mix((u32)*bm); *bm=0; }
static void __cdecl s_blit(InsaneBitmap*d,void*clip,s32 x,s32 y,InsaneBitmap*s,u32*pal){ mix(7); mix((u32)d); mix((u32)clip); mix(x); mix(y); mix((u32)s); mix((u32)pal); for(int i=0;i<s->width*s->height*3;i++) mix(s->bits[i]); }
static s32 __cdecl s_count(void*f,const char*n){ mix(8); mix((u32)f); mixs(n); return rnd()%6; }
static s32 __cdecl s_chain(char*d,const char*s,s32 n){ mix(9); mixs(s); mix(n); sprintf(d,"%s.%d",s,n); return 0; }
// host
static s32 __cdecl h_publish(char*n,void*t){ mix(21); mixs(n); mix((u32)t); return 0; }
static s32 __cdecl h_unpublish(const char*n){ mix(22); mixs(n); return 0; }
static void* __cdecl h_acquire(const char*n,const char*c){ mix(23); mixs(n); mix((u32)c); if(svcMissing&&(1<<(n[0]=='M'?0:n[0]=='F'?1:2))) return 0; return h_malloc(32,0); }
static s32 __cdecl h_release(void*t){ mix(24); mix((u32)t); return 0; }
static void __cdecl h_error(const char*m,...){ mix(25); mixs(m); nexcl++; }

static LecShareHost* host; static MemoryVtbl* mem; static FilioVtbl* fio; static BitmapVtbl* bmp;
static void setup(void){ failAlloc=failFile=failBmp=svcMissing=0;
  host=h_malloc(sizeof*host,0); memset(host,0,sizeof*host); host->Publish=h_publish; host->Unpublish=h_unpublish; host->Acquire=h_acquire; host->Release=h_release; host->Error=h_error;
  mem=h_malloc(sizeof*mem,0); mem->Alloc=m_alloc; mem->Free=m_free; fio=h_malloc(sizeof*fio,0); memset(fio,0,sizeof*fio); fio->Open=f_open; fio->Close=f_close;
  bmp=h_malloc(sizeof*bmp,0); memset(bmp,0,sizeof*bmp); bmp->Create=b_create; bmp->Free=b_free;
  mgr=h_malloc(sizeof*mgr,0); memset(mgr,0,sizeof*mgr); mgr->alloc_sarray=j_sarray;
  g_jpegMem=mem; g_jpegFile=fio; g_jpegBitmap=bmp; g_jpegHost=host; g_jpegParam=(void*)0x1234; }

static s32 (__cdecl*const A_Register)(LecShareHost*,void*)=(void*)0x536d90; static void (__cdecl*const A_Unregister)(void)=(void*)0x536dd1;
static s32 (__cdecl*const A_Startup)(void)=(void*)0x536df7; static void (__cdecl*const A_Shutdown)(void)=(void*)0x536eaf;
static char* (__cdecl*const A_Text)(s32)=(void*)0x536eeb; static s32 (__cdecl*const A_IsFile)(char*)=(void*)0x536fab;
static s32 (__cdecl*const A_Open)(void**,char*)=(void*)0x536fed; static void (__cdecl*const A_Close)(void**)=(void*)0x53713f;
static s32 (__cdecl*const A_Info)(void*,s32*,s32*,s32*,s32*,s32*)=(void*)0x5371ab; static s32 (__cdecl*const A_Frame)(void*,InsaneBitmap*,s32)=(void*)0x53721c;
static s32 (__cdecl*const A_Read)(InsaneBitmap*,s32,char*)=(void*)0x537455;

static char* mkname(void){ static const char*ext[]={".jpg",".JPG",".jPg",".jpeg",".tga","jpg",".jp","",".jpgx"}; char b[80]; int n=0; int l=rnd()%12; for(int i=0;i<l;i++) b[n++]='a'+rnd()%26; n+=sprintf(b+n,"%s",ext[rnd()%9]); char*p=h_malloc(n+8,0); memcpy(p,b,n+1); return p; }
static InsaneBitmap* mkdst(void){ InsaneBitmap*d=h_malloc(sizeof*d,0); memset(d,0,sizeof*d); d->width=8; d->height=8; return d; }

typedef struct Class { const char*name; void (*call)(s32*res); } Class;
static void c_module(s32*res){ setup(); *res=A_Register(host,(void*)(0x4000+rnd()%16)); svcMissing=rnd()%8; if(rnd()%3==0) svcMissing=0; mix(A_Startup()); mix(nexcl); A_Shutdown(); A_Unregister(); }
static void c_text(s32*res){ setup(); for(int i=0;i<4;i++){ s32 w=rnd()%5==0?(s32)(rnd()%0x80):(rnd()%4?(s32)(rnd()%0x68):(s32)rnd()); if(rnd()%5==0) w=-(s32)(rnd()%3); if(rnd()%6==0) w=0x64; char*t=A_Text(w); mix(t==(char*)0x6c53a4); mixs(t); }
  for(int i=0;i<4;i++){ char*n=mkname(); mix(A_IsFile(n)!=0); mix(A_IsFile(n)); } *res=0; }
static void c_open(s32*res){ setup(); failAlloc=rnd()%7==0; failFile=rnd()%7==0; void*h=(void*)0xdead; char*name=mkname(); int rc=A_Open(&h,name); mix(rc); mix((u32)h);
  if(rc==0){ ImgJpegHandle*jh=h; mix(jh->frame); mix(jh->chain); mixs(jh->name); mix(jh->cinfo.image_width);
    s32 w=-1,ht=-1,rate=-1,kind=-1,fr=-1; int k=rnd()%4; s32*pw=&w,*ph=&ht,*pr=&rate,*pk=&kind,*pf=&fr; if(k==1){ pw=0; pr=0; } if(k==2){ ph=0; pk=0; pf=0; } mix(A_Info(h,pw,ph,pr,pk,pf)); mix(w); mix(ht); mix(rate); mix(kind); mix(fr);
    int nf=1+rnd()%3; for(int i=0;i<nf;i++){ failBmp=rnd()%8==0; failFile=rnd()%4==0; failAlloc=rnd()%6==0; InsaneBitmap*d=rnd()%7==0?0:mkdst(); mix(A_Frame(h,d,rnd()%3)); mixs(jh->name); mix(jh->frame); }
    A_Close(&h); mix((u32)h); }
  mix(A_Info(0,&rc,0,0,0,0)); void*nul=0; A_Close(&nul); A_Close(0); *res=rc; }
static void c_read(s32*res){ setup(); failAlloc=rnd()%6==0; failFile=rnd()%6==0; failBmp=rnd()%6==0; *res=A_Read(rnd()%6==0?0:mkdst(),rnd()%3,mkname()); }
static Class classes[]={{"module",c_module},{"text",c_text},{"open",c_open},{"read",c_read}};
#define NCLASS (int)(sizeof classes/sizeof*classes)
static void run(Class*cl,uint32_t seed){ rs=seed; acc=1; nexcl=0; for(int i=0;i<3;i++){ s32 r=0; cl->call(&r); mix(r); } }

static int cmpq(Snap s){ int bad=0; for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?s.a:s.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t base=r?ARENA:GLO,cnt=r?(*brk_-ARENA+64)/4:(GHI-GLO)/4; for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]){ if(bad++<3) printf("  diff %08x: orig %08x new %08x\n",base+i*4,x[i],y[i]); } } return bad; }
int main(int c,char**v){ setvbuf(stdout,0,_IOLBF,0); h_init(); softassert=0; int cases=c>1?atoi(v[1]):100; const char*only=c>2?v[2]:0;
  patch(0x53dda0,j_setmem); patch(0x53d900,j_setfile); patch(0x53daf0,j_stderr); patch(0x53d0f0,j_create); patch(0x53d90d,j_src); patch(0x53d28c,j_header);
  patch(0x53de80,j_start); patch(0x53e10f,j_scan); patch(0x53d7e9,j_finish); patch(0x53d26a,j_destroy);
  patch(0x52ea80,s_blit); patch(0x53cec0,s_count); patch(0x53cf6f,s_chain);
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
