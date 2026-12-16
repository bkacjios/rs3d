// hal_QuatSlerp (568f60) and hal_SphereInView (569100): original against our C, results bit for bit.
#include "h.h"
#include "hal/hal_misc.c"
typedef void (__fastcall *SlerpFn)(HalQuat*, HalQuat*, f32, HalQuat*);
typedef u32 (__fastcall *SphereFn)(void*, HalMatrix*, HalVec3*, f32, f32*);
static HalQuat q(int kind, HalQuat* o){ HalQuat r={frnd(-1,1),frnd(-1,1),frnd(-1,1),frnd(-1,1)};
  if(kind>=1&&kind<=3){ float s=kind==1?1:-1; float e=kind==3?1e-3f:1e-7f; r=(HalQuat){o->w*s+frnd(-e,e),o->x*s+frnd(-e,e),o->y*s+frnd(-e,e),o->z*s+frnd(-e,e)}; return r; }
  float l=sqrtf(r.w*r.w+r.x*r.x+r.y*r.y+r.z*r.z); r.w/=l; r.x/=l; r.y/=l; r.z/=l; return r; }
int main(int c,char**v){ h_init(); int n=c>1?atoi(v[1]):20000, bad=0, in[2]={0}, opp=0, lin=0;
  for(int i=0;i<n;i++){ int bits=i&1?0x27f:0x37f;
    HalQuat a=q(0,0),b=q(rnd()%5,&a); f32 t=rnd()%8?frnd(0,1):rnd()%2; HalQuat o[2]; double d=a.w*b.w+a.x*b.x+a.y*b.y+a.z*b.z; opp+=d<-0.99998; lin+=d>0.99999;
    uint8_t cam[0x60]; for(int k=0;k<0x60;k+=4) *(f32*)(cam+k)=frnd(-1,1); *(s32*)(cam+0x10)=320+rnd()%400; *(s32*)(cam+0x14)=200+rnd()%300;
    *(f32*)(cam+0x20)=frnd(30,100); *(f32*)(cam+0x24)=frnd(0.1f,2); *(f32*)(cam+0x28)=frnd(50,400);
    HalMatrix m; for(int k=0;k<12;k++) ((f32*)&m)[k]=k<9?frnd(-1,1):frnd(-60,60); HalVec3 p={frnd(-60,60),frnd(-60,60),frnd(-60,60)}; f32 rad=rnd()%4?frnd(0,40):0;
    *(s16*)0x7907e0=640; *(s16*)0x7907e6=480-rnd()%80; *(f32*)0x7907e8=frnd(0.8f,1.4f); u8 ans[2]; f32 dep[2]={7,7}, key=rnd()%2?*(f32*)(cam+0x20):0, val=frnd(0.5f,3), cot[2]; int nul=rnd()%5==0;
    for(int s=0;s<2;s++){ if(s) hooks_on(); else hooks_off(); setcw(bits); memset(&o[s],0x55,sizeof o[s]); ((SlerpFn)0x568f60)(&a,&b,t,&o[s]);
      *(f32*)0x6d01d0=key; *(f32*)0x6d01d4=val; ans[s]=((SphereFn)0x569100)(cam,nul?0:&m,&p,rad,i%3?&dep[s]:0); cot[s]=*(f32*)0x6d01d4; }
    in[ans[0]&1]++;
    if(memcmp(&o[0],&o[1],16)){ if(bad++<5) printf("slerp %d dot %.9g t %g: %.9g %.9g %.9g %.9g / %.9g %.9g %.9g %.9g\n",i,d,t,o[0].w,o[0].x,o[0].y,o[0].z,o[1].w,o[1].x,o[1].y,o[1].z); }
    if(ans[0]!=ans[1]||memcmp(&dep[0],&dep[1],4)||memcmp(&cot[0],&cot[1],4)){ if(bad++<5) printf("sphere %d: %d %d r %g\n",i,ans[0],ans[1],rad); } }
  printf("%d cases (opposite %d, nearly equal %d; sphere out %d in %d), %d bad\n",n,opp,lin,in[0],in[1],bad); return bad!=0; }
