// Shared stubs for the control tests: TEXT / MOUSE / KEYBOARD / TIMER services and the bitmap drawing helpers as
// tracing stubs (every argument goes into the trace hash, so the original and our C must make the same calls).
#include "h.h"
#include "Libs/insane/source/window/window.h"
#include <stdarg.h>

static uint64_t acc; static uint64_t trb[2][200000]; static int trn[2], trsel=-1;
static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; if(trsel>=0&&trn[trsel]<200000) trb[trsel][trn[trsel]++]=v; }
static long cnt[64]; static int counting;
#define ID(n) (counting&&cnt[(n)&63]++, mix(n))
// stack addresses differ between the two runs (other frame depth): mix the 16 bytes behind them instead
static void mixarg(s32 v){ if((u32)v>=0xff000000u&&(u32)v<0xffff0000u){ for(int i=0;i<4;i++) mix(((u32*)v)[i]); } else mix(v); }
static void mixrect(const InsaneRect*r){ if(!r){ mix(77); return; } mix(r->x); mix(r->y); mix(r->w); mix(r->h); }
static void mixstr(const char*s){ if(!s){ mix(555); return; } mix(strlen(s)); for(;*s;s++) mix((u8)*s); }
static void mixbmp(const InsaneBitmap*b){ mix((u32)b); if(b){ mix(b->width); mix(b->height); } }
// ---- drawing helpers (original addresses patched)
static void __cdecl s_fillframe(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 w,s32 h,s32 c0,s32 c1,s32 c2){ ID(20); mixbmp(b); mixrect(c); mix(x); mix(y); mix(w); mix(h); mix(c0); mix(c1); mix(c2); }
static void __cdecl s_fillrect(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 w,s32 h,s32 col){ ID(21); mixbmp(b); mixrect(c); mix(x); mix(y); mix(w); mix(h); mix(col); }
static void __cdecl s_hline(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 l,s32 col){ ID(22); mixbmp(b); mixrect(c); mix(x); mix(y); mix(l); mix(col); }
static void __cdecl s_vline(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 l,s32 col){ ID(23); mixbmp(b); mixrect(c); mix(x); mix(y); mix(l); mix(col); }
static void __cdecl s_line(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 x1,s32 y1,s32 col){ ID(24); mixbmp(b); mixrect(c); mix(x); mix(y); mix(x1); mix(y1); mix(col); }
static void __cdecl s_pline(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 x1,s32 y1,s32 n,const u8*p,s32 m){ ID(25); mixbmp(b); mixrect(c); mix(x); mix(y); mix(x1); mix(y1); mix(n); for(int i=0;i<n;i++) mix(p[i]); mix(m); }
static void __cdecl s_xor(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 w,s32 h,s32 col){ ID(26); mixbmp(b); mixrect(c); mix(x); mix(y); mix(w); mix(h); mix(col); }
static void __cdecl s_fillpat(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 w,s32 h,const u8*p,s32 pw,s32 ph){ ID(27); mixbmp(b); mixrect(c); mix(x); mix(y); mix(w); mix(h); for(int i=0;i<4;i++) mix(p[i]); mix(pw); mix(ph); }
static void __cdecl s_outline(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 w,s32 h,s32 col){ ID(29); mixbmp(b); mixrect(c); mix(x); mix(y); mix(w); mix(h); mix(col); }
// ---- services
static s32 __cdecl t_gw(TextFont*f,const char*s){ ID(30); mix((u32)f); mixstr(s); return s?(s32)strlen(s)*6+3+(s[0]&3):0; }
static s32 __cdecl t_gh(TextFont*f,const char*s){ ID(31); mix((u32)f); mixstr(s); return 11; }
static s32 __cdecl t_gwn(TextFont*f,const char*s,s32 n){ ID(32); mix((u32)f); mix(n); mixstr(s); return n*6+(s?(s[0]&3):0); }
static s32 __cdecl t_ghn(TextFont*f,const char*s,s32 n){ ID(33); mix((u32)f); mix(n); mixstr(s); return 11; }
static s32 __cdecl t_draw(TextFont*f,InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,u32 fg,u32 bg,u32 fl,InsaneRect*bo,const char*s){ ID(34); mix((u32)f); mixbmp(b); mixrect(c); mix(x); mix(y); mix(fg); mix(bg); mix(fl); mixrect(bo); mixstr(s); return rnd()%40; }
static void __cdecl t_drawchar(TextFont*f,InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,u32 fg,u32 bg,u32 fl,char ch){ ID(43); mix((u32)f); mixbmp(b); mixrect(c); mix(x); mix(y); mix(fg); mix(bg); mix(fl); mix((u8)ch); }
static int mouseCalls;
static int arrowMode; // menukeys class: the keyboard service returns mostly arrow codes, the mouse button is rarely down
static void __cdecl m_get(s32*x,s32*y,s32*b,s32 u){ ID(35); mix(u); mouseCalls++; s32 vx=rnd()%300,vy=rnd()%200,vb=(rnd()%3&&mouseCalls%6)?1:0; if(arrowMode) vb=rnd()%40==0; if(x) *x=vx; if(y) *y=vy; if(b) *b=vb; mix(!x); mix(!y); mix(!b); }
static void __cdecl m_idle(s32 a){ ID(36); mix(a); mouseCalls=0; }
static void __cdecl m_misc(s32 a){ ID(37); mix(a); }
static int keyCalls;
static s32 __cdecl k_get(s32 a){ ID(38); mix(a); if(arrowMode){ static const s32 ar[]={0x148,0x150,0x150,0x14b,0x14d,0,0x148,0x150}; return rnd()%30==0?(s32)(rnd()%0x160):ar[rnd()%8]; } return rnd()%4==0?(s32)(rnd()%200):0; }
static s32 __cdecl k_down(s32 k){ ID(39); mix(k); return (++keyCalls%4)!=0 && rnd()%3; }
static void __cdecl tm_sleep(s32 ms){ ID(40); mix(ms); }
static s32 __cdecl t_notify2(GuiWindow*w,s32 msg,s32 a,s32 cookie,s32 p1,s32 p2,s32 p3,s32 p4){ ID(41); mix((u32)w); mix(msg); mixarg(a); mix(cookie); mixarg(p1); mixarg(p2); mixarg(p3); mixarg(p4); return rnd()%4==0?1:(rnd()%3); }
static s32 __cdecl t_proc2(GuiWindow*w,s32 msg,s32 a,s32 user,s32 p1,s32 p2,s32 p3,s32 p4){ ID(42); mix((u32)w); mix(msg); mixarg(a); mix(user); mixarg(p1); mixarg(p2); mixarg(p3); mixarg(p4); return rnd()%3; }
static s32 __cdecl s_bmpCreate(InsaneBitmap**out,s32 w,s32 h,s32 f){ ID(1); mix(w); mix(h); mix(f); InsaneBitmap*b=h_malloc(sizeof*b,0); memset(b,0,sizeof*b); b->width=w; b->height=h; *out=b; return 0; }
static void __cdecl s_bmpFree(InsaneBitmap**b){ ID(2); mix((u32)*b); *b=0; }
static int allocFail; /* set by a test: the next allocation fails */
static void* __cdecl s_alloc(u32 n,const char*f,s32 l){ ID(3); mix(n); if(allocFail){ allocFail=0; return 0; } void*p=h_malloc(n,0); memset(p,0xa5,n); return p; }
static void __cdecl s_free(void*p,const char*f,s32 l){ ID(4); mix((u32)p); }
static void __cdecl s_present(InsaneBitmap*b,s32 x,s32 y,InsaneRect*r){ ID(5); mixbmp(b); mix(x); mix(y); mixrect(r); }
static void __cdecl s_palette(const u8*s){ ID(6); mix((u32)s); }
static void __cdecl s_hostError(const char*s,...){ ID(7); mixstr(s); }
static void __cdecl s_clear(InsaneBitmap*b,u8 v){ ID(8); mixbmp(b); mix(v); }
// the window sources call the bitmap helpers of Libs/insane/source/window/bitdraw.h by name; these forward to the address, where ctl_patch put the tracing stubs
void __cdecl Bitmap_FillFrame(InsaneBitmap*bm,InsaneRect*clip,s32 x,s32 y,s32 w,s32 h,s32 c0,s32 c1,s32 c2){ ((void(__cdecl*)(InsaneBitmap*,InsaneRect*,s32,s32,s32,s32,s32,s32,s32))0x5b8d30)(bm,clip,x,y,w,h,c0,c1,c2); }
void __cdecl Bitmap_XorRect(InsaneBitmap*bm,InsaneRect*clip,s32 x,s32 y,s32 w,s32 h,s32 c){ ((void(__cdecl*)(InsaneBitmap*,InsaneRect*,s32,s32,s32,s32,s32))0x5b8df0)(bm,clip,x,y,w,h,c); }
void __cdecl Bitmap_OutlineRect(InsaneBitmap*bm,InsaneRect*clip,s32 x,s32 y,s32 w,s32 h,s32 c){ ((void(__cdecl*)(InsaneBitmap*,InsaneRect*,s32,s32,s32,s32,s32))0x5b8f90)(bm,clip,x,y,w,h,c); }
void __cdecl Bitmap_FillPattern(InsaneBitmap*bm,InsaneRect*clip,s32 x,s32 y,s32 w,s32 h,const u8*p,s32 pw,s32 ph){ ((void(__cdecl*)(InsaneBitmap*,InsaneRect*,s32,s32,s32,s32,const u8*,s32,s32))0x5b90f6)(bm,clip,x,y,w,h,p,pw,ph); }
void __cdecl Bitmap_DrawPatternLine(InsaneBitmap*bm,InsaneRect*clip,s32 x0,s32 y0,s32 x1,s32 y1,s32 pl,const u8*pat,s32 m){ ((void(__cdecl*)(InsaneBitmap*,InsaneRect*,s32,s32,s32,s32,s32,const u8*,s32))0x5b9190)(bm,clip,x0,y0,x1,y1,pl,pat,m); }
static void ctl_patch(void){
  patch(0x5b8d30,s_fillframe); patch(0x530830,s_fillrect); patch(0x531bee,s_hline); patch(0x531d2c,s_vline); patch(0x5309e0,s_line); patch(0x5b9190,s_pline); patch(0x52ede0,s_clear); patch(0x5b8df0,s_xor); patch(0x5b90f6,s_fillpat); patch(0x5b8f90,s_outline); }
