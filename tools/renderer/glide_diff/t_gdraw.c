// Differential test of the Glide drawing functions (glide_draw.c): projection, transform, sprites, triangles, quads, clipping,
// vertex colours. Original code against our C hooked over it by address; every Glide draw call (with the full contents of
// the vertices it receives), the light stub calls and the memory are compared.
// Run: tools/renderer/glide_diff/run.sh t_gdraw [seeds] [steps]
#include "g.h"
#include "glide_glue/glide_draw.c"

#define RT(addr,ret,cc,name,args) static ret (cc*const name)args=(void*)addr
RT(0x574a70,void,__cdecl,oProject,(GrVertex*,GlideXfVertex*)); RT(0x574850,void,__cdecl,oTransform,(void*,int,uint8_t));
RT(0x574bd0,void,__thiscall,oSprite,(uint32_t*,float,float,float,float,float,float,float,float));
RT(0x574f30,void,__fastcall,oTri,(uint16_t,uint16_t,uint32_t,uint8_t,uint8_t)); RT(0x575b60,void,__fastcall,oQuad,(uint16_t,uint16_t,uint32_t,uint32_t,uint8_t,uint8_t));
RT(0x575110,void,__fastcall,oClip,(uint8_t,uint8_t)); RT(0x5755b0,void,__fastcall,oSetCol,(GrVertex**,uint8_t*,uint32_t,uint16_t*,void*));
RT(0x575a40,void,__fastcall,oSetFlat,(uint8_t*,uint32_t,uint16_t*,void*));
RT(0x575f90,void,__fastcall,oTerrain,(uint8_t*,uint8_t)); RT(0x5763f0,void,__fastcall,oSort,(int32_t,int32_t,int32_t,uint8_t));
static void (__fastcall*const oCmd[8])(uint8_t*)={(void*)0x574eb0,(void*)0x5758f0,(void*)0x5759c0,(void*)0x575ac0,(void*)0x575de0,(void*)0x575e20,(void*)0x575f00,0};
static int nops[16];
#define NV 16
static GlideTexture* tex; static uint8_t* cmdbuf;
static float rf(void){ switch(rnd()%12){ case 0: return 0; case 1: return 1; case 2: return -1; default: return frnd(-4,4); } }
static float rfp(void){ return frnd(0.05f,6); }
static void setup(uint32_t seed){
  sst=seed*2654435761u+1; acc=1; busyn=seed; *brk_=ARENA+0x10;
  install_draw_stubs();
  g_glideXfVerts=h_malloc(0x28*128,0); g_glideVerts=h_malloc(0x3c*128,0);
  *(void**)0x72b570=h_malloc(0x144,0); *(void**)0x72b564=h_malloc(0x510,0); *(void**)0x72b56c=h_malloc(0x3cc,0); memset(*(void**)0x72b570,0,0x144); memset(*(void**)0x72b564,0,0x510); memset(*(void**)0x72b56c,0,0x3cc); tex=h_malloc(0x7c,0); cmdbuf=h_malloc(0x100,0);
  for(uint32_t i=0;i<0x28*128;i+=4) *(uint32_t*)((uint8_t*)g_glideXfVerts+i)=rnd()*2654435761u;
  for(uint32_t i=0;i<0x3c*128;i+=4) *(uint32_t*)((uint8_t*)g_glideVerts+i)=rnd()*2654435761u;
  for(int i=0;i<16;i++) g_glideMatrix[i]=rf();
  g_glideMatrix[15]=rnd()%2?1.0f:rfp(); g_glideMatrix[11]=rf(); g_glideMatrix[14]=rf();
  if(rnd()%4!=0){ // friendly matrix: most vertices land inside the view volume
    float k=frnd(0.2,0.8); memset(g_glideMatrix,0,64); g_glideMatrix[0]=k*frnd(0.5,1.5); g_glideMatrix[5]=k*frnd(0.5,1.5); g_glideMatrix[1]=frnd(-.1,.1); g_glideMatrix[4]=frnd(-.1,.1);
    g_glideMatrix[10]=frnd(0.05,0.3); g_glideMatrix[11]=frnd(0.2,0.6); g_glideMatrix[15]=1; g_glideMatrix[14]=frnd(0,0.3); g_glideMatrix[12]=frnd(-.1,.1); g_glideMatrix[13]=frnd(-.1,.1); g_glideMatrix[2]=frnd(-.1,.1); g_glideMatrix[6]=frnd(-.1,.1); g_glideMatrix[3]=frnd(-.1,.1); g_glideMatrix[7]=frnd(-.1,.1); }
  g_glideNear=frnd(0.1,5); g_glideFar=g_glideNear+frnd(1,2000);
  g_glideWScale=frnd(1,60000); g_glideFogStartN=frnd(0,0.5); g_glideFogEndN=g_glideFogStartN+frnd(0,0.5); g_glideFogScale=frnd(1,500);
  g_glideCenterX=frnd(100,500); g_glideCenterY=frnd(100,400); g_glideCenterXSnap=g_glideCenterX+786432.0f; g_glideCenterYSnap=g_glideCenterY+786432.0f;
  g_glideHalfW=frnd(100,400); g_glideHalfH=frnd(80,300);
  g_glideFlags=(rnd()%2?1:0)|(rnd()%3==0?0x10:0)|(rnd()%2?2:0); g_glideConstOow=frnd(0.001,3);
  g_glideCurTex=tex; tex->sScale=frnd(0.5,300); tex->tScale=frnd(0.5,300); tex->sBias=frnd(0,0.1); tex->tBias=frnd(0,0.1);
  g_glideTexTmuSel=rnd()%2; g_glideLightingOn=rnd()%2; *(int16_t*)0x7907e0=640; *(int16_t*)0x7907e2=480-rnd()%100; *(int16_t*)0x7907e4=rnd()%3?0:rnd()%60;
  g_glideHwConfig.SSTs[0].type=rnd()%4; *(uint32_t*)0x73d7b4=rnd()%1000;
  g_glideNextVert=NV;
  // transform NV vertices into the xf / gv arrays (original code, hooks as configured)
  float* pts=(float*)(cmdbuf); (void)pts;
  float* src=h_malloc(12*NV,0); for(int i=0;i<3*NV;i++) src[i]=frnd(-3,3)*(rnd()%4==0?10:1);
  oTransform(src,NV,1); }
