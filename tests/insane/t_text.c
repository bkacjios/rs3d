// Differential test of Text_DrawString (0x554350), Text_DrawLine (0x555230) and Text_DrawLineBuiltin (0x55587d). Every
// function is called at its ORIGINAL address (hooks off = original code; hooks on = our C jumped to from there) with
// random fonts, bitmaps, clips, bounds and marked-up text, from the same snapshot. Compared: return values, memory
// (the bitmap pixels written by the built-in font, the globals, the heap) and a hash of every service call (the ANIMRES
// renderer, Bitmap_FillRect and the foreign glyph blit are tracing stubs; GetWidthN/GetHeightN/DrawBuiltinGlyph run as
// original code resp. our C). Run: tests/insane/runh.sh t_text [cases] [class]
#include "h.h"
#include "Libs/insane/source/core.h"
#include "Libs/insane/source/TEXT/Text.c"

static uint64_t acc;
static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; }
static void mixrect(const InsaneRect*r){ if(!r){ mix(77); return; } mix(r->x); mix(r->y); mix(r->w); mix(r->h); }
static void mixbmp(const InsaneBitmap*b){ mix((u32)b); if(b){ mix(b->width); mix(b->height); } }

static u32 hh(u32 a,u32 b){ u32 v=a*2654435761u^(b+0x9e3779b9u)*40503u; v^=v>>13; v*=0x5bd1e995; v^=v>>15; return v; }
static s32 __cdecl r_w(void*h,s32 f){ mix(1); mix((u32)h); mix(f); u32 v=hh((u32)h,f); s32 r=v%12; if(v%41==0) r=0x10003+(v>>8)%9; if(v%59==0) r=-2; return r; }
static s32 __cdecl r_h(void*h,s32 f){ mix(2); mix((u32)h); mix(f); u32 v=hh((u32)h+5,f); s32 r=v%14; if(v%47==0) r=0x20002+(v>>8)%9; if(v%61==0) r=-3; if(v%7==0) r=0; return r; }
static long ncall[8];
static void __cdecl r_draw(void*h,InsaneBitmap*bm,InsaneRect*c,s32 x,s32 y,u32 col,u32 bg,s32 fr,s32 mode,uintptr_t un){ ncall[3]++; mix(3); mix((u32)h); mixbmp(bm); mixrect(c); mix(x); mix(y); mix(col); mix(bg); mix(fr); mix(mode); mix((u32)un); }
static void __cdecl s_fillrect(InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,s32 w,s32 h,s32 col){ ncall[4]++; mix(4); mixbmp(b); mixrect(c); mix(x); mix(y); mix(w); mix(h); mix(col); }
// the original passes garbage in the high bytes of the two character arguments
static void __cdecl s_foreign(void*font,s32 type,InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,u32*col,u32 bg,u32 fl,u32 c1,u32 c2){ ncall[5]++; mix(5); mix((u32)font); mix(type); mixbmp(b); mixrect(c); mix(x); mix(y); mix(*col); mix(bg); mix(fl); mix(c1&0xff); mix(c2&0xff); }

static TextFont* fonts[3]; static int nfonts;
static void mkfonts(void){ nfonts=1+rnd()%3; static const int gc[]={0x20,0x41,0x7f,0x80,0x100,0x30};
  for(int i=0;i<nfonts;i++){ TextFont*f=h_malloc(sizeof*f,0); memset(f,0,sizeof*f); f->glyphCount=gc[rnd()%6]; f->height=3+rnd()%20; f->index=i; f->anim=(void*)(0x1000+i*16+rnd()%4); fonts[i]=f; }
  for(int i=0;i<nfonts;i++){ fonts[i]->next=fonts[(i+1)%nfonts]; fonts[i]->prev=fonts[(i+nfonts-1)%nfonts]; }
  g_textDefaultFontSet=rnd()%6?fonts[0]:0; }
static TextFont* pickset(void){ int k=rnd()%10; if(k<2) return 0; if(k<4) return (TextFont*)-1; return fonts[rnd()%nfonts]; }
static InsaneBitmap* mkbm(void){ int w=16+rnd()%100,h=8+rnd()%60; InsaneBitmap*b=h_malloc(sizeof*b,0); memset(b,0,sizeof*b);
  u8*base=h_malloc(w*(h+24)+64,0); for(int i=0;i<w*(h+24);i++) base[i]=rnd(); b->bits=base+12*w; b->width=w; b->height=h; b->pitch=w; b->bytesPerPixel=1; b->bitsPerPixel=8; return b; }
