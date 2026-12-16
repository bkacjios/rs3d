// Differential test of the window system core (winobj.c, window.c): random operation sequences on the original
// code and on our C (hooked over it by address), comparing after every step the window memory, the focus history,
// the globals and a hash of every service call and window proc message (arguments included).
// Run: tools/fett/diff/run.sh t_win [seeds] [steps]      Mutations: -DMUT=n (see the MUT_ lines in the sources via sed)
#include "h.h"
#include "Libs/insane/source/window/window.h"
#include "Libs/insane/source/window/winobj.c"
#include "Libs/insane/source/window/window.c"

static uint64_t acc; static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; }
static long cnt[32]; static int counting;
#define ID(n) (counting&&cnt[(n)&31]++, mix(n))
static int failbmp;
// ---- service stubs
static s32 __cdecl s_bmpCreate(InsaneBitmap**out,s32 w,s32 h,s32 f){ ID(1); mix(w); mix(h); mix(f); if(failbmp && rnd()%7==0){ mix(99); return -1; }
  InsaneBitmap*b=h_malloc(sizeof*b,0); memset(b,0,sizeof*b); b->width=w; b->height=h; *out=b; return 0; }
static void __cdecl s_bmpFree(InsaneBitmap**b){ ID(2); mix((u32)*b); *b=0; }
static void* __cdecl s_alloc(u32 n,const char*f,s32 l){ ID(3); mix(n); mix((u32)f); mix(l); if(failbmp && rnd()%11==0){ mix(98); return 0; } void*p=h_malloc(n,0); memset(p,0xa5,n); return p; }
static void __cdecl s_free(void*p,const char*f,s32 l){ ID(4); mix((u32)p); mix((u32)f); mix(l); }
static void __cdecl s_present(InsaneBitmap*b,s32 x,s32 y,InsaneRect*r){ ID(5); mix((u32)b); mix(x); mix(y); mix(r->x); mix(r->y); mix(r->w); mix(r->h); }
static void __cdecl s_palette(const u8*s){ ID(6); mix((u32)s); }
static void __cdecl s_hostError(const char*s,...){ ID(7); mix(strlen(s)); }
static void __cdecl s_clear(InsaneBitmap*b,u8 v){ ID(8); mix((u32)b); mix(v); }
static s32 __cdecl t_proc(GuiWindow*w,s32 msg,s32 a,s32 user,s32 p1,s32 p2,s32 p3,s32 p4){
  ID(10); mix((u32)w); mix(msg); mix(a); mix(user);
  switch(msg){ case 0: { InsaneRect*r=(void*)p1; mix(r->x); mix(r->y); mix(r->w); mix(r->h); mix(p2); } break;
    case 4: { InsaneRect*o=(void*)p1,*n=(void*)p2; mix(o->x); mix(o->y); mix(o->w); mix(o->h); mix(n->x); mix(n->y); mix(n->w); mix(n->h); mix(p3); mix(p4);
      if(rnd()%3==0){ n->w+=rnd()%9-4; n->h+=rnd()%9-4; n->x+=rnd()%5-2; mix(n->w); mix(n->h); return 1; } } break;
    default: mix(p1); mix(p2); mix(p3); mix(p4); }
  return rnd()%3; }
static s32 __cdecl t_notify(GuiWindow*w,s32 msg,s32 a,s32 cookie,s32 v,s32 p2,s32 p3,s32 p4){ ID(11); mix((u32)w); mix(msg); mix(a); mix(cookie); mix(v); mix(p2); return rnd()%2; }