static uint64_t digest(void){ uint64_t h=acc; uint32_t*a=(uint32_t*)ARENA; uint32_t n=(*brk_-ARENA+64)/4; for(uint32_t i=0;i<n;i++) h=(h^a[i])*0x100000001b3ull;
  for(uint32_t i=0x6d0560;i<0x6d0800;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; for(uint32_t i=0x72dfa4;i<0x72e500;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; h=(h^*(uint32_t*)0x73d7b4)*0x100000001b3ull; return h; }
static void rcmd(int kind){   // random display list command
  uint8_t* c=cmdbuf; for(int i=0;i<0x100;i++) c[i]=rnd();
  uint32_t fl=0; if(rnd()%2) fl|=2; if(rnd()%3==0) fl|=0x40; if(kind>=3) fl|=8;
  // quads always carry bit 8, triangles never (the colour code reads 4 vertex pointers with it)
  *(uint32_t*)(c+4)=fl|(rnd()&0x1000);
  for(int i=0;i<6;i++) ((uint16_t*)(c+8))[i]=rnd()%NV;
  float* f=(float*)c; for(int i=4;i<0x40;i++) f[i]=frnd(0,1)*(rnd()%4==0?4:1);   // (colours and indices are overwritten below)
  for(int i=0;i<6;i++) ((uint16_t*)(c+8))[i]=rnd()%NV;
  if(rnd()%2) for(int i=0x10;i<0x20;i++) c[i]=rnd();
}
static void run(uint32_t seed,int steps,uint64_t*dig){
  rs=seed; setup(seed);
  for(int st=0; st<steps; st++){
    int op=rnd()%14; if(getenv("OPONLY")) op=atoi(getenv("OPONLY")); nops[op]++; if(getenv("DBG")) fprintf(stderr,"seed %u step %d op %d hon %d\n",seed,st,op,hon);
    switch(op){
    case 0: { GlideXfVertex x; memset(&x,0,sizeof x); x.x=rf(); x.y=rf(); x.z=rnd()%3?frnd(-0.2,1.3):rf(); x.w=rnd()%4?frnd(0.1,3):rf(); if(rnd()%3==0) x.x=x.w*(rnd()%2?1:-1); if(rnd()%5==0){ x.w=0; } x.u=rf(); x.v=rf();
        GlideXfVertex*d=g_glideXfVerts+20+rnd()%4; *d=x; g_glideFlags=rnd()%64; GrVertex*o=g_glideVerts+20+rnd()%4; oProject(o,d); mixv(o); } break;
    case 1: { int n=1+rnd()%6; int isf=rnd()%2; void*s=h_malloc(16*n,0); if(isf){ float*p=s; for(int i=0;i<3*n;i++) p[i]=frnd(-2,2); } else { int16_t*p=s; for(int i=0;i<4*n;i++) p[i]=(int16_t)(rnd()%2000)-1000; }
        oTransform(s,n,isf); g_glideNextVert=NV; } break;
    case 2: { uint32_t rg=rnd()*77; float W=640,H=*(int16_t*)0x7907e2; float x0=rnd()%2?frnd(-50,W):frnd(0,W), y0=rnd()%2?frnd(-50,H):frnd(0,H), x1=x0+frnd(0,300), y1=y0+frnd(0,300);
        if(rnd()%6==0) x1=rf()*100; oSprite(&rg,x0,y0,x1,y1,frnd(0,1),frnd(0,1),frnd(0,1),frnd(0,1)); } break;
    case 3: case 4: { uint32_t a=rnd()%NV,b=rnd()%NV,c=rnd()%NV; if(rnd()%3==0) b=a; oTri(a,b,c|(rnd()%2?0xabcd0000:0),rnd()%2,rnd()%2); } break;
    case 5: case 6: { oQuad(rnd()%NV,rnd()%NV,rnd()%NV|(rnd()%2?0x12340000:0),rnd()%NV|(rnd()%2?0x56780000:0),rnd()%2,rnd()%2); } break;
    case 7: { uint8_t rgba[16]; uint16_t idx[4]; GrVertex*v[4]; uint32_t fl=(rnd()%2?2:0)|(rnd()%3==0?0x40:0)|(rnd()%2?8:0)|(rnd()%2?0x100:0); for(int i=0;i<16;i++) rgba[i]=rnd(); for(int i=0;i<4;i++){ idx[i]=rnd()%NV; v[i]=g_glideVerts+rnd()%NV; }
        shade_n=(fl&8)?4:3; oSetCol(v,rgba,fl,idx,(void*)0x1234); } break;
    case 8: { uint8_t rgba[4]; uint16_t idx[4]={1,2,3,4}; uint32_t fl=(rnd()%3==0?0x40:0)|(rnd()%2?8:0); for(int i=0;i<4;i++) rgba[i]=rnd(); shade_n=1; oSetFlat(rgba,fl,idx,(void*)0x5678); } break;
    case 12: { static const int sizes[]={9,17,33}; int si=rnd()%3; int size=sizes[si]; int l0=si+rnd()%4; if(l0>si+3) l0=si+3; if(((size-1)>>l0)+1>9) l0=si;
        uint8_t* c=cmdbuf; memset(c,0,0x40); int8_t* hh=h_malloc(size*size+16,0); for(int i=0;i<size*size;i++) hh[i]=(int8_t)rnd(); int cs=rnd()%4; uint8_t* cc=h_malloc(4*(size+2)*(size+2)+16,0); for(int i=0;i<4*(size+2)*(size+2);i++) cc[i]=rnd();
        *(int16_t*)(c+8)=(int16_t)(rnd()%4000)-2000; *(int16_t*)(c+0xa)=(int16_t)(rnd()%400); *(int16_t*)(c+0xc)=(int16_t)(rnd()%4000)-2000; c[0x10]=l0; for(int i=1;i<5;i++) c[0x10+i]=(rnd()%2||((size-1)>>l0)+1>=9)?l0:rnd()%5; c[0x15]=cs;   // a 9x9 grid fills the 128 node sort pool: crack triangles would overflow it (original bug)
        
        for(int i=0;i<5;i++) ((uint16_t*)(c+0x16))[i]=rnd()%3?rnd()%65536:0; *(uint16_t*)(c+0x20)=size; *(int16_t*)(c+0x22)=1+rnd()%64; *(void**)(c+0x24)=hh; *(void**)(c+0x28)=cc; c[0x2e]=rnd(); g_glideFlags=(g_glideFlags&~4u)|(rnd()%2?4:0);
        oTerrain(c,rnd()%2); g_glideNextVert=NV; } break;
    case 13: { g_glideSortCur=-1; g_glideSortCount=0; g_glideSortDir=rnd()%2; int n=1+rnd()%40; for(int i=0;i<n;i++) oSort(rnd()%NV,rnd()%NV,rnd()%NV,rnd()%2); } break;
    case 9: case 10: case 11: { int k=rnd()%7; rcmd(k); if(k==2||k==4||k==6) shade_n=1; else shade_n=(k>=3)?4:3; if(getenv("DBG")) fprintf(stderr,"  k %d flags %x idx %d %d %d %d\n",k,*(uint32_t*)(cmdbuf+4),((uint16_t*)(cmdbuf+8))[0],((uint16_t*)(cmdbuf+8))[1],((uint16_t*)(cmdbuf+8))[2],((uint16_t*)(cmdbuf+8))[3]); oCmd[k](cmdbuf); } break;
    }
    dig[st]=digest();
  }
  dig[steps]=digest(); }
int main(int c,char**v){ h_init(); softassert=0; int seeds=c>1?atoi(v[1]):300, steps=c>2?atoi(v[2]):60;
  Snap s0=snap(); int bad=0; uint64_t*dO=malloc(8*(steps+2)),*dN=malloc(8*(steps+2));
  for(int sd=0; sd<seeds; sd++){ uint32_t seed=sd*7919+3; setcw(0x27f);
    restore(s0); hooks_off(); run(seed,steps,dO); Snap o=snap(); restore(s0); hooks_on(); gcounting=1; run(seed,steps,dN); gcounting=0; hooks_off();
    int first=-1; for(int i=0;i<=steps;i++) if(dO[i]!=dN[i]){ first=i; break; }
    int d=cmp(o,0,2); if(first>=0||d){ bad++; if(bad<6) printf("BAD seed %u: first diff at step %d, final mem diffs %d\n",seed,first,d); }
    free(o.g); free(o.a); }
  printf("hooks %d; ops:",nhk); for(int i=0;i<14;i++) printf(" %d",nops[i]/2); printf("\n");
  printf("calls: color %ld tri %ld poly %ld polylist %ld planar %ld shade %ld\n",gcnt[30],gcnt[31],gcnt[32],gcnt[33],gcnt[34],gcnt[35]);
  printf("%d seeds x %d steps, %d bad\n",seeds,steps,bad); return bad!=0; }