static InsaneRect* mkclip(InsaneBitmap*b){ if(rnd()%2) return 0; InsaneRect*r=h_malloc(sizeof*r,0); int w=b->width,h=b->height;
  r->x=rnd()%(w/2); r->y=rnd()%(h/2); r->w=1+rnd()%(w-r->x); r->h=1+rnd()%(h-r->y); if(rnd()%5==0){ r->w+=rnd()%5; r->h+=rnd()%5; } return r; }
static InsaneRect* mkbounds(InsaneBitmap*b){ if(rnd()%3==0) return 0; InsaneRect*r=h_malloc(sizeof*r,0); int w=b->width,h=b->height;
  r->x=(s32)(rnd()%(w/2+6))-3; r->y=(s32)(rnd()%(h/2+6))-3; r->w=rnd()%(w+10); r->h=rnd()%(h+10); if(rnd()%8==0) r->w=rnd()%12; return r; }

static const char* tok[]={" ","  "," ","\n","\n\n","\t","\r","\xfe","^^","^l","^","^f00","^f01","^f02","^f07","^f1","^f","^c000","^c255","^c256","^c999","^c12","^c1x2","^c","^r11223344","^rffa00580","^r1234","^r","^rzzzzzzzz","^x","^r-1234567","WWWW","iiii","\x81\x40","\xb0\xa1","\xa4\x40","\x90","\xff","^f03a","^l\x81\x40","a^b","Hello","world","the quick brown fox"};
#define NTOK (int)(sizeof tok/sizeof*tok)
static const char* mkstr(int maxtok,int bigfont){ char buf[6000]; int n=0; int nt=rnd()%(maxtok+1);
  for(int i=0;i<nt&&n<5000;i++){ int k=rnd()%10; const char*t; char w[16];
    if(k<4){ int l=1+rnd()%9; for(int j=0;j<l;j++) w[j]="abcdefghijklmnopqrstuvwxyzABCDE0123"[rnd()%35]; w[l]=0; t=w; } else if(k<5){ t=" "; } else t=tok[rnd()%NTOK];
    strcpy(buf+n,t); n+=strlen(t); }
  if(rnd()%12==0){ static const char*part[]={"^c1","^f","^r12","^","^c","^f0"}; const char*t=part[rnd()%6]; strcpy(buf+n,t); n+=strlen(t); }
  buf[n]=0; char*p=h_malloc(n+400,0); memcpy(p,buf,n+1); (void)bigfont; return p; }
static u32 mkflags(void){ u32 f=0; int a=rnd()%3; if(a==1) f|=1; if(a==2) f|=2; if(rnd()%100<55) f|=4; if(rnd()%100<30) f|=0x10; if(rnd()%100<30) f|=0x40; if(rnd()%100<12) f|=0x80; if(rnd()%100<20) f|=0x100; if(rnd()%100<3) f|=rnd(); return f; }
static void setup(void){ mkfonts(); g_textRawMode=0; g_textTabWidth=1+rnd()%40; g_textCurFont=fonts[rnd()%nfonts];
  if(rnd()%4==0){ g_textForeignFont=h_malloc(256,0); g_textForeignFontType=rnd()%3; g_textForeignGlyphW=1+rnd()%16; } else { g_textForeignFont=0; g_textForeignFontType=-1; g_textForeignGlyphW=0; }
  TextAnimResVtbl*rv=h_malloc(sizeof*rv,0); memset(rv,0,sizeof*rv); rv->GetFrameWidth=r_w; rv->GetFrameHeight=r_h; rv->DrawFrame=r_draw; g_textRenderer=rv; }

