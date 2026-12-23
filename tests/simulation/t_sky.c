// sky.c on the real sky, moon and cloud files: Sky_Handler (create, draws, destroy) with all the functions
// below it, plus Sky_AddClearRects alone on random views. Arg: seeds per level (default 4).
//   tests/simulation/run.sh t_sky 4
#include "h.h"
#include "files.h"
#include "world/sky.c"
f32 __stdcall Math_Atan2(f32 p,f32 q){ return ((f32(__stdcall*)(f32,f32))0x00568130)(p,q); }
typedef struct{ s32(__cdecl*handler)(GameObj*,s16,void*); void(__cdecl*rects)(DrawMsgArgs*,SkyVars*,ObjFrame*);}Api;
static Api O={(void*)0x4cc990,(void*)0x4ceb01},N={Sky_Handler,Sky_AddClearRects};
static long ncloud,nfull,nbranch[5];
static void rotation(f32*m,float y,float p,float r){ float cy=cosf(y),sy=sinf(y),cp=cosf(p),sp=sinf(p),cr=cosf(r),sr=sinf(r);
  f32 A[9]={cy,sy*sp,sy*cp, 0,cp,-sp, -sy,cy*sp,cy*cp}; for(int i=0;i<3;i++){ m[i*3]=A[i*3]*cr+A[i*3+1]*sr; m[i*3+1]=-A[i*3]*sr+A[i*3+1]*cr; m[i*3+2]=A[i*3+2]; } }
