// Differential test of the simple control class procs (win_ctrl.c): random messages with random class records,
// original code vs our C hooked over it, comparing returned values, every service / drawing call and the memory
// after each message. Run: tools/fett/diff/run.sh t_ctl [cases] [msgs]
#include "ctl.h"
#include "Libs/insane/source/window/winobj.c"
#include "Libs/insane/source/window/window.c"
#include "Libs/insane/source/window/win_ctrl.c"
#include "Libs/insane/source/window/win_field.c"
#include "Libs/insane/source/window/win_choice.c"
#include "Libs/insane/source/window/win_palette.c"
#include "Libs/insane/source/window/win_radio.c"
#include "Libs/insane/source/window/win_scroll.c"

typedef struct Class { const char*name; u32 proc; int size; void(*init)(GuiWindow*); int nmsg; int msgs[16]; void(*fill)(GuiWindow*,int,s32*,s32*); } Class;
static void init_button(GuiWindow*w){ GuiButtonCtl*c=w->classData; c->kind=rnd()%5==0?rnd():(rnd()%2?0x14:0x15); c->notify=rnd()%3?t_notify2:0; c->flags=rnd()&(0x10|0x10000|2|4|rnd()); c->flags&=~0x300000u; c->flags|=rnd()%2?0x10:0; c->cookie=rnd();
  c->colors=rcolors(); c->text=rstr(); c->key=rnd()%3?(rnd()%4==0?(0x2000|'f'):'f'+rnd()%3):0; c->underX=rnd()%3?-1:rnd()%30; c->underY=rnd()%20; c->underW=rnd()%12; }
static void init_frame(GuiWindow*w){ GuiFrameCtl*c=w->classData; c->kind=rnd()%2?0x6f:(rnd()%100); c->colors=rcolors(); c->lightIdx=rnd()%8; c->midIdx=rnd()%8; c->darkIdx=rnd()%8; c->notify=rnd()%4?0:t_notify2; }
static void init_picture(GuiWindow*w){ GuiPictureCtl*c=w->classData; c->kind=rnd(); c->flags=rnd(); c->colors=rcolors(); c->text=rstr(); c->fgIdx=rnd()%8; c->bgIdx=rnd()%8; c->textFlags=rnd()%8==0?rnd():rnd()%4; c->x0=rc(); c->y0=rc(); }
static void init_dialog(GuiWindow*w){ GuiDialogCtl*c=w->classData; c->kind=rnd(); c->notify=rnd()%3?t_notify2:0; c->flags=rnd(); c->cookie=rnd(); c->colors=rcolors(); c->title=rnd()%4?rstr():0; c->titleTextH=rnd()%20; c->titleBarH=rnd()%30+5; c->borderBottom=rnd()%8; c->borderLeft=rnd()%8; c->borderRight=rnd()%8; c->closeButton=0; }

static const char* fpool[]={"","abc","Hello","12","-5","3.14","x-y.z","-","HELLO world","0.5.1","ABC123"};
static void init_field(GuiWindow*w){ GuiFieldCtl*c=w->classData; c->kind=rnd(); c->notify=rnd()%3?t_notify2:0; c->flags=(rnd()%4==0?0:rnd())&(0x10|0x10000|0x20000|0x40000|0x80000|0x100000|0x200000|rnd()%2); if(rnd()%2) c->flags&=0x10|0x1;
  c->cookie=rnd(); c->colors=rcolors(); c->maxLen=rnd()%14+1; const char*t=fpool[rnd()%(sizeof fpool/sizeof*fpool)]; if((int)strlen(t)>c->maxLen) t=""; strcpy(c->text,t);
  int len=strlen(t); c->caret=rnd()%5==0?-1-(int)(rnd()%3):(int)(rnd()%(len+1)); c->textX=(int)(rnd()%60)-20; c->focused=rnd()%3!=0; }
