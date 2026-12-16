// Differential test of the simple control class procs (win_ctrl.c): random messages with random class records,
// original code vs our C hooked over it, comparing returned values, every service / drawing call and the memory
// after each message. Run: tools/fett/diff/run.sh t_ctl [cases] [msgs]
#include "ctl.h"
#include "Libs/insane/source/window/winobj.c"
#include "Libs/insane/source/window/window.c"
#include "Libs/insane/source/window/win_ctrl.c"

typedef struct Class { const char*name; u32 proc; int size; void(*init)(GuiWindow*); int nmsg; int msgs[16]; } Class;
static void init_button(GuiWindow*w){ GuiButtonCtl*c=w->classData; c->kind=rnd()%5==0?rnd():(rnd()%2?0x14:0x15); c->notify=rnd()%3?t_notify2:0; c->flags=rnd()&(0x10|0x10000|2|4|rnd()); c->flags&=~0x300000u; c->flags|=rnd()%2?0x10:0; c->cookie=rnd();
  c->colors=rcolors(); c->text=rstr(); c->key=rnd()%3?(rnd()%4==0?(0x2000|'f'):'f'+rnd()%3):0; c->underX=rnd()%3?-1:rnd()%30; c->underY=rnd()%20; c->underW=rnd()%12; }
static void init_frame(GuiWindow*w){ GuiFrameCtl*c=w->classData; c->kind=rnd()%2?0x6f:(rnd()%100); c->colors=rcolors(); c->lightIdx=rnd()%8; c->midIdx=rnd()%8; c->darkIdx=rnd()%8; c->notify=rnd()%4?0:t_notify2; }
static void init_picture(GuiWindow*w){ GuiPictureCtl*c=w->classData; c->kind=rnd(); c->flags=rnd(); c->colors=rcolors(); c->text=rstr(); c->fgIdx=rnd()%8; c->bgIdx=rnd()%8; c->textFlags=rnd()%8==0?rnd():rnd()%4; c->x0=rc(); c->y0=rc(); }
static void init_dialog(GuiWindow*w){ GuiDialogCtl*c=w->classData; c->kind=rnd(); c->notify=rnd()%3?t_notify2:0; c->flags=rnd(); c->cookie=rnd(); c->colors=rcolors(); c->title=rnd()%4?rstr():0; c->titleTextH=rnd()%20; c->titleBarH=rnd()%30+5; c->borderBottom=rnd()%8; c->borderLeft=rnd()%8; c->borderRight=rnd()%8; c->closeButton=0; }
static Class classes[]={
 {"button",0x564e23,0x28,init_button,9,{0,0,1,3,4,0xb,0xb,2,9}},
 {"frame",0x564739,0x24,init_frame,3,{0,0,3}},
 {"picture",0x564a99,0x2c,init_picture,4,{0,4,4,2}},
 {"dialog",0x565f4f,0x30,init_dialog,8,{0,0,1,1,1,0xe,5,4}},
 {"dialogclose",0x566112,0x30,init_dialog,3,{5,0xa,0xa}},
};
#define NCLASS (int)(sizeof classes/sizeof*classes)
static void fill_msg(GuiWindow*w,int msg,s32*a,s32*p){
  *a=rnd()%4==0?rnd():0; for(int i=0;i<4;i++) p[i]=rnd()%3?rnd()%300:rnd();
  switch(msg){ case 0: p[0]=(s32)rrect(); p[1]=rnd()%8; break;
   case 1: case 2: p[0]=w->screenRect.x+(s32)(rnd()%(w->screenRect.w+10))-5; p[1]=rnd()%2?w->screenRect.y+(s32)(rnd()%30):w->screenRect.y+w->screenRect.h-(s32)(rnd()%24); p[2]=rnd()%2; p[3]=rnd()%2; break;
   case 3: { GuiButtonCtl*c=w->classData; p[0]=rnd()%2?c->key:'a'+rnd()%6; } break;
   case 4: p[0]=(s32)&w->rect; p[1]=(s32)rrect(); p[2]=(s32)w->parent; p[3]=(s32)&w->parent->rect; break;
   case 0xb: { int k=rnd()%4; *a=k==0?0x12:k==1?0x1d:k==2?0x13:rnd()%0x30; p[0]=*a==0x12?(s32)rstr():(s32)(rnd()%2); p[1]=rnd()%2?('x'|(rnd()%2?0x4000:0)):0; } break; }
}
static GuiWinProc origproc(u32 a){ return (GuiWinProc)a; }
static void run(Class*cl,uint32_t seed,int nm,uint64_t*dig){
  rs=seed; acc=1; mouseCalls=0; ctl_services();
  GuiWindow*root; Win_Create((GuiWindow**)0x72b52c,0,0,0,640,480,0,0,1,0,0); root=g_guiRoot;
  GuiWindow*par=0; Win_Create(&par,root,rnd()%100,rnd()%100,200+rnd()%200,150+rnd()%200,t_proc2,0,0,0,0);
  GuiWindow*w=0; u32 f=GWF_IN_PARENT*(rnd()%2)|(rnd()%2?GWF_IN_CLIENT:0);
  s32 e=Win_Create(&w,par,rnd()%100,rnd()%100,20+rnd()%150,10+rnd()%100,cl->proc==0x566112?t_proc2:origproc(cl->proc),rnd(),f,0,cl->size); mix(e);
  if(rnd()%2) Win_SetMargins(par,rnd()%8,rnd()%8,rnd()%8,rnd()%8);
  cl->init(w); if(rnd()%3==0) Win_ActivatePrevious(w);
  for(int i=0;i<nm;i++){ int msg=cl->msgs[rnd()%cl->nmsg]; if(rnd()%12==0) msg=rnd()%0x11; s32 a,p[4]; fill_msg(w,msg,&a,p);
    s32 r; if(cl->proc==0x566112){ GuiWindow*b=0; Win_Create(&b,par,rnd()%50,rnd()%50,10+rnd()%30,10+rnd()%30,0,0,0,0,0); r=((GuiWinProc)cl->proc)(b,msg,a,(s32)w,p[0],p[1],p[2],p[3]); }
    else r=w->proc(w,msg,a,rnd(),p[0],p[1],p[2],p[3]); mix(r); dig[i]=digest(); }
  dig[nm]=acc; }
