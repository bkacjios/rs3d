// Differential test of glide_ExecuteDisplayList (glide_draw.c): random display lists (all opcodes, nested calls, jumps, block chains)
// through the original interpreter and ours, with the Glide entry points, the light module, TexBind and the render timer replaced
// by logging stubs; the drawing functions, TransformVertices, Mtx44MulMtx and UpdateFogRange run as real code in both runs.
// Run: tools/renderer/glide_diff/run.sh t_gexec [seeds] [steps]
#define main t_gdraw_main
#include "t_gdraw.c"
#undef main
RT(0x573da0,uint8_t,__fastcall,oExec,(uint8_t*));
static uint8_t* dlw;     // write cursor
static uint8_t* newblock(int cap){ uint8_t* b=h_malloc(cap+8,0); memset(b,0,cap+8); return b; }
static float* newmat(void){ float* m=h_malloc(64,0); for(int i=0;i<16;i++) m[i]=frnd(-2,2); return m; }
static void gen_cmd(int op){
  uint8_t* c=dlw; static const int sz[0x54]={[0]=4,[1]=8,[2]=8,[3]=8,[4]=0x14,[5]=8,[6]=8,[7]=0x14,[8]=4,[9]=4,[0xa]=4,[0xb]=0x14,[0xc]=0x14,[0xd]=4,[0xe]=4,[0xf]=4,[0x10]=4,[0x11]=4,
    [0x20]=0x20,[0x21]=0x38,[0x22]=0x14,[0x23]=0x2c,[0x30]=0x28,[0x31]=0x48,[0x32]=0x14,[0x33]=0x34,[0x40]=0x28,[0x41]=0x34,[0x50]=0x5c,[0x51]=4,[0x52]=4,[0x53]=8};
  int n=sz[op]; for(int i=0;i<n;i++) c[i]=rnd(); c[0]=op;
  float* f=(float*)c;
  switch(op){
  case 3: c[1]=rnd()%2; c[2]=rnd()%2; break;
  case 4: { int W=640,H=*(int16_t*)0x7907e6; uint16_t* u=(uint16_t*)(c+4); if(rnd()%3){ u[0]=rnd()%W; u[1]=rnd()%H; u[2]=u[0]+rnd()%(W-u[0]); u[3]=u[1]+rnd()%(H-u[1]); if(rnd()%4==0) u[2]=rnd()%700; } else { u[0]=rnd(); u[1]=rnd(); u[2]=rnd(); u[3]=rnd(); }
        f[3]=frnd(0.1,5); f[4]=f[3]+frnd(1,3000); } break;
  case 5: *(void**)(c+4)=newmat(); break;
  case 6: *(void**)(c+4)=newmat(); break;
  case 7: c[1]=rnd()%5; c[2]=rnd(); f[1]=rnd()%3?frnd(0,3):frnd(-1,0); f[2]=frnd(0,3); f[3]=frnd(0.1,5); f[4]=frnd(0.5,100); break;
  case 8: c[1]=rnd()%2; break;
  case 9: c[1]=rnd()%2; c[2]=rnd()%2; break;
  case 0xa: case 0xf: *(uint16_t*)(c+2)=rnd()%8; break;
  case 0xb: { int fl=rnd()%2; int n2=1+rnd()%6; void* s=h_malloc(16*n2,0); if(fl){ float* p=s; for(int i=0;i<3*n2;i++) p[i]=frnd(-2,2); } else { int16_t* p=s; for(int i=0;i<4*n2;i++) p[i]=(int16_t)(rnd()%2000)-1000; }
        c[1]=fl; c[2]=rnd()%2; *(void**)(c+4)=s; *(void**)(c+8)=rnd()%2?s:0; *(int*)(c+0xc)=n2; *(void**)(c+0x10)=rnd()%3?s:0; } break;
  case 0xc: f[1]=frnd(100,500); f[2]=frnd(100,400); f[3]=frnd(100,400); f[4]=frnd(80,300); break;
  case 0xd: case 0xe: c[1]=rnd()%4; break;
  case 0x10: c[1]=rnd()%3; c[2]=rnd()%2; break;
  case 0x20: case 0x21: case 0x22: case 0x23: case 0x30: case 0x31: case 0x32: case 0x33: {
        uint32_t fl=(rnd()%2?2:0)|(rnd()%3==0?0x40:0)|((op>=0x30)?8:0);
        if(op==0x23||op==0x32||op==0x33) fl&=~0x40u;
        // the light stub fills 16 floats: fine for the vertex colour buffer, too much for the one vertex of a flat colour (t_gdraw covers that path)
        *(uint32_t*)(c+4)=fl; for(int i=0;i<4;i++) ((uint16_t*)(c+8))[i]=rnd()%NV;
        for(int i=0x14;i<n-3;i+=4){ if(rnd()%4==0 && i>=0x14) f[i/4]=frnd(0,1); } } break;
  case 0x40: { for(int i=1;i<9;i++) f[i]=frnd(0,1); f[1]=frnd(-50,700); f[2]=frnd(-50,500); f[3]=f[1]+frnd(0,300); f[4]=f[2]+frnd(0,300); } break;
  case 0x41: { static const int sizes[]={9,17,33}; int si=rnd()%3; int size=sizes[si]; int l0=si+rnd()%4; int8_t* hh=h_malloc(size*size+16,0); for(int i=0;i<size*size;i++) hh[i]=(int8_t)rnd(); uint8_t* cc=h_malloc(4*(size+2)*(size+2)+16,0); for(int i=0;i<4*(size+2)*(size+2);i++) cc[i]=rnd();
        uint8_t* p=c+4; *(int16_t*)(p+8)=(int16_t)(rnd()%4000)-2000; *(int16_t*)(p+0xa)=(int16_t)(rnd()%400); *(int16_t*)(p+0xc)=(int16_t)(rnd()%4000)-2000; p[0x10]=l0; for(int i=1;i<5;i++) p[0x10+i]=(rnd()%2||((size-1)>>l0)+1>=9)?l0:rnd()%5; p[0x15]=rnd()%4;
        for(int i=0;i<5;i++) ((uint16_t*)(p+0x16))[i]=rnd()%3?rnd()%65536:0; *(uint16_t*)(p+0x20)=size; *(int16_t*)(p+0x22)=1+rnd()%64; *(void**)(p+0x24)=hh; *(void**)(p+0x28)=cc; c[1]=rnd()%2; } break;
  case 0x52: c[1]=rnd()%2; break;
  case 0x53: *(void**)(c+4)=newmat(); break;
  }
  if(op==0x41) memset(c+0x34-0, 0, 0); // terrain data is read at +4.. only
  dlw+=n;
}
static const int allops[]={3,4,5,6,7,8,9,0xa,0xb,0xc,0xd,0xe,0xf,0x10,0x11,0x20,0x21,0x22,0x23,0x30,0x31,0x32,0x33,0x40,0x41,0x50,0x51,0x52,0x53};
static void gen_ops(int n){ for(int i=0;i<n;i++){ int o=allops[rnd()%(sizeof allops/sizeof*allops)]; if(getenv("ONLYOP")) o=strtol(getenv("ONLYOP"),0,16); gen_cmd(o); } }
static uint8_t* build_dl(void){
  uint8_t* b0=newblock(0x1800); uint8_t* b1=newblock(0x1800); uint8_t* sub=newblock(0x1800); uint8_t* tgt=newblock(0x1800);
  dlw=sub+8; gen_ops(1+rnd()%4); *dlw++=0;                       // subroutine
  dlw=tgt+8; gen_ops(1+rnd()%4); *dlw++=0;                       // jump target
  dlw=b0+8; gen_ops(2+rnd()%8);
  if(rnd()%2){ gen_cmd(0x11); }                                    // (op 0x11 mid list)
  { uint8_t*c=dlw; memset(c,0,8); c[0]=2; *(uint8_t**)(c+4)=sub+8; dlw+=8; }
  gen_ops(1+rnd()%5);
  *dlw++=0xff; *(uint8_t**)b0=b1;
  dlw=b1+8; gen_ops(1+rnd()%6);
  { uint8_t*c=dlw; memset(c,0,8); c[0]=2; *(uint8_t**)(c+4)=sub+8; dlw+=8; }
  if(rnd()%3==0){ uint8_t*c=dlw; memset(c,0,8); c[0]=1; *(uint8_t**)(c+4)=tgt+8; dlw+=8; } else *dlw++=0;
  return b0+8; }