static const char* ipool[]={"Alpha","Beta","Gamma","Delta","Epsilon is long"};
static const char* ipool2[]={"Alpha",">Sub one",">Sub two",">>Deep",">>Deeper","Beta",">Sub b","Gamma","Delta"};
static void init_choice(GuiWindow*w){ GuiChoiceCtl*c=w->classData; c->kind=rnd()%4==0?rnd():0x1f; c->notify=rnd()%3?t_notify2:0; c->flags=rnd()&0x10; c->cookie=rnd(); c->colors=rcolors();
  int n=rnd()%7; const char**it=h_malloc(8*sizeof(char*),0); s32*keys=h_malloc(8*4,0); int sub=rnd()%2; for(int i=0;i<n;i++){ it[i]=sub?ipool2[(rnd()%(sizeof ipool2/sizeof*ipool2))]:ipool[rnd()%5]; keys[i]=rnd()%2?'a'+rnd()%4:0; }
  if(sub&&n>0&&rnd()%2) it[0]=ipool2[0]; c->items=it; c->count=n; c->keys=rnd()%3?keys:0; c->itemH=8+rnd()%10; Win_Create(&c->button,w,0,0,10,10,rnd()%3?t_proc2:0,0,0,0,0); c->selected=(int)(rnd()%(n+3))-1; c->buttonW=rnd()%30; }
// keyboard driven popup menu: well formed nested menus; the entries next to the list are valid strings because the original's
// search loops read items[-1] and items[count]. Random root sizes make the menu open down, up, clamped, left and right.
static void init_menukeys(GuiWindow*w){ init_choice(w); GuiChoiceCtl*c=w->classData; const char**it=h_malloc(16*sizeof(char*),0); static const char* edge[]={"Edge",">Edge"}; for(int i=0;i<16;i++) it[i]=edge[rnd()%2]; it++;
  int n=1+rnd()%9,d=0; for(int i=0;i<n;i++){ static const char* lv[3][3]={{"Alpha","Beta","Gamma is long"},{">Sub one",">Sub two",">S"},{">>Deep",">>Deeper",">>D"}}; it[i]=lv[d][rnd()%3]; d=rnd()%3==0?(d<2?d+1:d):(rnd()%2?d:(int)(rnd()%(d+1))); }
  c->items=it; c->count=n; c->selected=-1; g_guiRoot->surfaceRect.h=30+rnd()%450; g_guiRoot->surfaceRect.w=60+rnd()%580; }
static void init_palette(GuiWindow*w){ GuiPaletteCtl*c=w->classData; c->kind=rnd(); c->notify=rnd()%3?t_notify2:0; c->flags=rnd()&0x10; c->cookie=rnd();
  u8*col=h_malloc(256,0); for(int i=0;i<256;i++) col[i]=rnd()%64; c->colors=(GuiColors*)col; c->first=rnd()%3==0?rnd()%40:0; c->count=rnd()%3==0?rnd()%300:(rnd()%2?256-c->first:rnd()%100);
  if(c->first+c->count>256) c->count=256-c->first; /* more would run past inlineMarks into the cell sizes: both versions divide by 0 */ c->maxMarked=rnd()%2?1:rnd()%6; for(int i=0;i<256;i++) c->inlineMarks[i]=rnd()%5==0; c->marks=rnd()%3?c->inlineMarks+c->first:c->inlineMarks; c->cellW=rnd()%3==0?1+rnd()%8:8+rnd()%12; c->cellH=rnd()%3==0?1+rnd()%8:8+rnd()%12; c->gridX=rnd()%20; c->gridY=rnd()%20; }
static void init_radio(GuiWindow*w){ GuiRadioGroupCtl*c=w->classData; c->kind=rnd(); c->notify=rnd()%3?t_notify2:0; c->flags=rnd()&(0x10|2|rnd()%2); c->cookie=rnd(); c->colors=rcolors(); c->title=rnd()%4?rstr():0;
  int n=1+rnd()%5; const char**it=h_malloc(8*sizeof(char*),0); for(int i=0;i<n;i++) it[i]=ipool[rnd()%5]; c->items=it; c->count=n; c->selected=(int)(rnd()%(n+2))-1; c->titleH=rnd()%16; c->headerH=rnd()%24+1;
  c->frameX=rnd()%6; c->frameY=rnd()%30; c->frameW=rnd()%100; c->frameH=rnd()%100; c->boxX=rnd()%10; c->boxY=rnd()%30; c->boxW=rnd()%3==0?rnd()%14:5+rnd()%12; c->boxH=rnd()%3==0?rnd()%14:5+rnd()%12; c->rowH=rnd()%3==0?0:rnd()%25; }