int main(int c,char**v){ h_init(); softassert=0; int cases=c>1?atoi(v[1]):200, nm=c>2?atoi(v[2]):30;
  ctl_patch(); Snap s0=snap(); int bad=0,tot=0; uint64_t*dO=malloc(8*(nm+2)),*dN=malloc(8*(nm+2));
  for(int k=0;k<NCLASS;k++){ int kb=0; for(int sd=0;sd<cases;sd++){ uint32_t seed=sd*7919+k*131+3; setcw(0x27f);
      restore(s0); hooks_off(); run(&classes[k],seed,nm,dO); Snap o=snap(); restore(s0); hooks_on(); counting=1; run(&classes[k],seed,nm,dN); counting=0; hooks_off();
      int first=-1; for(int i=0;i<=nm;i++) if(dO[i]!=dN[i]){ first=i; break; } int d=cmp(o,0,2); tot++;
      if(first>=0||d){ kb++; printf("BAD %s seed %u: first diff at msg %d, final mem diffs %d\n",classes[k].name,seed,first,d); if(getenv("TRACE")&&kb<=1){ trn[0]=trn[1]=0; trsel=0; restore(s0); hooks_off(); run(&classes[k],seed,first<0?nm:first+1,dO); trsel=1; restore(s0); hooks_on(); run(&classes[k],seed,first<0?nm:first+1,dN); hooks_off(); trsel=-1; trace_report(); } } free(o.g); free(o.a); }
    printf("%s: %d bad of %d cases\n",classes[k].name,kb,cases); bad+=kb; }
  printf("hooks %d; calls fill %ld/%ld hline %ld vline %ld line %ld pline %ld text %ld mouse %ld key %ld notify %ld\n",nhk,cnt[20],cnt[21],cnt[22],cnt[23],cnt[24],cnt[25],cnt[34],cnt[35],cnt[39],cnt[41]);
  printf("total %d cases x %d messages, %d bad\n",tot,nm,bad); return bad!=0; }