static void run2(uint32_t seed,int steps,uint64_t*dig){
  rs=seed; setup(seed); install_exec_stubs(); shade_n=4;
  GlideTexture* tx[4];
  for(int i=0;i<4;i++){ tx[i]=h_malloc(0x7c,0); memset(tx[i],0,0x7c); tx[i]->flags=rnd(); tx[i]->numLods=1+rnd()%4; tx[i]->splitTmu=rnd()%3==0; tx[i]->sScale=frnd(1,200); tx[i]->tScale=frnd(1,200);
    for(int k=0;k<2;k++){ if(rnd()%4){ GlideTexBlock* bk=h_malloc(0x1c,0); memset(bk,0,0x1c); bk->start=rnd()*16; tx[i]->tmuBlock[k]=bk; } }
    for(int k=0;k<10;k++) ((uint32_t*)((uint8_t*)tx[i]+0x30))[k]=rnd(); ((GlideTexture**)0x732500)[i]=tx[i]; }
  for(int m=0;m<8;m++){ memset(material(m),0,0x24); *(uint16_t*)(material(m)+2)=rnd()%4; }
  *(int16_t*)0x7907e6=*(int16_t*)0x7907e2+*(int16_t*)0x7907e4+rnd()%40; g_glideViewMatrixPtr=newmat(); g_glideNumTmus=1+rnd()%2; g_glideBorderTop=rnd()%3?0:rnd()%40; g_glideBorderBottom=rnd()%3?0:rnd()%40;
  for(int st=0; st<steps; st++){
    if(getenv("DBG")) fprintf(stderr,"seed %u step %d hon %d\n",seed,st,hon);
    uint8_t* dl=build_dl(); nops[0]++;
    if(getenv("DIRECT")){ int k=strtol(getenv("DIRECT"),0,16); fprintf(stderr,"direct %x lighting %d flags %x idx %d %d %d\n",k,g_glideLightingOn,*(uint32_t*)(dl+4),((uint16_t*)(dl+8))[0],((uint16_t*)(dl+8))[1],((uint16_t*)(dl+8))[2]); ((void(__fastcall*)(uint8_t*))k)(dl); fprintf(stderr,"direct ok\n"); }
    if(getenv("DBG")) fprintf(stderr,"  exec dl %p first op %02x\n",dl,dl[0]);
    uint8_t r=oExec(dl); mix(r); if(getenv("DBG")) fprintf(stderr,"  exec done\n");
    dig[st]=digest(); }
  dig[steps]=digest(); }