static void fill_field(GuiWindow*w,int msg,s32*a,s32*p){ static const int keys[]={0x147,0x14f,0x14b,0x14d,8,0x153,0x14c,0x148,0x1b,0x7f,0x1ff,0x100,0x20,'a','z','A','Z','0','9','-','.','x','M',0xe9,0x1f,0x300};
  switch(msg){ case 0: p[0]=(s32)rrect(); p[1]=rnd()%8; break; case 3: p[0]=keys[rnd()%(sizeof keys/sizeof*keys)]; break;
   case 1: p[0]=w->screenRect.x+(s32)(rnd()%(w->screenRect.w+10))-15; p[1]=rnd(); p[2]=rnd()%2; p[3]=rnd()%2; break;
   case 0xb: *a=rnd()%3?0x17:rnd()%0x20; p[0]=(s32)fpool[rnd()%(sizeof fpool/sizeof*fpool)]; break; case 0xc: p[0]=(s32)h_malloc(64,0); break; } }
static void fill_choice(GuiWindow*w,int msg,s32*a,s32*p){ switch(msg){ case 0: p[0]=(s32)rrect(); p[1]=rnd()%8; break; case 0xb: *a=rnd()%4==0?rnd()%0x20:(rnd()%2?0x13:0x14); p[0]=(int)(rnd()%8)-2; break; } }
static void fill_choicebtn(GuiWindow*w,int msg,s32*a,s32*p){ switch(msg){ case 1: p[0]=rnd()%2; break; case 5: p[0]=rnd()%3==0; break; case 3: p[0]=rnd()%3==0?0:(rnd()%2?'a'+rnd()%4:rnd()%300); break; } }
static void fill_menukeys(GuiWindow*w,int msg,s32*a,s32*p){ p[0]=0; }
static void fill_palette(GuiWindow*w,int msg,s32*a,s32*p){ switch(msg){ case 0: p[0]=(s32)rrect(); p[1]=rnd()%8; break; case 4: { InsaneRect*r=rrect(); if(rnd()%3==0){r->w=rnd()%40;r->h=rnd()%40;} p[1]=(s32)r; } break;
   case 1: { GuiPaletteCtl*c=w->classData; p[0]=w->screenRect.x+c->gridX+(s32)(rnd()%(c->cellW*17+3))-5; p[1]=w->screenRect.y+c->gridY+(s32)(rnd()%(c->cellH*17+3))-5; p[2]=rnd()%4; p[3]=0; } break; } }
static void fill_radio(GuiWindow*w,int msg,s32*a,s32*p){ switch(msg){ case 0: p[0]=(s32)rrect(); p[1]=rnd()%8; break; case 4: { InsaneRect*r=rrect(); p[1]=(s32)r; } break;
   case 1: { GuiRadioGroupCtl*c=w->classData; p[0]=w->screenRect.x+c->boxX+(s32)(rnd()%(u32)(abs(c->boxW)+6))-2; p[1]=w->screenRect.y+c->boxY+(s32)(rnd()%(u32)(abs(c->boxH)+abs(c->rowH)*(abs(c->count)+1)+4))-2; } break; case 0xb: *a=rnd()%2?0x15:rnd()%0x20; p[0]=(int)(rnd()%7)-1; p[1]=1+rnd()%6; break; } }