static int cmpq(Snap s){ int bad=0; for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?s.a:s.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t base=r?ARENA:GLO,cnt=r?(*brk_-ARENA+64)/4:(GHI-GLO)/4; for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]){ if(bad++<3) printf("  diff %08x: orig %08x new %08x\n",base+i*4,x[i],y[i]); } } return bad; }
typedef struct Class { const char*name; void (*call)(s32*res); } Class;
// the functions under test are called at their ORIGINAL addresses (hooks off: original code, hooks on: our C)
static s32 (__cdecl*const A_DrawString)(TextFont*,InsaneBitmap*,InsaneRect*,s32,s32,u32,u32,u32,InsaneRect*,const char*)=(void*)0x554350;
static s32 (__cdecl*const A_DrawLine)(TextFont*,InsaneBitmap*,InsaneRect*,s32,s32,u32,u32,u32,u32*,const char*,s32)=(void*)0x555230;
static void (__cdecl*const A_DrawLineBuiltin)(InsaneBitmap*,InsaneRect*,s32,s32,u32*,u32,const char*,s32)=(void*)0x55587d;
static void c_string(s32*res){ InsaneBitmap*b=mkbm(); const char*s=mkstr(rnd()%5==0?60:14,0); if(rnd()%100==0){ char*big=h_malloc(1700*2+400,0); for(int i=0;i<1700;i++){ big[2*i]='a'+i%7; big[2*i+1]=rnd()%3?'\n':' '; } big[3400]=0; s=big; }
  if(rnd()%40==0) s=0;
  u32 col=rnd(),bg=rnd(); s32 x=(s32)(rnd()%(b->width+20))-10,y=(s32)(rnd()%(b->height+10))-8; u32 fl=mkflags();
  InsaneRect*clip=mkclip(b),*bo=mkbounds(b); *res=A_DrawString(pickset(),b,clip,x,y,col,bg,fl,bo,s); mix(g_textRawMode); }
static void c_line(s32*res){ InsaneBitmap*b=mkbm(); const char*s=mkstr(10,0); u32*cc=h_malloc(8,0); *cc=rnd(); u32 col=rnd(),bg=rnd(); s32 len=strlen(s); int k=rnd()%6; if(k==0) len=0; else if(k==1) len=rnd()%(len+2); else if(k==2) len=-(s32)(rnd()%3);
  s32 x=(s32)(rnd()%(b->width+20))-10,y=(s32)(rnd()%(b->height+10))-8; u32 fl=mkflags(); InsaneRect*clip=mkclip(b);
  TextFont*st=pickset(); if(st==(TextFont*)-1) st=g_textDefaultFontSet; *res=A_DrawLine(st,b,clip,x,y,fl,col,bg,cc,s,len); mix(*cc); mix(strlen(s)); }
static void c_builtin(s32*res){ InsaneBitmap*b=mkbm(); const char*s=mkstr(12,0); u32*cc=h_malloc(8,0); *cc=rnd(); u32 bg=rnd(); s32 len=strlen(s); int k=rnd()%6; if(k==0) len=0; else if(k==1) len=rnd()%(len+2);
  s32 x=(s32)(rnd()%(b->width+20))-18,y=(s32)(rnd()%(b->height+10))-8; if(rnd()%3==0) x=(s32)(rnd()%20)-3; InsaneRect*clip=mkclip(b); g_textRawMode=rnd()%8==0;
  A_DrawLineBuiltin(b,clip,x,y,cc,bg,s,len); *res=0; mix(*cc); }
static Class classes[]={{"string",c_string},{"line",c_line},{"builtin",c_builtin}};
#define NCLASS (int)(sizeof classes/sizeof*classes)
static void run(Class*cl,uint32_t seed){ rs=seed; acc=1; setup(); for(int i=0;i<3;i++){ s32 r=0; cl->call(&r); mix(r); } }

int main(int c,char**v){ setvbuf(stdout,0,_IOLBF,0); h_init(); softassert=0; int cases=c>1?atoi(v[1]):100; const char*only=c>2?v[2]:0;
  patch(0x530830,s_fillrect); patch(0x555e40,s_foreign);
  Snap s0=snap(); int bad=0,tot=0;
  for(int k=0;k<NCLASS;k++){ if(only&&strcmp(only,classes[k].name)) continue; int kb=0;
    for(int sd=0;sd<cases;sd++){ uint32_t seed=sd*7919+k*131+3+(getenv("SEED")?atoi(getenv("SEED")):0); setcw(0x27f);
      restore(s0); hooks_off(); run(&classes[k],seed); uint64_t a0=acc; Snap o=snap();
      restore(s0); hooks_on(); run(&classes[k],seed); uint64_t a1=acc; hooks_off();
      int d=cmpq(o); tot++;
      if(a0!=a1||d){ kb++; if(kb<=3) printf("BAD %s seed %u: trace %s, memory diffs %d\n",classes[k].name,seed,a0==a1?"equal":"DIFFERENT",d); }
      free(o.g); free(o.a); }
    printf("%s: %d bad of %d cases\n",classes[k].name,kb,cases); bad+=kb; }
   printf("calls drawframe %ld fillrect %ld foreign %ld (all runs)\n",ncall[3],ncall[4],ncall[5]); printf("hooks %d\ntotal %d cases, %d bad\n",nhk,tot,bad); return bad!=0; }