int main(int c,char**v){ h_init(); softassert=0; int seeds=c>1?atoi(v[1]):200, steps=c>2?atoi(v[2]):6;
  Snap s0=snap(); int bad=0; uint64_t*dO=malloc(8*(steps+2)),*dN=malloc(8*(steps+2));
  for(int sd=0; sd<seeds; sd++){ uint32_t seed=sd*7919+3; setcw(0x27f);
    restore(s0); hooks_off(); run2(seed,steps,dO); Snap o=snap(); restore(s0); hooks_on(); gcounting=1; run2(seed,steps,dN); gcounting=0; hooks_off();
    int first=-1; for(int i=0;i<=steps;i++) if(dO[i]!=dN[i]){ first=i; break; }
    int d=cmp(o,0,2); if(first>=0||d){ bad++; if(bad<6) printf("BAD seed %u: first diff at step %d, final mem diffs %d\n",seed,first,d); }
    free(o.g); free(o.a); }
  printf("hooks %d\n",nhk);
  printf("calls: color %ld tri %ld poly %ld polylist %ld planar %ld shade %ld clip %ld texsrc %ld texcomb %ld light(add) %ld bind %ld\n",gcnt[30],gcnt[31],gcnt[32],gcnt[33],gcnt[34],gcnt[35],gcnt[40],gcnt[55],gcnt[57],gcnt[66],gcnt[61]);
  printf("%d seeds x %d steps, %d bad\n",seeds,steps,bad); return bad!=0; }