static void setup(void){
  GuiBitmapSvc*bs=h_malloc(sizeof*bs,0); bs->Create=s_bmpCreate; bs->Free=s_bmpFree; *(void**)0x72b540=bs;
  GuiMemSvc*ms=h_malloc(sizeof*ms,0); ms->Alloc=s_alloc; ms->Free=s_free; *(void**)0x72b54c=ms;
  GuiVideoSvc*vs=h_malloc(sizeof*vs,0); memset(vs,0,sizeof*vs); vs->Present=s_present; vs->SetPalette=s_palette; *(void**)0x72b55c=vs;
  LecShareHost*ho=h_malloc(sizeof*ho,0); memset(ho,0,sizeof*ho); ho->Error=(void*)s_hostError; *(void**)0x72b560=ho;
  *(void**)0x72b52c=0; *(void**)0x72b530=0; *(void**)0x72b534=0; memset((void*)0x6d0100,0,0xd0);
}
// ---- window tree
static GuiWindow* wl[256]; static int nwl;
static void collect(GuiWindow*w){ if(nwl>=256) return; wl[nwl++]=w; for(GuiWindow*c=GUI_WIN_FIRST_CHILD(w); c!=GUI_WIN_CHILD_END(w); c=GUI_WIN_NEXT(c)) collect(c); }
static void list(void){ nwl=0; GuiWindow*r=*(GuiWindow**)0x72b52c; if(r) collect(r); }
static GuiWindow* pick(void){ list(); return nwl? wl[rnd()%nwl]:0; }
#define RT(addr,ret,name,args) static ret (__cdecl*const name)args=(void*)addr
RT(0x566880,s32,oCreate,(GuiWindow**,GuiWindow*,s32,s32,s32,s32,GuiWinProc,s32,u32,InsaneBitmap*,s32));
RT(0x566abd,void,oDestroy,(GuiWindow**)); RT(0x566b25,void,oReap,(void)); RT(0x566b5a,s32,oFindDestroyed,(GuiWindow*));
RT(0x566cf2,void,oResolve,(s32*,s32*,s32*,s32*,GuiWindow*,u32)); RT(0x566e9b,void,oMargins,(GuiWindow*,s32,s32,s32,s32));
RT(0x566ee7,void,oInvalidate,(GuiWindow*,InsaneRect*,s32)); RT(0x567119,void,oUpdate,(GuiWindow*,InsaneRect*,s32));
RT(0x5675fd,s32,oActivate,(GuiWindow*)); RT(0x567827,void,oScroll,(GuiWindow*,s32,s32,u32)); RT(0x5678fb,void,oClientSize,(GuiWindow*,s32,s32));
RT(0x56797f,void,oRelayout,(GuiWindow*,s32)); RT(0x565c1d,s32,oClassProc,(GuiWindow*,s32,s32,s32,s32,s32,s32,s32)); RT(0x5657d8,void,oToggle,(GuiWindow*,u8*));
RT(0x5671ee,void,oRegion,(GuiWindow*,GuiWindow*,InsaneRect*,s32*,s32));
RT(0x566f70,void,oRedraw,(GuiWindow*,InsaneRect*,u32)); RT(0x566bd1,void,oFree,(GuiWindow**));
static const u32 fl_pool[]={1,2,4,8,0x100,0x200,0x400,0x800,0x1000,0x2000,0x4000,0x8000,0x10000,0x20000,0x10};
static u32 rflags(void){ u32 f=0; int n=rnd()%4; for(int i=0;i<n;i++) f|=fl_pool[rnd()%15]; if(rnd()%6==0) f&=~0x10u; return f; }
static s32 rc(void){ return (s32)(rnd()%400)-60; }
static InsaneRect* rrect(InsaneRect*r){ r->x=rc(); r->y=rc(); r->w=rc(); r->h=rc(); return r; }
static int nops;
// runs one sequence; digests[i] after step i
static void run(uint32_t seed,int steps,uint64_t*dig){
  rs=seed; acc=1; setup(); failbmp=seed%3==0;
  GuiWindow*root; s32 e=oCreate((GuiWindow**)0x72b52c,0,0,0,640,480,(seed&1)?t_proc:0,0,1,0,0); mix(e); root=*(GuiWindow**)0x72b52c;
  for(int st=0; st<steps; st++){
    int op=rnd()%23; GuiWindow*w=pick(),*p;
    switch(op){
    case 0: case 1: case 2: case 3: { p=rnd()%5?w:0; GuiWindow*out=0; u32 f=rflags(); InsaneBitmap*bm=0; if((f&1)&&rnd()%3){ bm=h_malloc(sizeof*bm,0); memset(bm,0,sizeof*bm); bm->width=rc()&255; bm->height=rc()&255; }
      s32 us=rnd()%80; s32 r=oCreate(&out,p,rc(),rc(),rc(),rc(),rnd()%6?t_proc:0,rnd(),f,bm,us); mix(r); mix((u32)out);
      if(out&&rnd()%2){ u8*cd=out->classData; if(us>=0x10){ *(void**)(cd+4)=rnd()%3?(void*)t_notify:0; *(s32*)(cd+8)=rnd(); *(s32*)(cd+0xc)=rnd(); } } } break;
    case 4: case 5: if(w&&w!=root){ GuiWindow*h=w; oDestroy(&h); mix((u32)h); } if(rnd()%3==0) oReap(); break;
    case 6: oReap(); break;
    case 7: if(w){ oMargins(w,rnd()%20,rnd()%20,rnd()%20,rnd()%20); } break;
    case 8: case 9: { InsaneRect r; oInvalidate(rnd()%6?w:0,rnd()%2?rrect(&r):0,rnd()%3); } break;
    case 10: case 11: { InsaneRect r; oUpdate(rnd()%5?w:0,rnd()%2?rrect(&r):0,rnd()%3); } break;
    case 12: case 13: { s32 r=oActivate(rnd()%4?w:0); mix(r); } break;
    case 14: if(w) oScroll(w,rc(),rc(),rnd()%4); break;
    case 15: if(w) oClientSize(w,rc(),rc()); break;
    case 16: { s32 x=rc(),y=rc(),ww=rc(),hh=rc(); oResolve(&x,&y,&ww,&hh,rnd()%4?w:0,rflags()|(rnd()%2?0x10000:0)); mix(x); mix(y); mix(ww); mix(hh); } break;
    case 17: if(w) oRelayout(w,rnd()%2); break;
    case 18: if(w&&w->classData){ u8*cd=w->classData; if(w->classData!=(void*)(w+1)||1){ s32 r=oClassProc(w,rnd()%20,rnd(),rnd(),rnd(),rnd(),rnd(),rnd()); mix(r); } } break;
    case 19: if(w){ u8 ctl[16]; memset(ctl,0,16); *(void**)(ctl+4)=rnd()%3?(void*)t_notify:0; *(u32*)(ctl+8)=rnd(); *(s32*)(ctl+0xc)=rnd(); oToggle(w,ctl); mix(*(u32*)(ctl+8)); } break;
    case 20: if(w){ InsaneRect r; oRedraw(w,rnd()%2?rrect(&r):0,rnd()%8); } break;
    case 22: if(w){ list(); InsaneRect*rs_=h_malloc(700*16,0); s32*cnt_=h_malloc(16,0); int k=rnd()%3; *cnt_=k==0?1+rnd()%4:k==1?0x268+rnd()%8:rnd()%30;
      for(int i=0;i<*cnt_&&i<690;i++) rrect(&rs_[i]); GuiWindow*t=rnd()%2?w:wl[rnd()%nwl]; oRegion(w,t,rs_,cnt_,0); mix(*cnt_); } break;
    case 21: if(w){ s32 r=oFindDestroyed(w); mix(r); } break;
    }
    // digest: arena + history + service globals
    uint64_t h=acc; uint32_t*a=(uint32_t*)ARENA; uint32_t n=(*brk_-ARENA+64)/4; for(uint32_t i=0;i<n;i++) h=(h^a[i])*0x100000001b3ull;
    for(uint32_t i=0x6d0100;i<0x6d01d0;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; for(uint32_t i=0x72b520;i<0x72b568;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull;
    dig[st]=h; nops++;
  }
  // destroy everything at the end
  if(*(GuiWindow**)0x72b52c){ oDestroy((GuiWindow**)0x72b52c); oReap(); }
  dig[steps]=acc;
}
int main(int c,char**v){ h_init(); softassert=0; int seeds=c>1?atoi(v[1]):300, steps=c>2?atoi(v[2]):60;
  patch(0x52ede0,s_clear);
  Snap s0=snap(); int bad=0; uint64_t*dO=malloc(8*(steps+2)),*dN=malloc(8*(steps+2));
  for(int sd=0; sd<seeds; sd++){ uint32_t seed=sd*7919+3; setcw(0x27f);
    restore(s0); hooks_off(); run(seed,steps,dO); Snap o=snap(); restore(s0); hooks_on(); counting=1; run(seed,steps,dN); counting=0; hooks_off();
    int first=-1; for(int i=0;i<=steps;i++) if(dO[i]!=dN[i]){ first=i; break; }
    int d=cmp(o,0,2); if(first>=0||d){ bad++; printf("BAD seed %u: first diff at step %d, final mem diffs %d\n",seed,first,d); }
    free(o.g); free(o.a); }
  printf("hooks %d; calls: bmpCreate %ld bmpFree %ld alloc %ld free %ld present %ld caption %ld error %ld clear %ld winproc %ld notify %ld\n",nhk,cnt[1],cnt[2],cnt[3],cnt[4],cnt[5],cnt[6],cnt[7],cnt[8],cnt[10],cnt[11]);
  printf("%d seeds x %d steps (%d operations), %d bad\n",seeds,steps,nops/2,bad); return bad!=0; }