static void run(Api*a,int lev,uint32_t seed,int steps){ rs=seed*977+lev; h_rs=seed; H=1; matn=0; ncloud=0; memset(nbranch,0,sizeof nbranch);
  int menu=seed%4==3; g_CurrentLevelId=lev; g_GameInfo.level=lev; g_InFrontend=menu; g_MedalCutscene=menu&&seed%8==3; *(u32*)0x7051f0=4;
  ((void(__cdecl*)(void))0x46f820)();                         // Model_InitSystem
  *(u32*)0x703f88=rnd()*257u;
  f32*sun=h_malloc(0x40,0); for(int i=0;i<16;i++)sun[i]=frnd(-1,1); if(seed%3==0)sun[4]=0; *(void**)0x703fe8=sun;
  u8*cam=h_malloc(0x100,0); memset(cam,0,0x100); g_ViewCamera=(void*)cam; f32*m=(f32*)(cam+0x28);
  HalView*v=h_malloc(0x100,0); memset(v,0,0x100); HalNode*root=h_malloc(0x4c,0); memset(root,0,0x4c);
  HalNode**head=h_malloc(16,0); ClearRectList*cl=h_malloc(sizeof*cl,0); cl->rects=h_malloc(0x100,0); DrawMsgArgs*msg=h_malloc(0x50,0);
  memset(msg,0,0x50); msg->view=v; msg->drawList[VPLIST_FIRST]=head; msg->clear=cl;
  GameObj*ob=h_malloc(sizeof*ob,0); memset(ob,0,sizeof*ob);
  mix32(a->handler(ob,1,0)); mix32(a->handler(ob,3,0)); SkyVars*sv=ob->data;
  float x=frnd(-300,300),y=frnd(-5,40),z=frnd(-300,300); static const int res[4][2]={{640,480},{800,600},{512,384},{1024,768}};
  for(int s=0;s<steps;s++){ const int*q=res[rnd()%4]; *(u16*)0x5f88aa=q[0]; *(u16*)0x5f88ac=q[1];
    v->width=q[0]; v->height=q[1]-(rnd()%3)*20; v->centerX=q[0]/2; v->centerY=v->height/2+rnd()%20; v->fovDeg=rnd()%2?65.0f:frnd(30,90); v->zNear=0.1f; v->zFar=frnd(40,140); if(rnd()%6==0){ v->fovDeg=176; v->zFar=400; }
    *(s16*)0x7907e0=q[0]; *(s16*)0x7907e6=q[1]; *(f32*)0x7907e8=4/3.0f;
    float step=rnd()%6==0?80:4; x+=frnd(-step,step); y+=frnd(-2,2); z+=frnd(-step,step);
    float p=frnd(-0.6f,0.6f); int k=rnd()%10; if(k==0)p=frnd(-1.6f,1.6f); if(k==1)p=1.5707963f; if(k==2)p=0;
    float r=rnd()%3==0?frnd(-3.2f,3.2f):rnd()%2?frnd(-0.5f,0.5f):0;
    rotation(m,frnd(-3.2f,3.2f),p,r); m[9]=x;m[10]=y;m[11]=z;
    ((void(__fastcall*)(void*,void*))0x568400)((u8*)v+0x2c,m);      // view matrix: inverse of the camera's
    if(rnd()%10==0){ memset(&v->matrix,0,48); ((f32*)v)[22]=10; }        // everything in view: the 50 cloud limit
    *head=rnd()%4?root:NULL; cl->count=rnd()%5;
    mix32(a->handler(ob,4,msg)); u32 n0=cl->count;
    HalNode*n=*head; int c=0; for(int g=0;n&&g<60;g++,n=n->next){ mix(n,sizeof*n); mix32((u32)n); if(sv->clouds&&n>=sv->clouds->nodes&&n<sv->clouds->nodes+50)c++; } ncloud+=c; nfull+=c==50;
    // once more with an unrelated view matrix: every branch of the clear rectangles
    ObjFrame f; ((void(__cdecl*)(void*,void*))0x46f44c)(&f,m); f32*vm=(f32*)v+11; if(rnd()%2){ rotation(vm,frnd(-3,3),frnd(-1,1),frnd(-3.2f,3.2f)); vm[9]=frnd(-20,20);vm[10]=frnd(-20,20);vm[11]=frnd(-20,20); if(rnd()%8==0){vm[3]=vm[4]=0;} }
    ClearRect*R=&cl->rects[cl->count]; s32 c0=cl->count; a->rects(msg,sv,&f); if(cl->count==c0)nbranch[0]++; else if(R[0].x1==v->width-1&&R[1].x0==0&&R[1].x1!=v->width-1)nbranch[R[0].y0==(u16)(v->centerY-v->height/2)?2:1]++; else nbranch[R[0].x0==0?3:4]++;
    mix(cl->rects,0x100); mix32(cl->count); }
  mix32(a->handler(ob,2,0)); }
int main(int ac,char**av){ h_init(); h_files(); softassert=0; h_garbage(); Snap s0=snap(); int bad=0,tot=0,ns=ac>1?atoi(av[1]):4; long br[5]={0},cl=0;
 for(int cw=0;cw<2;cw++)for(int lev=0;lev<20;lev++)for(int sd=1;sd<=ns;sd++){ setcw(cw?0x7f:0x27f);
   if(lev==0x13&&sd%4!=3)continue;                                   // sky_j exists only as the frontend's sky_0
   restore(s0); run(&O,lev,sd,80); uint32_t h=H; long c=ncloud; Snap o=snap(); restore(s0); run(&N,lev,sd,80);
   printf("cw%d lev%d seed%d %s clouds %ld/%ld rects %ld %ld %ld %ld %ld",cw,lev,sd,h==H?"ok":"HASH",c,ncloud,nbranch[0],nbranch[1],nbranch[2],nbranch[3],nbranch[4]); int d=cmp(o,0,6); tot++; bad+=d||h!=H; fflush(stdout); free(o.g);free(o.a); cl+=c; for(int i=0;i<5;i++)br[i]+=nbranch[i]; }
 printf("tot %d bad %d; %ld clouds, all 50 nodes used in %ld frames; rects: none %ld upright %ld upside down %ld ground left %ld right %ld\n",tot,bad,cl,nfull,br[0],br[1],br[2],br[3],br[4]); return bad!=0; }
