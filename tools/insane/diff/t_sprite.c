// Differential test of Sprite_TrimTransparent (0x4e6128): the original at its address (hooks off) against our C (hooks on),
// with random 8-bit (index 0xff = transparent) and 32-bit (alpha 0) bitmaps that have transparent borders, odd pitches
// and 0 sized dimensions. The scans read outside the bitmap, so every image sits in a randomly filled arena block.
// Compared: the rect, the whole heap and globals. Run: tools/insane/diff/runh.sh t_sprite [cases]
#include "h.h"
#include "Libs/insane/source/core.h"
#include "Libs/crazyBastard/source/videoRogue/SpriteTrim.c"

typedef void (__cdecl *TrimFn)(InsaneRect*, InsaneBitmap*);
static uint64_t acc;
static void mix(uint64_t v){ acc=(acc^v)*0x100000001b3ull+0x9e37; }

static void run(uint32_t seed){ rs=seed; acc=1;
  int kind=rnd()%3;  // 0: 8-bit, 1: 32-bit, 2: other bytes per pixel (also the alpha path)
  int w=rnd()%12==0?0:1+rnd()%14, h=rnd()%12==0?0:1+rnd()%14; if(rnd()%4==0) w=1; if(rnd()%6==0) h=1;
  int bpp=kind==0?1:kind==1?4:(rnd()%2?3:2);
  int pitch=w*bpp; if(rnd()%6==0) pitch+=rnd()%4; if(rnd()%20==0) pitch=rnd()%30;
  int total=(pitch>0?pitch:1)*(h+1)*5+400;
  u8*base=h_malloc(total*4+2048,0); for(int i=0;i<total*4+2048;i++) base[i]=rnd();
  u8*bits=base+total*2;
  // transparent border: rows at the end, columns at the end (column scan starts at the end of the first row)
  int tr=rnd()%(h+1), tc=rnd()%(w+1), full=rnd()%6==0;
  for(int y=0;y<h;y++) for(int x=0;x<w;x++){ int t=full||y>=h-tr||x>=w-tc||rnd()%5==0;
    u8*p=bits+y*pitch+x*bpp; if(bpp==1) *p=t?0xff:(rnd()%255); else{ for(int k=0;k<bpp;k++) p[k]=rnd(); if(bpp==4) p[3]=t?0:(rnd()%3?1+rnd()%3:1+rnd()%255); else p[3]=rnd()%2?0:rnd(); } }
  if(rnd()%3==0) for(int i=0;i<total;i++) if(rnd()%2) bits[i]=bpp==1?0xff:0;   // big transparent blocks
  InsaneBitmap*b=h_malloc(sizeof*b,0); memset(b,0,sizeof*b); b->bits=bits; b->width=w; b->height=h; b->bytesPerPixel=bpp; b->bitsPerPixel=bpp*8; b->pitch=pitch;
  InsaneRect*r=h_malloc(sizeof*r,0); r->x=rnd()%5; r->y=rnd()%5; r->w=w+rnd()%3; r->h=h+rnd()%3;
  ((TrimFn)0x4e6128)(r,b); mix(r->x); mix(r->y); mix(r->w); mix(r->h); }

static int cmpq(Snap o){ int d=0; for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?o.a:o.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t cnt=r?(*brk_-ARENA+64)/4:(GHI-GLO)/4; for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]) d++; } return d; }
int main(int c,char**v){ setvbuf(stdout,0,_IOLBF,0); h_init(); softassert=0; int cases=c>1?atoi(v[1]):300;
  Snap s0=snap(); int bad=0,tot=0; long shrunk=0;
  for(int sd=0;sd<cases;sd++){ uint32_t seed=sd*7919+5; setcw(0x27f);
    restore(s0); hooks_off(); run(seed); uint64_t a0=acc; Snap o=snap();
    restore(s0); hooks_on(); run(seed); uint64_t a1=acc; hooks_off();
    int d=cmpq(o); tot++; if(a0!=a1||d){ bad++; if(bad<=4) printf("BAD seed %u: trace %s, memory diffs %d\n",seed,a0==a1?"equal":"DIFFERENT",d); }
    free(o.g); free(o.a); }
  printf("hooks %d\ntotal %d cases, %d bad\n",nhk,tot,bad); return bad!=0; }