static void ctl_services(void){
  GuiBitmapSvc*bs=h_malloc(sizeof*bs,0); memset(bs,0,sizeof*bs); bs->Create=s_bmpCreate; bs->Free=s_bmpFree; *(void**)0x72b540=bs;
  GuiMemSvc*ms=h_malloc(sizeof*ms,0); ms->Alloc=s_alloc; ms->Free=s_free; *(void**)0x72b54c=ms;
  GuiVideoSvc*vs=h_malloc(sizeof*vs,0); memset(vs,0,sizeof*vs); vs->Present=s_present; vs->SetPalette=s_palette; *(void**)0x72b55c=vs;
  LecShareHost*ho=h_malloc(sizeof*ho,0); memset(ho,0,sizeof*ho); ho->Error=(void*)s_hostError; *(void**)0x72b560=ho;
  TextVtbl*tv=h_malloc(sizeof*tv,0); memset(tv,0,sizeof*tv); tv->GetWidth=t_gw; tv->GetHeight=t_gh; tv->GetWidthN=t_gwn; tv->GetHeightN=t_ghn; tv->DrawString=t_draw; tv->DrawChar=t_drawchar; *(void**)0x72b554=tv;
  GuiMouseSvc*mo=h_malloc(sizeof*mo,0); memset(mo,0,sizeof*mo); mo->GetState=m_get; mo->Idle=m_idle; mo->slot1=m_misc; mo->slot3=m_misc; mo->slot5=m_misc; *(void**)0x72b550=mo;
  GuiKeySvc*ks=h_malloc(sizeof*ks,0); ks->GetKey=k_get; ks->IsKeyDown=k_down; *(void**)0x72b548=ks;
  GuiTimerSvc*ts=h_malloc(sizeof*ts,0); memset(ts,0,sizeof*ts); ts->Sleep=tm_sleep; *(void**)0x72b558=ts;
  *(void**)0x72b52c=0; *(void**)0x72b530=0; *(void**)0x72b534=0; memset((void*)0x6d0100,0,0xd0); *(void**)0x72b520=(void*)0x1234500; *(s32*)0x72b524=6; *(s32*)0x72b528=11;
  mouseCalls=0; keyCalls=0;
}
static uint64_t digest(void){ uint64_t h=acc; uint32_t*a=(uint32_t*)ARENA; uint32_t n=(*brk_-ARENA+64)/4; for(uint32_t i=0;i<n;i++) h=(h^a[i])*0x100000001b3ull;
  for(uint32_t i=0x6d00f0;i<0x6d01d0;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; for(uint32_t i=0x72b520;i<0x72b568;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; return h; }
// ---- random data
static const char* pool[]={"","OK","Hello World","^f01Edit^c123x","\x1b","\x1c","File Open","a^^b^lc","^fx","Cancel","A very long text line for a button"};
static const char* rstr(void){ return pool[rnd()%(sizeof pool/sizeof*pool)]; }
static GuiColors* rcolors(void){ GuiColors*c=h_malloc(8,0); for(int i=0;i<8;i++) c->c[i]=rnd()%24; return c; }
static s32 rc(void){ return (s32)(rnd()%400)-60; }
static InsaneRect* rrect(void){ InsaneRect*r=h_malloc(16,0); r->x=rc(); r->y=rc(); r->w=rc(); r->h=rc(); return r; }

// prints the first differing trace entries of the two runs (set trsel before each run)
static void trace_report(void){ int n=trn[0]<trn[1]?trn[0]:trn[1]; int i=0; while(i<n&&trb[0][i]==trb[1][i]) i++;
  printf("  trace: orig %d entries, new %d; first difference at %d\n",trn[0],trn[1],i);
  for(int k=(i>12?i-12:0);k<i+8&&k<n;k++) printf("   [%d] %llx  %llx %s\n",k,(unsigned long long)trb[0][k],(unsigned long long)trb[1][k],trb[0][k]!=trb[1][k]?"<<":""); }