// scroll bar: valid geometry comes from a first paint (the class proc stores the rectangles); the size is sometimes tiny
static void init_scroll(GuiWindow*w){ DlgScrollCtl*c=w->classData; c->kind=rnd()%8==0?rnd():(rnd()%2?0x28:0x29); c->notify=rnd()%3?t_notify2:0; c->flags=rnd()&0x10; c->cookie=rnd(); c->colors=rcolors();
  c->range=rnd()%6==0?0:rnd()%20==0?-(int)(1+rnd()%20):(rnd()%2?(int)(rnd()%20):(int)(rnd()%300)); c->value=rnd()%5==0?(int)(rnd()%(2*abs(c->range)+3))-1:(c->range>0?(int)(rnd()%(c->range+1)):0); c->pageDen=rnd()%5==0?0:1+rnd()%40; c->pageNum=rnd()%5==0?(int)(rnd()%80):(int)(rnd()%(c->pageDen+1)); c->step=rnd()%6==0?(int)(rnd()%100)-50:rnd()%12;
  if(rnd()%3==0){ w->surfaceRect.w=1+rnd()%50; w->surfaceRect.h=1+rnd()%50; } c->thumbPressed=rnd()%8==0; c->arrow1Pressed=rnd()%8==0; c->arrow2Pressed=rnd()%8==0;
  { GuiNotifyFn sn=c->notify; c->notify=0; w->proc(w,0,0,0,0,0,0,0); c->notify=sn; } c->thumbPressed=rnd()%8==0; }
static void fill_scroll(GuiWindow*w,int msg,s32*a,s32*p){ DlgScrollCtl*c=w->classData; switch(msg){ case 0: p[0]=rnd()%3?(s32)rrect():0; p[1]=rnd()%8; break;
   case 1: { InsaneRect*r[4]={&c->thumb,&c->track,&c->arrow1,&c->arrow2}; InsaneRect*q=r[rnd()%4]; p[0]=w->screenRect.x-w->surfaceRect.x+q->x+(s32)(rnd()%(u32)(abs(q->w)+3))-1; p[1]=w->screenRect.y-w->surfaceRect.y+q->y+(s32)(rnd()%(u32)(abs(q->h)+3))-1; if(p[0]<-5000||p[0]>5000) p[0]=rnd()%100; if(p[1]<-5000||p[1]>5000) p[1]=rnd()%100; p[2]=rnd()%6!=0; p[3]=rnd()%2; } break;
   case 0xb: *a=rnd()%5==0?rnd()%0x20:0xf+rnd()%3; p[0]=rnd()%3?(int)(rnd()%250):(int)(rnd()%5000)-100; p[1]=rnd()%5==0?0:(int)(rnd()%250); break; } }
static Class classes[]={
 {"button",0x564e23,0x28,init_button,9,{0,0,1,3,4,0xb,0xb,2,9}},
 {"frame",0x564739,0x24,init_frame,3,{0,0,3}},
 {"picture",0x564a99,0x2c,init_picture,4,{0,4,4,2}},
 {"dialog",0x565f4f,0x30,init_dialog,8,{0,0,1,1,1,0xe,5,4}},
 {"dialogclose",0x566112,0x30,init_dialog,3,{5,0xa,0xa}},
 {"field",0x5616b6,0x40,init_field,8,{0,1,3,3,3,0xb,0xc,0xe},fill_field},
 {"choice",0x562486,0x30,init_choice,3,{0,0xb,0xb},fill_choice},
 {"choicebutton",0x562740,0x30,init_choice,5,{1,5,3,3,0xa},fill_choicebtn},
 {"menukeys",0x562740,0x30,init_menukeys,1,{5},fill_menukeys},
 {"palette",0x563388,0x134,init_palette,4,{0,1,1,4},fill_palette},
 {"radio",0x563f3b,0x58,init_radio,5,{0,1,1,4,0xb},fill_radio},
 {"scrollbar",0x55dc3a,0x74,init_scroll,8,{0,1,1,1,1,0xb,0xb,0xb},fill_scroll},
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
  rs=seed; acc=1; arrowMode=cl->fill==fill_menukeys; mouseCalls=0; ctl_services();
  GuiWindow*root; Win_Create((GuiWindow**)0x72b52c,0,0,0,640,480,0,0,1,0,0); root=g_guiRoot;
  GuiWindow*par=0; Win_Create(&par,root,rnd()%100,rnd()%100,200+rnd()%200,150+rnd()%200,t_proc2,0,0,0,0);
  GuiWindow*w=0; u32 f=GWF_IN_PARENT*(rnd()%2)|(rnd()%2?GWF_IN_CLIENT:0);
  s32 e=Win_Create(&w,par,rnd()%100,rnd()%100,20+rnd()%150,10+rnd()%100,cl->proc==0x566112?t_proc2:(cl->proc==0x562740?origproc(0x562486):origproc(cl->proc)),rnd(),f,0,cl->size); mix(e);
  if(rnd()%2) Win_SetMargins(par,rnd()%8,rnd()%8,rnd()%8,rnd()%8);
  cl->init(w); if(rnd()%3==0) Win_ActivatePrevious(w);
  for(int i=0;i<nm;i++){ int msg=cl->msgs[rnd()%cl->nmsg]; if(rnd()%12==0) msg=rnd()%0x11; s32 a,p[4]; if(cl->fill){ *&a=rnd()%4==0?rnd():0; for(int q=0;q<4;q++) p[q]=rnd()%3?rnd()%300:rnd(); cl->fill(w,msg,&a,p);} else fill_msg(w,msg,&a,p);
    s32 r; if(cl->proc==0x562740){ GuiChoiceCtl*cc=w->classData; GuiWindow*b=cc->button; r=((GuiWinProc)cl->proc)(b,msg,a,(s32)w,p[0],p[1],p[2],p[3]); }
    else if(cl->proc==0x566112){ GuiWindow*b=0; Win_Create(&b,par,rnd()%50,rnd()%50,10+rnd()%30,10+rnd()%30,0,0,0,0,0); r=((GuiWinProc)cl->proc)(b,msg,a,(s32)w,p[0],p[1],p[2],p[3]); }
    else r=w->proc(w,msg,a,rnd(),p[0],p[1],p[2],p[3]);
    /* the scroll bar only lays out its rectangles when painted; the original divides by 0 in a drag when a page change left them stale (the game repaints at once) */
    if(cl->proc==0x55dc3a&&msg==0xb&&a==0x10){ DlgScrollCtl*sc=w->classData; GuiNotifyFn sn=sc->notify; sc->notify=0; w->proc(w,0,0,0,0,0,0,0); sc->notify=sn; }
    mix(r); dig[i]=digest(); }
  dig[nm]=acc; }
int main(int c,char**v){ setvbuf(stdout,0,_IOLBF,0); h_init(); softassert=0; int cases=c>1?atoi(v[1]):200, nm=c>2?atoi(v[2]):30;
  ctl_patch(); Snap s0=snap(); int bad=0,tot=0; uint64_t*dO=malloc(8*(nm+2)),*dN=malloc(8*(nm+2));
  for(int k=0;k<NCLASS;k++){ if(getenv("ONLY")&&strcmp(getenv("ONLY"),classes[k].name)) continue; int kb=0; for(int sd=0;sd<cases;sd++){ uint32_t seed=sd*7919+k*131+3+(getenv("SEED")?atoi(getenv("SEED")):0); setcw(0x27f);
      restore(s0); hooks_off(); run(&classes[k],seed,nm,dO); Snap o=snap(); restore(s0); hooks_on(); counting=1; run(&classes[k],seed,nm,dN); counting=0; hooks_off();
      int first=-1; for(int i=0;i<=nm;i++) if(dO[i]!=dN[i]){ first=i; break; } int d=cmp(o,0,2); tot++;
      if(first>=0||d){ kb++; printf("BAD %s seed %u: first diff at msg %d, final mem diffs %d\n",classes[k].name,seed,first,d); if(getenv("TRACE")&&kb<=1){ trn[0]=trn[1]=0; trsel=0; restore(s0); hooks_off(); run(&classes[k],seed,first<0?nm:first+1,dO); trsel=1; restore(s0); hooks_on(); run(&classes[k],seed,first<0?nm:first+1,dN); hooks_off(); trsel=-1; trace_report(); } } free(o.g); free(o.a); }
    printf("%s: %d bad of %d cases\n",classes[k].name,kb,cases); bad+=kb; }
  printf("hooks %d; calls fill %ld/%ld hline %ld vline %ld line %ld pline %ld text %ld mouse %ld key %ld notify %ld\n",nhk,cnt[20],cnt[21],cnt[22],cnt[23],cnt[24],cnt[25],cnt[34],cnt[35],cnt[39],cnt[41]);
  printf("total %d cases x %d messages, %d bad\n",tot,nm,bad); return bad!=0; }
