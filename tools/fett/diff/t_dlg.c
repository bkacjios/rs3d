// Differential test of the dialog library (dlg_value.c, dlg_files.c, the creators of win_create.c): every function is called at
// its ORIGINAL address (hooks off = original code, hooks on = our C jumped to from there) with random records, from the same
// snapshot; compared are the return values, the memory (windows, records, the 0x6cfc98 split buffers) and a hash of every
// service call. The modal dialogs the code opens (the string input dialog, run by the original code in both runs) end through
// the keyboard stub. Run: tools/fett/diff/run.sh t_dlg [cases] [calls]
#include "ctl.h"
#include "Libs/insane/source/window/dialog.h"
#include "Libs/insane/source/window/winobj.c"
#include "Libs/insane/source/window/window.c"
#include "Libs/insane/source/window/win_ctrl.c"
#include "Libs/insane/source/window/win_create.c"
#include "Libs/insane/source/window/dlg_value.c"
#include "Libs/insane/source/window/dlg_files.c"
#include "Libs/insane/source/window/win_scroll.c"
#include "Libs/insane/source/window/dialog.c"
#include "Libs/insane/source/window/gui_text.c"
s32 __cdecl Gui_PostEvent(s32 x, s32 y, s32 b, s32 k){ return ((s32(__cdecl*)(s32,s32,s32,s32))0x556C52)(x,y,b,k); } /* original event pump, not under test here */
#include "Libs/insane/source/window/dlg_main.c"
#include "Libs/insane/source/window/gui_cjk.c"
#undef g_guiFont
#define g_guiFont RE_GLOBAL(0x0072B520, TextFont *) /* gui_text.c defines it as s32 */
#include "Libs/insane/source/window/wobedit.c"
#undef F

// ---- extra services
static int kcalls, kLimit, dirSeq, ticks, endKey=0x1b, tickForce, tickForced;
static s32 __cdecl d_getkey(s32 a){ ID(38); mix(a); kcalls++; if(kcalls>kLimit+300){ puts("RUNAWAY dialog loop"); fflush(stdout); exit(2); } if(kcalls>kLimit+40) return 0x1b; if(kcalls>kLimit){ if(endKey==0xd&&rnd()%2) *(u32*)0x72b530=0; /* Enter with no focused window: PostEvent hands the key back */ return endKey; } if(rnd()%3) return 0; static const s32 ks[]={'a','1','x',8,0xd,9,0x148,0x150,'5',0x20,0x149,0x151,0x148,0x150,0xd,'o','c','y','n',0x4b,0x4d}; return ks[rnd()%21]; }
static s32 __cdecl d_keydown(s32 k){ ID(39); mix(k); return (rnd()%4)==0; }

static s32 __cdecl d_ticks(void){ ID(43); if(tickForced){ tickForced=0; ticks=tickForce; mix(ticks); return ticks; } { int k=rnd()%7; ticks+=k==0?0x91a6e:k==1?0x91a6d:k==2?0x91a6f:rnd()%0x80000; } /* the double click window is 0x91a6e: hit its edges */ mix(ticks); return ticks; }
static void __cdecl d_sleep(s32 ms){ ID(40); mix(ms); }
static void __cdecl t_drawc(TextFont*f,InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,u32 fg,u32 bg,u32 fl,s32 ch){ ID(56); mix(x); mix(y); mix(fg); mix(bg); mix(fl); mix((u8)ch); /* the real DrawChar reads only the low byte (movsx byte [ebp+0x28]) */ }
static s32 __cdecl t_drawf(TextFont*f,InsaneBitmap*b,InsaneRect*c,s32 x,s32 y,u32 fg,u32 bg,u32 fl,InsaneRect*bo,const char*fmt,...){
  ID(44); mix((u32)f); mixbmp(b); mixrect(c); mix(x); mix(y); mix(fg); mix(bg); mix(fl); mixrect(bo); mixstr(fmt);
  if(fmt&&strchr(fmt,'%')){ va_list ap; va_start(ap,fmt); mix(va_arg(ap,int)); va_end(ap); } return 5; }
static const char* names[]={"alpha.txt","Beta","gamma.dat","delta.lvl","E","a long file name here.bin","zz"};
static s32 __cdecl dir_list(const char*dir,char(*out)[64],s32 max,const char*pat,u32 fl){ ID(45); mixstr(dir); mix(max); mixstr(pat); mix(fl);
  int n=rnd()%9; if(n>max) n=max; for(int i=0;i<n;i++){ const char*s=names[rnd()%7]; strncpy(out[i],s,63); out[i][63]=0; mix(i); } return n; }
static s32 __cdecl dir_cwd(char*buf,s32 sz){ ID(46); mix(sz); strcpy(buf,"C:\\GAME\\"); return 1; }
static s32 __cdecl dir_parent(char*out,const char*path){ ID(47); mixstr(path); strcpy(out,"C:\\"); return 1; }
static s32 __cdecl dir_make(char*out,const char*cwd,const char*rel,s32 size){ ID(48); mixstr(cwd); mixstr(rel); mix(size); snprintf(out,size,"%s%.20s\\",cwd,rel); return 1; }
static s32 __cdecl dir_remove(const char*p){ ID(52); mixstr(p); return 0; }
static s32 __cdecl dir_rename(const char*a,const char*b){ ID(53); mixstr(a); mixstr(b); return 0; }
static s32 __cdecl dir_mkdir(const char*p){ ID(54); mixstr(p); return 0; }
static s32 __cdecl dir_drives(char(*out)[30],s32 max){ ID(49); mix(max); int n=rnd()%6; for(int i=0;i<n;i++) strcpy(out[i],"X:\\"+0), out[i][0]='A'+i; return n; }

// the original passes an uninitialised stack value to mouse service slots 1 / 3 / 5: its argument is not traced
static void __cdecl m_misc2(s32 a){ (void)a; ID(37); }
static void __cdecl m_s3(s32 a){ (void)a; ID(57); }
static void __cdecl m_s4(s32 a){ (void)a; ID(58); }
static void __cdecl m_s5(s32 a){ (void)a; ID(59); }
// memory comparison that accepts what differs only by the harness: pointers into the stack (the two runs have other frame
// depths) and pointers to equal strings (our string constants are not at the original addresses)
extern char __executable_start, _end;
static int isstr(u32 v,int orig){ if(orig) return v>=0x5e8000&&v<0x7e1000; return v>=(u32)&__executable_start&&v<(u32)&_end; }
static int cmp3(Snap s,int n){ int bad=0;
  for(int r=0;r<2;r++){ uint32_t*x=(uint32_t*)(r?s.a:s.g),*y=(uint32_t*)(r?ARENA:GLO); uint32_t base=r?ARENA:GLO,cnt=(r?ARENA_SZ:GHI-GLO)/4; if(r) cnt=(*brk_-ARENA+64)/4;
    for(uint32_t i=0;i<cnt;i++) if(x[i]!=y[i]){ u32 a=x[i],b=y[i];
      if(a>=0xff000000u&&a<0xffff0000u&&b>=0xff000000u&&b<0xffff0000u) continue;
      if(isstr(a,1)&&isstr(b,0)&&!strncmp((char*)a,(char*)b,63)) continue;
      if(bad++<n) printf("  diff %08x: orig %08x new %08x\n",base+i*4,a,b); } }
  printf("  %d diffs\n",bad); return bad; }
static s32 __cdecl d_bmpCreate(InsaneBitmap**out,s32 w,s32 h,s32 f){ s32 r=s_bmpCreate(out,w,h,f); InsaneBitmap*b=*out; if(w>0&&h>0&&w*h<400000){ b->bits=h_malloc(w*h,0); memset(b->bits,0,w*h); } b->bytesPerPixel=1; b->bitsPerPixel=8; b->pitch=w; return r; } /* real pixels: the text editor draws its caret straight into them */
static void __cdecl d_free(void*p,const char*f,s32 l){ ID(60); mix((u32)p); mixstr(f); mix(l); }
static s32 __cdecl d_gh(TextFont*f,const char*s){ ID(31); mix((u32)f); mixstr(s); int n=1; if(s) for(;*s;s++) n+=*s=='\n'; return 11*n; } /* one line height per line break */
static void dlg_services(void){
  ctl_services(); ((TextVtbl*)*(void**)0x72b554)->GetHeight=d_gh; ((GuiMemSvc*)*(void**)0x72b54c)->Free=d_free; ((GuiBitmapSvc*)*(void**)0x72b540)->Create=d_bmpCreate;
  { GuiMouseSvc*mo=(void*)*(void**)0x72b550; mo->slot1=m_misc2; mo->slot3=m_s3; mo->slot4=m_s4; mo->slot5=m_s5; }
  GuiKeySvc*ks=(void*)*(void**)0x72b548; ks->GetKey=d_getkey; ks->IsKeyDown=d_keydown;
  void**ts=h_malloc(0x20,0); memset(ts,0,0x20); ts[5]=d_sleep; ts[6]=d_ticks; *(void**)0x72b558=ts; ticks=1000;
  ((TextVtbl*)*(void**)0x72b554)->DrawStringF=(void*)t_drawf; ((TextVtbl*)*(void**)0x72b554)->DrawChar=(void*)t_drawc;
  DirectoryVtbl*dv=h_malloc(0x28,0); memset(dv,0,0x28); dv->List=dir_list; dv->GetCwd=dir_cwd; dv->ParentDir=dir_parent; dv->MakePath=dir_make; dv->ListDrives=(void*)dir_drives; dv->Remove=dir_remove; dv->Rename=dir_rename; ((void**)dv)[8]=dir_mkdir;
  *(void**)0x72b544=dv; *(void**)0x72b500=0; *(void**)0x72b504=0; kcalls=0; tickForced=0; kLimit=20+rnd()%40; { static const int ek[]={0x1b,0x1b,0xd,0xd,0xd,'o','o','c','y','n'}; endKey=ek[rnd()%10]; }
  memset((void*)0x6cfc98,0x5a,0x64*11);
}
// window proc of the controls the records point at: traces every message; the text copy-out asks (0xc / 0x18, 0x1a, 0x1b)
// get a number or a name
static const char* numtxt[]={"12","-7","0","abc","999999","  5x","","-1"};
// pointers into the stack differ between the runs; the arguments are strings there (the content up to the NUL, at most 63 bytes)
static void mixp(s32 v){ if((u32)v>=0xff000000u&&(u32)v<0xffff0000u){ const char*s=(const char*)v; int n=0; while(n<63&&s[n]){ mix((u8)s[n]); n++; } mix(n); } else mix(v); }
static s32 __cdecl v_proc(GuiWindow*w,s32 msg,s32 a,s32 user,s32 p1,s32 p2,s32 p3,s32 p4){
  ID(42); mix((u32)w); mix(msg); mixp(a); mix(user); if(msg!=0xc) mixp(p1); mixp(p2); mixp(p3); mixp(p4);
  if(msg==0xc&&(a==0x18||a==0x1a||a==0x1b)&&p1) strcpy((char*)p1,numtxt[rnd()%8]);
  return rnd()%3; }
static GuiWindow* mk(GuiWindow*par,int csize,GuiWinProc proc){ GuiWindow*w=0; Win_Create(&w,par,rnd()%100,rnd()%100,60+rnd()%200,30+rnd()%100,proc,0,rnd()%2?GWF_IN_PARENT:0,0,csize); return w; }
static GuiWindow *root_, *par_;
typedef s32(__cdecl*F8)(s32,s32,s32,s32,s32,s32,s32,s32);
#define CALLN(addr) ((F8)(addr))
static const char* tpool[]={"","12","A\tB\tC","one\ttwo","x%ld","Val: %ld","\t\t","a long caption without a tab at all in it, over 99 chars........................................................................................."};

// ---- per class fixtures
typedef struct Case { GuiWindow *w; void *rec; s32 a[4]; } Case;
typedef struct Class { const char *name; int noret; void (*call)(s32 *res); int nodig; } Class;

static DlgValueRow* mkrow(void){ DlgValueRow*r=h_malloc(sizeof*r,0); memset(r,0xa5,sizeof*r); r->text=tpool[rnd()%8]; r->valuePtr=h_malloc(4,0); r->value=(s32)(rnd()%200)-100; r->lo=(s32)(rnd()%100)-50; r->hi=r->lo+(s32)(rnd()%80)-10; if(rnd()%5==0) r->hi=r->lo-(s32)(rnd()%5);
  r->scroll=mk(par_,0,v_proc); r->field=mk(par_,0,v_proc); r->textH=11; r->rowH=14; r->next=rnd()%4?mk(par_,0,rnd()%5?v_proc:0):par_; return r; }
static void c_valueapply(s32*res){ DlgValueRow*r=mkrow(); CALLN(0x55abc2)((s32)r,0,0,0,0,0,0,0); mix(r->value); *res=0; }
static void c_valuefield(s32*res){ DlgValueRow*r=mkrow(); GuiWindow*w=mk(par_,0,v_proc); g_guiFocus=rnd()%3?w:r->field; s32 msg=rnd()%4?3:rnd()%12; static const s32 ks[]={9,0xd,0xa,'a',0x20,0x1b,0x148}; *res=CALLN(0x55ae7e)((s32)w,msg,rnd(),(s32)r,ks[rnd()%7],0,0,0); }
static void c_valueradio(s32*res){ DlgValueRow*r=mkrow(); static const char*many[]={"1\t2\t3\t4\t5\t6\t7\t8\t9\t10","1\t2\t3\t4\t5\t6\t7\t8\t9\t10\t11","1\t2\t3\t4\t5\t6\t7\t8\t9\t10\t11\t12\t13"}; if(rnd()%4==0) r->text=many[rnd()%3]; GuiWindow*w=mk(par_,0,v_proc); s32 msg=rnd()%2?0:(rnd()%3?5:rnd()%12); *res=CALLN(0x55ad8c)((s32)w,msg,rnd(),(s32)r,rnd()%6,0,0,0); mix(r->value); }
static s32 __cdecl lcb(InsaneBitmap*b,InsaneRect*r,s32 idx){ ID(50); mixbmp(b); mixrect(r); mix(idx); return rnd()%5; }
static DlgItem* mkitem(DlgTemplate**tp){ DlgTemplate*t=h_malloc(sizeof*t,0); memset(t,0xa5,sizeof*t); int n=1+rnd()%3; DlgItem*it=h_malloc(n*sizeof*it,0); memset(it,0xa5,n*sizeof*it);
  t->items=it; t->count=n; t->callback=rnd()%3?lcb:0; t->window=mk(par_,0,v_proc); t->window->clientSurface.x=rnd()%10; t->window->clientSurface.y=rnd()%10; t->result=0; *tp=t;
  for(int i=0;i<n;i++){ DlgItem*d=&it[i]; d->value=h_malloc(4,0); *d->value=(s32)(rnd()%100)-30; d->min=(s32)(rnd()%40)-20; d->max=d->min+rnd()%40; d->text=rnd()%5?tpool[rnd()%8]:0; d->labelX=rnd()%50; d->labelY=rnd()%50; d->owner=t; d->colors=rcolors(); d->control=mk(par_,0,v_proc); }
  return &it[rnd()%n]; }
static void c_slider(s32*res){ DlgTemplate*t; DlgItem*d=mkitem(&t); GuiWindow*w=mk(par_,0,v_proc); s32 msg=rnd()%3==0?5:(rnd()%2?0xa:rnd()%12); *res=CALLN(0x558229)((s32)w,msg,rnd(),(s32)d,rnd()%50,0,0,0); mix(t->result); mix(*d->value); }
static void c_setnumber(s32*res){ DlgTemplate*t; DlgItem*d=mkitem(&t); GuiWindow*w=mk(par_,0,v_proc); s32 msg=rnd()%5?5:rnd()%12; *res=CALLN(0x5583c2)((s32)w,msg,rnd(),(s32)d,0,0,0,0); mix(t->result); mix(*d->value); }
static const char* __cdecl lbtext(s32 i){ ID(51); mix(i); return rnd()%6?names[rnd()%7]:0; }
static void c_listbox(s32*res){ DlgListBox*l=h_malloc(sizeof*l,0); memset(l,0xa5,sizeof*l); l->selected=(s32)(rnd()%12)-2; l->first=rnd()%8; l->visible=rnd()%8; l->count=rnd()%14; l->rowH=1+rnd()%14; l->getText=rnd()%5?lbtext:0; l->colors=(u8*)rcolors(); l->window=mk(par_,0,v_proc);
  GuiWindow*w=mk(par_,0,v_proc); s32 msg=rnd()%2?0:(rnd()%2?1:rnd()%12); s32 y=w->screenRect.y+(s32)(rnd()%120)-8; *res=CALLN(0x558c88)((s32)w,msg,0,(s32)l,w->screenRect.x+rnd()%40,y,0,0); mix(l->selected); }
static DlgFileList* mkfl(GuiWindow**wout){ GuiWindow*w=0; Win_Create(&w,par_,rnd()%60,rnd()%60,100+rnd()%300,80+rnd()%200,v_proc,0,GWF_IN_PARENT*(rnd()%2),0,sizeof(DlgFileList)); DlgFileList*l=w->classData; memset(l,0,sizeof*l);
  l->notify=rnd()%3?t_notify2:0; l->flags=rnd(); l->cookie=rnd(); l->colors=rcolors(); l->vscroll=mk(par_,0,rnd()%6?v_proc:0); l->cols=1+rnd()%6; l->rows=1+rnd()%5; l->cellW=1+rnd()%30; l->cellH=1+rnd()%20;
  l->gridX=rnd()%20; l->gridY=rnd()%20; l->gridW=l->cols*l->cellW+rnd()%5; l->gridH=l->rows*l->cellH+rnd()%5; l->count=rnd()%60; l->parentEnd=l->cols; l->dirEnd=l->count<l->parentEnd?l->count:l->parentEnd+rnd()%(l->count-l->parentEnd+1);
  if(l->parentEnd>l->count) l->parentEnd=l->count; if(rnd()%6==0) l->parentEnd=0;
  l->scroll=l->count?rnd()%(l->count):0; l->selected=(s32)(rnd()%(l->count+3))-1; l->lastClick=(s32)(rnd()%(l->count+3))-1; l->lastClickTime=ticks+(s32)(rnd()%0x100000)-0x80000; if(rnd()%3==0){ static const int dd[]={0x91a6e,0x91a6d,0x91a6f,0,1,-1,0x91a70,0x91a6c}; tickForce=l->lastClickTime+dd[rnd()%8]; tickForced=1; l->lastClick=l->selected; } l->driveCount=rnd()%6; strcpy(l->path,"C:\\GAME\\");
  for(int i=0;i<l->count;i++){ strcpy(l->names[i],names[rnd()%7]); } for(int i=0;i<26;i++) strcpy(l->drives[i],"D:\\");
  DlgFileFilter*f=h_malloc(sizeof*f+4*sizeof(char*),0); f->count=4; f->selected=rnd()%4; for(int i=0;i<4;i++) f->patterns[i]=names[i]; l->filter=f; l->started=rnd()%2;
  *wout=w; return l; }
static void c_fl_scroll(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); *res=CALLN(0x55d483)((s32)w,(s32)l,0,0,0,0,0,0); mix(l->scroll); }
static void c_fl_fill(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); *res=CALLN(0x55d936)((s32)w,(s32)l,0,0,0,0,0,0); }
static void c_fl_activate(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); *res=CALLN(0x55d2a3)((s32)w,(s32)l,0,0,0,0,0,0); }
static void c_fl_click(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); s32 x=l->gridX+(s32)(rnd()%(l->gridW+10))-5+w->screenRect.x-w->surfaceRect.x, y=l->gridY+(s32)(rnd()%(l->gridH+10))-5+w->screenRect.y-w->surfaceRect.y;
  *res=CALLN(0x55d108)((s32)w,(s32)l,x,y,rnd()%4==0?0:1,rnd()%2,0,0); }
static void c_fl_key(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); static const s32 ks[]={0x148,0x149,0x14b,0x14d,0x150,0x151,0xd,0xa,0x14a,0x14c,0x14e,0x14f,0x147,0x152,'a',0,-1,0x1b,9};
  *res=CALLN(0x55cdeb)((s32)w,(s32)l,ks[rnd()%19],0,0,0,0,0); mix(l->selected); }
static void fl_vary(GuiWindow*w,DlgFileList*l){ if(rnd()%3==0){ w->surfaceRect.w=1+rnd()%80; w->surfaceRect.h=1+rnd()%80; } if(rnd()%3==0) root_->screenRect.w=rnd()%2?800+rnd()%900:100+rnd()%700; l->keysEnabled=rnd()%2; if(rnd()%4==0) l->scroll=(s32)(rnd()%(l->count+2))-1; }
static void c_fl_paint(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); fl_vary(w,l); InsaneRect*clip=rnd()%4?rrect():0; if(clip&&rnd()%3==0){ clip->x=l->gridX-(s32)(rnd()%10); clip->y=l->gridY-(s32)(rnd()%10); clip->w=rnd()%(l->gridW+20); clip->h=rnd()%(l->gridH+20); }
  *res=0; CALLN(0x55c7b0)((s32)w,(s32)l,(s32)clip,rnd()%8,0,0,0,0); mix(l->keysEnabled); mix(l->gridX); mix(l->gridY); }
static void c_fl_proc(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); fl_vary(w,l); static const s32 ms[]={0,0,0,1,1,3,3,4,4,0xb,0xb,0xb,0xc,0xc,0xe,2,5,9,0x10,0xd}; s32 msg=ms[rnd()%20]; s32 a=0,p1=rnd(),p2=rnd(),p3=rnd()%2,p4=rnd()%2; s32 user=rnd()%2?0:(rnd()%2?(s32)w:(s32)par_);
  static const s32 keys[]={0x148,0x150,0x14b,0x14d,0x149,0x151,0xd,0x147,0x14f,'a',0x1b};
  switch(msg){ case 0: p1=rnd()%4?(s32)rrect():0; p2=rnd()%8; break; case 1: p1=l->gridX+(s32)(rnd()%(l->gridW+10))-5+w->screenRect.x-w->surfaceRect.x; p2=l->gridY+(s32)(rnd()%(l->gridH+10))-5+w->screenRect.y-w->surfaceRect.y; break; case 3: p1=keys[rnd()%11]; break; case 4: p2=(s32)rrect(); if(rnd()%2){ ((InsaneRect*)p2)->w=rnd()%300; ((InsaneRect*)p2)->h=rnd()%300; } else { /* grid of 0..3 cells */ s32 um=(g_guiRoot->screenRect.w*8)/0x140, u16=um<16?16:um, u10=um<10?10:um; ((InsaneRect*)p2)->w=4+u16+8+l->cellW*(s32)(rnd()%4)+(s32)(rnd()%l->cellW); ((InsaneRect*)p2)->h=u10+u16+2+8+l->cellH*(s32)(rnd()%4)+(s32)(rnd()%l->cellH); } break;
   case 0xb: a=rnd()%4?0x16:rnd()%0x20; p1=rnd()%2?(s32)names[rnd()%7]:0; p2=rnd()%2?(s32)names[rnd()%7]:0; break; case 0xc: { a=rnd()%3==0?rnd()%0x20:(rnd()%2?0x1a:0x1b); p1=(s32)h_malloc(300,0); memset((void*)p1,'q',300); } break; }
  char*out=(char*)p1; *res=((F8)0x55c2c4)((s32)w,msg,a,user,p1,p2,p3,p4); if(msg==0xc) mixstr(out); mix(l->started); mix(l->selected); mix(l->scroll); mix(l->gridW); mix(l->gridH); mix(l->cols); mix(l->rows); }
static void c_fl_drives(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); *res=CALLN(0x55d6d2)((s32)par_,rnd()%5?5:rnd()%12,0,(s32)w,0,0,0,0); (void)l; }
static void c_fl_goto(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); *res=CALLN(0x55d7e0)((s32)par_,rnd()%5?5:rnd()%12,0,(s32)w,0,0,0,0); (void)l; }
static void c_fl_scrollnotify(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); *res=CALLN(0x55d679)((s32)par_,rnd()%5?5:rnd()%12,0,(s32)w,rnd()%20,0,0,0); (void)l; }
static void c_fl_filter(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); *res=CALLN(0x55d8a4)((s32)par_,rnd()%5?5:rnd()%12,0,(s32)w,rnd()%4,0,0,0); (void)l; }
static void c_fl_listdrives(s32*res){ GuiWindow*w; DlgFileList*l=mkfl(&w); *res=0; CALLN(0x55d911)(0,(s32)l,0,0,0,0,0,0); mix(l->driveCount); }
static void c_fl_name(s32*res){ s32*done=h_malloc(4,0); *done=0; g_dlgFileNameWin=mk(par_,0,v_proc); g_dlgFileListWin=mk(par_,0,rnd()%5?v_proc:0); s32 msg=rnd()%2?7:(rnd()%2?3:rnd()%12); static const s32 ks[]={0xd,9,'a',0x1b};
  *res=CALLN(0x55b996)((s32)par_,msg,0,(s32)done,ks[rnd()%4],0,0,0); mix(*done); }
static void c_fl_owner(s32*res){ s32*done=h_malloc(4,0); *done=0; g_dlgFileNameWin=mk(par_,0,rnd()%5?v_proc:0); g_dlgFileListWin=mk(par_,0,v_proc); s32 msg=rnd()%2?5:(rnd()%2?3:rnd()%12); static const s32 cs[]={3,0x1c,0,7};
  *res=CALLN(0x55b4ee)((s32)par_,msg,cs[rnd()%4],(s32)done,rnd()%3==0?9:'a',0,0,0); mix(*done); }

static u32 rfl(void){ static const u32 bits[]={1,0x10,0x40,0x80,0x100,0x200,0x400,0x800,0x1000,0x2000,0x4000,0x8000,0x10000}; u32 f=0; int n=rnd()%4; for(int i=0;i<n;i++) f|=bits[rnd()%13]; return f; }
typedef s32(__cdecl*F12)(s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32);
typedef s32(__cdecl*F16)(s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32);
static void c_create_scroll2(s32*res){ GuiWindow*out=0; GuiWindow*par=rnd()%5?par_:0; *res=((F16)0x55da60)(rnd()%6?(s32)&out:0,rnd()%2?0x28:0x29,(s32)par,rc(),rc(),rc(),rc(),rnd()%3?(s32)t_notify2:0,rnd(),rfl(),rnd()%3?(s32)rcolors():0,(s32)(rnd()%200)-50,(s32)(rnd()%150)-20,rnd()%20,rnd()%50,rnd()%5); mix(out!=0); }
static void c_create_filelist(s32*res){ GuiWindow*out=0; GuiWindow*par=rnd()%5?par_:0; DlgFileFilter*f=h_malloc(sizeof*f+4*sizeof(char*),0); f->count=1+rnd()%4; f->selected=rnd()%f->count; for(int i=0;i<4;i++) f->patterns[i]=names[i];
  *res=((F12)0x55ba90)(rnd()%6?(s32)&out:0,rnd()%2?0x46:rnd()%100,(s32)par,rc(),rc(),50+rnd()%500,50+rnd()%300,rnd()%3?(s32)t_notify2:0,rnd(),rfl(),rnd()%3?(s32)rcolors():0,(s32)f); mix(out!=0); }
typedef s32(__cdecl*F6)(s32,s32,s32,s32,s32,s32);
typedef s32(__cdecl*F10)(s32,s32,s32,s32,s32,s32,s32,s32,s32,s32);
typedef s32(__cdecl*F9)(s32,s32,s32,s32,s32,s32,s32,s32,s32);
static const char* ttl[]={"Title","Enter Something","A very long title text for the dialog window",""};
static const GuiColors* rcol(void){ return rnd()%3?rcolors():0; }
static const char*shortT[]={"","12","abc","Beta","zz"};
static void c_getstring(s32*res){ char*buf=h_malloc(260,0); memset(buf,'q',260); static const u32 fl[]={0,0x10000,0x200000,0x10}; *res=((F6)0x559373)((s32)rcol(),(s32)ttl[rnd()%4],8+rnd()%(rnd()%2?30:120),(s32)buf,(s32)shortT[rnd()%5],fl[rnd()%4]); mixstr(buf); }
static void c_msgbox(s32*res){ static const char*bt[]={"Yes","No","Cancel","OK","A longer button"}; const char*b1=rnd()%5?bt[rnd()%5]:0,*b2=rnd()%5?bt[rnd()%5]:0,*b3=rnd()%2?bt[rnd()%5]:0; static const char*ft[]={"Delete it?","Value %ld here","Two\nlines of text with %ld","A really long message text that needs a wide dialog box to be shown at all %ld","1\n2\n3\n4\n5\n6\n7\n8\n9 %ld","a\nb\nc\nd\ne\nf\ng\nh %ld","x\ny\nz %ld","x\ny\nz\nw %ld","x\ny\nz\nw\nv %ld","WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW %ld","l\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\nl\ne %ld"};
  *res=((F10)0x5598c0)((s32)rcol(),(s32)ttl[rnd()%4],(s32)b1,(s32)b2,(s32)b3,'y','n','c',(s32)ft[rnd()%11],(s32)(rnd()%1000)); }
static void c_chooselist(s32*res){ int n=1+rnd()%6; const char**nm=h_malloc(8*4,0); s32*ks=h_malloc(8*4,0); for(int i=0;i<n;i++){ nm[i]=names[rnd()%7]; ks[i]='a'+i; } *res=((F6)0x559eb0)((s32)rcol(),(s32)ttl[rnd()%4],n,(s32)nm,rnd()%2?(s32)ks:0,0); mix(RE_GLOBAL(0x6cfc90,s32)); }
static const char* __cdecl exText(s32 i){ ID(55); mix(i); return names[(i%7+7)%7]; }
static void c_choosex(s32*res){ s32*sel=h_malloc(4,0); *sel=(s32)(rnd()%40)-5; if(rnd()%2) *sel=rnd()%4; *res=((F6)0x5585a0)((s32)rcol(),(s32)ttl[rnd()%4],(rnd()%2?1+rnd()%8:20+rnd()%100),1+rnd()%3,(s32)sel,(s32)exText); mix(*sel); }
static void c_valuedlg(s32*res){ int n=rnd()%8==0?11:1+rnd()%3; s32*v[11]; s32 args[44]; static const char*nt[]={"Number","Another number","A very long caption for a number row"}; static const char*rt[]={"A\tB\tC\tD\tE\tF","One\tTwo\tThree\tFour\tFive\tSix"};
  for(int i=0;i<n;i++){ v[i]=h_malloc(4,0); int k=rnd()%4; if(k<2){ /* radio row: labels split on TAB, count = lo - hi + 1 <= 6 */ int lo=0; int hi=k==0?-(1+(s32)(rnd()%5)):0; args[i*4]=(s32)rt[rnd()%2]; args[i*4+2]=lo; args[i*4+3]=hi; *v[i]=rnd()%(lo-hi+1); }
    else { int lo=(s32)(rnd()%10)-5; int hi=lo+3+rnd()%50; /* a range of 1 or 2 crashes the original */ args[i*4]=(s32)nt[rnd()%3]; args[i*4+2]=lo; args[i*4+3]=hi; *v[i]=lo+rnd()%(hi-lo+1); } args[i*4+1]=(s32)v[i]; }
  if(getenv("PH")) for(int i=0;i<n;i++) fprintf(stderr," row %d: \"%s\" v=%d lo=%d hi=%d\n",i,(char*)args[i*4],*v[i],args[i*4+2],args[i*4+3]); typedef s32(__cdecl*F47)(s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32); s32 r=n==11?((F47)0x55a1f0)((s32)rcol(),(s32)ttl[rnd()%4],n,args[0],args[1],args[2],args[3],args[4],args[5],args[6],args[7],args[8],args[9],args[10],args[11],args[12],args[13],args[14],args[15],args[16],args[17],args[18],args[19],args[20],args[21],args[22],args[23],args[24],args[25],args[26],args[27],args[28],args[29],args[30],args[31],args[32],args[33],args[34],args[35],args[36],args[37],args[38],args[39],args[40],args[41],args[42],args[43]):((s32(__cdecl*)(s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32))0x55a1f0)((s32)rcol(),(s32)ttl[rnd()%4],n,args[0],args[1],args[2],args[3],args[4],args[5],args[6],args[7],args[8],args[9],args[10],args[11]); *res=r; if(getenv("RES")) fprintf(stderr,"valuedlg res=%d\n",*res); for(int i=0;i<n;i++) mix(*v[i]); }
static void c_filedlg(s32*res){ DlgFileFilter*f=h_malloc(sizeof*f+4*sizeof(char*),0); f->count=1+rnd()%4; f->selected=rnd()%f->count; for(int i=0;i<4;i++) f->patterns[i]=names[i]; char*d=h_malloc(0xd0,0),*nm=h_malloc(0x50,0); memset(d,'z',0xd0); memset(nm,'z',0x50);
  typedef s32(__cdecl*F7)(s32,s32,s32,s32,s32,s32,s32); *res=((F7)0x55af00)((s32)rcol(),(s32)ttl[rnd()%4],rnd()%4?(s32)d:0,rnd()%4?(s32)nm:0,(s32)f,rnd()%2?(s32)"C:\\GAME\\":0,rnd()%2?(s32)names[rnd()%7]:0); mixstr(d); mixstr(nm); if(getenv("RES")) fprintf(stderr,"filedlg res=%d\n",*res); }
static void c_filemenu(s32*res){ GuiWindow*lw=mk(par_,0,v_proc); *res=CALLN(0x55b5e3)((s32)par_,rnd()%6?5:rnd()%12,0,(s32)lw,rnd()%4,0,0,0); }
static DlgItem* mktpl_items(DlgTemplate*t,int n){ DlgItem*it=h_malloc(n*sizeof*it,0); memset(it,0,n*sizeof*it); t->items=it; t->count=n; static const int kinds[]={0,1,2,4,6,7,8,8,1,0,3,5};
  for(int i=0;i<n;i++){ DlgItem*d=&it[i]; d->kind=kinds[rnd()%12]; d->value=h_malloc(0x50,0); memset(d->value,0,0x50); *d->value=rnd()%5; d->min=(s32)(rnd()%10)-5; d->max=d->min+rnd()%30; if(d->kind==8){ d->max=20; strcpy((char*)d->value,tpool[rnd()%3]); }
    d->text=(rnd()%4||(d->kind!=4&&d->kind!=8))?tpool[rnd()%8]:0; d->labelX=rnd()%100; d->labelY=rnd()%100; d->x=rnd()%100; d->y=rnd()%100; d->w=40+rnd()%100; d->h=10+rnd()%30; d->flags=rnd()%3?0:0x10000;
    const char**ch=h_malloc(8*4,0); for(int q=0;q<8;q++) ch[q]=names[q%7]; d->choices=ch; d->choiceCount=1+rnd()%6; d->keys=rnd()%2?(s32*)h_malloc(8*4,0):0; d->key=rnd()%2?'a'+rnd()%4:0; }
  return it; }
static void c_run(s32*res){ DlgTemplate*t=h_malloc(sizeof*t,0); memset(t,0,sizeof*t); t->x=rnd()%100; t->y=rnd()%100; t->w=200+rnd()%300; t->h=150+rnd()%300; t->title=ttl[rnd()%4]; t->callback=rnd()%3?lcb:0; mktpl_items(t,1+rnd()%5);
  *res=((F6)0x557610)((s32)rcol(),(s32)t,0,0,0,0); mix(t->result); for(int i=0;i<t->count;i++) mix(*t->items[i].value); }
static void c_edittext(s32*res){ char**tp=h_malloc(4,0); char*buf=((GuiMemSvc*)*(void**)0x72b54c)->Alloc(120,"t",1); strcpy(buf,tpool[rnd()%3]); char*alt=rnd()%2?(char*)tpool[rnd()%6]:0; *tp=(alt==0||rnd()%5)?buf:0;
  *res=((F6)0x558f20)((s32)rcol(),(s32)ttl[rnd()%4],100,(s32)tp,(s32)alt,0); mixstr(*tp?*tp:"(null)"); mix(RE_GLOBAL(0x6cfc80,s32)); mix(RE_GLOBAL(0x6cfc84,s32)); mix(RE_GLOBAL(0x6cfc88,s32)); mix(RE_GLOBAL(0x6cfc8c,s32)); }

// ---- text editor (wobedit.c): every call creates an editor (through the creator's original address), fills it with random
// rows / cursor / selection / clipboard and then sends a burst of messages: keys (every code the handler compares, printable
// characters, odd codes), mouse down / move, paints with random clips, reshapes, get-text with a failing allocation.
static s32 __cdecl te_getkey(s32 a){ ID(38); mix(a); return rnd()%3==0?1:0; } /* pending key: the handler repaints only on every 4th */
static const char* tetext[]={"","one","one\ntwo\nthree","a\r\nb\r\n","line one is a bit longer\nsecond\n\nfourth line","\n\n","x","some text without a newline at all",
 "tab\there\n\tx\nlast"};
static void te_longline(char*buf,int n){ for(int i=0;i<n;i++) buf[i]='a'+i%26; buf[n]=0; }
static void te_fillrows(WobEditCtl*ed){ int n=ed->maxRows; memset(ed->text,0,n*256); ed->usedRows=rnd()%5==0?0:(rnd()%(n+1)); if(rnd()%6==0) ed->usedRows=n;
  for(int i=0;i<ed->usedRows;i++){ int k=rnd()%10; char*r=ed->text[i]; if(k<2) r[0]=0; else if(k<7){ int l=1+rnd()%30; for(int q=0;q<l;q++) r[q]=rnd()%6==0?' ':'a'+rnd()%26; r[l]=0; } else if(k==7) te_longline(r,250+rnd()%6); else if(k==8) te_longline(r,60+rnd()%100); else { strcpy(r,"tail"); } } }
static void te_clip(void){ if(rnd()%3==0){ RE_GLOBAL(0x72b538,char*)=0; RE_GLOBAL(0x72b53c,s32)=0; return; } int n=1+rnd()%3; char*cl=h_malloc(n*256,0); memset(cl,0,n*256); for(int i=0;i<n;i++){ int l=rnd()%40; for(int q=0;q<l;q++) cl[i*256+q]='A'+rnd()%26; } RE_GLOBAL(0x72b538,char*)=cl; RE_GLOBAL(0x72b53c,s32)=rnd()%4==0?0:n; }
/* The rows are 256 bytes each and the original does not stop the cursor at the last row: the tests keep it inside (a view of at most 7
   rows over at least 10 rows, or 2..3 rows seen through 1..2) and skip keys that would push it out, so no run writes past the record. */
static int teTiny;
static GuiWindow* te_make(WobEditCtl**edp,int random){ GuiWindow*w=0; teTiny=rnd()%6==0; int maxRows=teTiny?3+rnd()%2:10+rnd()%30; const char*txt=rnd()%4?tetext[rnd()%9]:0; char*big=0;
  if(rnd()%8==0){ int n=maxRows+2+rnd()%3; big=h_malloc(n*40,0); big[0]=0; for(int i=0;i<n;i++){ strcat(big,"row"); char tmp[8]; sprintf(tmp,"%d\n",i); strcat(big,tmp); } txt=big; } if(rnd()%10==0){ big=h_malloc(700,0); te_longline(big,300+rnd()%300); strcat(big,"\nnext"); txt=big; }
  int sw=rnd()%8==0?30+rnd()%60:130+rnd()%350, sh=teTiny?40+rnd()%11:40+rnd()%71;
  s32 r=((s32(__cdecl*)(s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32))0x55eb00)((s32)&w,0x3c,(s32)par_,rnd()%50,rnd()%50,sw,sh,rnd()%3?(s32)t_notify2:0,rnd(),(rnd()%2?1:0)|(rnd()%3==0?0x10:0)|(rnd()%6==0?0x4000:0),rnd()%3?(s32)rcolors():0,(s32)txt,maxRows); mix(r);
  WobEditCtl*ed=w->classData; *edp=ed; if(random){ te_fillrows(ed); int maxx=ed->cols>1?ed->cols-1:0; ed->scrollY=rnd()%3==0?0:(rnd()%(ed->usedRows+1)); if(ed->scrollY+ed->rows+1>ed->maxRows) ed->scrollY=ed->maxRows>ed->rows+1?ed->maxRows-ed->rows-1:0; ed->curY=ed->rows>0?rnd()%ed->rows:0; if(ed->scrollY+ed->curY>=ed->maxRows) ed->curY=0;
    ed->scrollX=rnd()%3==0?rnd()%80:0; ed->curX=rnd()%(maxx+1); ed->anchorX=rnd()%2?ed->scrollX+ed->curX:rnd()%60; ed->anchorY=rnd()%2?ed->scrollY+ed->curY:rnd()%(ed->maxRows); ed->focused=rnd()%4!=0; ed->inText=rnd()%2; if(rnd()%12==0){ /* right edge of the 256 columns */ ed->scrollX=ed->cols<256?256-ed->cols:0; ed->curX=ed->cols>0?ed->cols-1:0; ed->anchorX=ed->scrollX+ed->curX; } te_clip(); RE_GLOBAL(0x6d00e8,s32)=rnd()%3==0?0x147:(rnd()%3==0?0x14f:0); RE_GLOBAL(0x6d00ec,s32)=rnd()%2?RE_GLOBAL(0x6d00e8,s32):0; RE_GLOBAL(0x6d00f0,s32)=rnd()%7; }
  return w; }
static void c_te_create(s32*res){ WobEditCtl*ed; GuiWindow*w=te_make(&ed,0); *res=w!=0; mix(ed->usedRows); mix(ed->cols); mix(ed->rows); mix(ed->textX); mix(ed->textY); mix(ed->textW); mix(ed->textH); for(int i=0;i<ed->usedRows;i++) mixstr(ed->text[i]); (void)w; }
static const s32 tekeys[]={0xd,0xd,8,8,8,0x153,0x153,0x152,0x147,0x147,0x14f,0x14f,0x148,0x150,0x14b,0x14d,0x14b,0x14d,0x149,0x151,0x13b,0x144,0x145,0x146,0x14a,0x14c,0x14e,9,9,' ','a','z','Q','5','~',0x1b,0x1061,0x7f,0x200,0xfff,0x5000,0x13a,0x154,-1,0};
static void te_send(GuiWindow*w,WobEditCtl*ed,s32 msg,s32 a,s32 p1,s32 p2,s32 p3,s32 p4,s32*lastkey){ (void)lastkey; if(getenv("TEDBG")) fprintf(stderr,"msg %d p1 %d | pre sx %d sy %d cx %d cy %d anc %d,%d used %d row \"%.60s\" len %d b255 %d clip %p/%d\n",msg,p1,ed->scrollX,ed->scrollY,ed->curX,ed->curY,ed->anchorX,ed->anchorY,ed->usedRows,ed->text[ed->scrollY+ed->curY],(int)strnlen(ed->text[ed->scrollY+ed->curY],400),ed->text[ed->scrollY+ed->curY][255],RE_GLOBAL(0x72b538,char*)?0:0,RE_GLOBAL(0x72b53c,s32)); s32 r=w->proc(w,msg,a,0,p1,p2,p3,p4); mix(r); }
static void c_te_proc(s32*res){ ((GuiKeySvc*)*(void**)0x72b548)->GetKey=te_getkey; WobEditCtl*ed; GuiWindow*w=te_make(&ed,1); int lastkey=0; *res=0;
  for(int i=0;i<14;i++){ int k=rnd()%100; if(k<62){ s32 key=rnd()%4==0&&lastkey?lastkey:(rnd()%12==0?(s32)(rnd()%0x400):tekeys[rnd()%(sizeof tekeys/sizeof*tekeys)]); if((key==0xd||key==0x150||key==0x151||key==9)&&!(ed->scrollY+ed->curY+ed->rows+2<ed->maxRows)) key=0x148; if(key==0x152&&!(ed->scrollY+ed->curY+ed->rows+6<ed->maxRows)) key=0x148; lastkey=key; te_send(w,ed,3,0,key,0,0,0,0); }
    else if(k<74){ s32 x=w->screenRect.x-w->surfaceRect.x+ed->textX+(s32)(rnd()%(u32)(ed->textW>0?ed->textW+12:12))-6, y=w->screenRect.y-w->surfaceRect.y+ed->textY+(s32)(rnd()%(u32)(ed->textH>0?ed->textH+12:12))-6; te_send(w,ed,1,0,x,y,rnd()%2,rnd()%2,0); }
    else if(k<80){ s32 x=w->screenRect.x-w->surfaceRect.x+ed->textX+(s32)(rnd()%(u32)(ed->textW>0?ed->textW:1)), y=w->screenRect.y-w->surfaceRect.y+ed->textY+(s32)(rnd()%(u32)(ed->textH>0?ed->textH:1)); te_send(w,ed,2,0,x,y,rnd()%2,rnd()%2,0); }
    else if(k<90){ InsaneRect*c=rnd()%4?rrect():0; if(c&&rnd()%2){ c->x=ed->textX-(s32)(rnd()%8); c->y=ed->textY-(s32)(rnd()%8); c->w=rnd()%(ed->textW>0?ed->textW+20:20); c->h=rnd()%(ed->textH>0?ed->textH+20:20); } te_send(w,ed,0,0,(s32)c,rnd()%8,0,0,0); }
    else if(k<94){ InsaneRect*q=rrect(); q->x=rnd()%10; q->y=rnd()%10; q->w=rnd()%2?40+rnd()%300:20+rnd()%60; q->h=40+rnd()%71; if(teTiny) q->h=40+rnd()%11; if(rnd()%3) q->w=q->w<60?60:q->w; if(ed->scrollX+(q->w-26)/6+2>250) q->w=60; te_send(w,ed,4,0,(s32)w,(s32)q,0,0,0); }
    else if(k<98){ char**out=h_malloc(8,0); out[0]=(char*)0x1234; if(rnd()%3==0) allocFail=1; s32 r=w->proc(w,0xd,0,0,(s32)out,0,0,0); allocFail=0; mix(r); if(r==0) mixstr(out[0]); else mix((u32)out[0]); }
    else { s32 m=rnd()%0x12; te_send(w,ed,m==0||m==1||m==2||m==3||m==4||m==0xd?5:m,rnd()%0x20,rnd(),rnd(),rnd(),rnd(),0); } }
  *res=ed->usedRows; mix(ed->scrollX); mix(ed->scrollY); mix(ed->curX); mix(ed->curY); mix(ed->anchorX); mix(ed->anchorY); for(int i=0;i<ed->usedRows&&i<ed->maxRows;i++) mixstr(ed->text[i]); }
static void c_te_paint(s32*res){ WobEditCtl*ed; GuiWindow*w=te_make(&ed,1); if(rnd()%3==0){ w->surfaceRect.w=1+rnd()%80; w->surfaceRect.h=1+rnd()%80; } if(rnd()%4==0) root_->screenRect.w=rnd()%2?800+rnd()%900:100+rnd()%700;
  InsaneRect*c=rnd()%4?rrect():0; if(c&&rnd()%2){ c->x=ed->textX-(s32)(rnd()%8); c->y=ed->textY-(s32)(rnd()%8); c->w=rnd()%(ed->textW>0?ed->textW+20:20); c->h=rnd()%(ed->textH>0?ed->textH+20:20); }
  CALLN(0x55f56f)((s32)w,(s32)ed,(s32)c,rnd()%8,0,0,0,0); mix(ed->focused); *res=0; }
static void c_te_click(s32*res){ WobEditCtl*ed; GuiWindow*w=te_make(&ed,1); s32 x=w->screenRect.x-w->surfaceRect.x+ed->textX+(s32)(rnd()%(u32)(ed->textW>0?ed->textW+12:12))-6, y=w->screenRect.y-w->surfaceRect.y+ed->textY+(s32)(rnd()%(u32)(ed->textH>0?ed->textH+12:12))-6;
  CALLN(0x55fc5f)((s32)w,(s32)ed,x,y,rnd()%2,rnd()%2,0,0); mix(ed->curX); mix(ed->curY); mix(ed->anchorX); mix(ed->anchorY); mix(ed->inText); *res=0; }

// ---- foreign font glyph blit (gui_cjk.c): real pixels, random font data, glyph size, clip and flags
typedef void(__cdecl*F11)(s32,s32,s32,s32,s32,s32,s32,s32,s32,s32,s32);
static void c_glyph(s32*res){ int bw=8+rnd()%90, bh=8+rnd()%50; InsaneBitmap*b=h_malloc(sizeof*b,0); memset(b,0,sizeof*b); b->width=bw; b->height=bh; b->pitch=bw; b->bytesPerPixel=1; b->bits=h_malloc(bw*bh+64,0); for(int i=0;i<bw*bh+64;i++) b->bits[i]=rnd();
  u8*font=h_malloc(0x10000,0); for(int i=0;i<0x10000;i++) font[i]=rnd()%3?rnd():(rnd()%2?0xff:0); RE_GLOBAL(0x63a3b4,s32)=1+rnd()%16; RE_GLOBAL(0x63a3b8,s32)=1+rnd()%16;
  s32 mode=rnd()%5; int a,c; if(mode==0){ a=0x81; c=rnd()%0x100; } else if(mode==1){ a=0xb0+rnd()%3; c=0xa1+rnd()%0x5e; } else { a=0xa4; c=0x40+rnd()%0x40; } if(rnd()%6==0){ a=rnd(); c=rnd()%0x100; if(mode==0) a=0x81; if(mode>2) a=0; }
  InsaneRect*clip=0; if(rnd()%2){ clip=h_malloc(16,0); clip->x=(s32)(rnd()%10)-3; clip->y=(s32)(rnd()%10)-3; clip->w=bw+(s32)(rnd()%8)-3; clip->h=bh+(s32)(rnd()%8)-3; }
  s32 x=(s32)(rnd()%(bw+6))-3, y=(s32)(rnd()%(bh+6))-3; if(rnd()%3==0){ x=RE_GLOBAL(0x63a3b4,s32)==0?0:(clip?clip->x:0)+rnd()%2; y=clip?clip->y:0; } u8*col=h_malloc(4,0); *col=rnd(); u32 fl=rnd()%2?0x10:0; if(rnd()%2) fl|=0x20; if(rnd()%5==0) fl|=rnd();
  ((F11)0x555e40)((s32)font,mode,(s32)b,(s32)clip,x,y,(s32)col,rnd()%256,fl,a|(rnd()<<8),c|(rnd()<<8)); *res=0; (void)bh; }
static Class classes[]={
 {"getstring",0,c_getstring,1},{"edittext",0,c_edittext,1},{"msgbox",0,c_msgbox,1},{"chooselist",0,c_chooselist,1},{"choosex",0,c_choosex,1},{"valuedlg",0,c_valuedlg,1},{"filedlg",0,c_filedlg,1},{"filemenu",0,c_filemenu,1},{"run",0,c_run,1},
 {"create_scroll",0,c_create_scroll2},{"create_filelist",0,c_create_filelist,1},
 {"valueapply",1,c_valueapply},{"valuefield",0,c_valuefield},{"valueradio",0,c_valueradio},{"runslider",0,c_slider},{"setnumber",0,c_setnumber,1},{"listbox",0,c_listbox},
 {"glyph",1,c_glyph},{"te_create",0,c_te_create},{"te_proc",0,c_te_proc},{"te_paint",0,c_te_paint},{"te_click",0,c_te_click},{"fl_paint",1,c_fl_paint},{"fl_proc",0,c_fl_proc},{"fl_scroll",1,c_fl_scroll},{"fl_fill",0,c_fl_fill},{"fl_activate",1,c_fl_activate},{"fl_click",1,c_fl_click},{"fl_key",0,c_fl_key},{"fl_drives",0,c_fl_drives},{"fl_goto",0,c_fl_goto,1},
 {"fl_scrollnotify",0,c_fl_scrollnotify},{"fl_filter",0,c_fl_filter},{"fl_listdrives",1,c_fl_listdrives},{"fl_name",0,c_fl_name},{"fl_owner",0,c_fl_owner},
};
#define NCLASS (int)(sizeof classes/sizeof*classes)

static uint64_t ddigest(void){ uint64_t h=digest(); for(uint32_t i=0x6cfc00;i<0x6d00f0;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; for(uint32_t i=0x72b500;i<0x72b510;i+=4) h=(h^*(uint32_t*)i)*0x100000001b3ull; return h; }
static void run(Class*cl,uint32_t seed,int nm,uint64_t*dig){
  rs=seed; acc=1; mouseCalls=0; arrowMode=0; allocFail=0; dlg_services();
  Win_Create((GuiWindow**)0x72b52c,0,0,0,640,480,0,0,1,0,0); root_=g_guiRoot; root_->surfaceRect.w=600; root_->surfaceRect.h=440; /* differ from screenRect so the dialogs' choice of rect shows */
  par_=0; Win_Create(&par_,root_,rnd()%100,rnd()%100,300+rnd()%200,200+rnd()%200,v_proc,0,0,0,0);
  for(int i=0;i<nm;i++){ s32 r=0; cl->call(&r); if(!cl->noret) mix(r); dig[i]=cl->nodig?acc:ddigest(); }  // nodig: the modal dialog leaves stack / string pointers in the heap; only cmp3 looks at the memory
  dig[nm]=acc; }
#include <signal.h>
#include <setjmp.h>
static sigjmp_buf origJb; static volatile int inOrig, nSkip, kSkip; /* a case whose ORIGINAL run crashes is skipped (the original has buffer overruns): test limit, counted */
#include <ucontext.h>
static void segv(int sg,siginfo_t*si,void*uc){ ucontext_t*u=uc; if(inOrig){ inOrig=0; siglongjmp(origJb,1); } fprintf(stderr,"SEGV eip=%#x addr=%p esp=%#x\n",(unsigned)u->uc_mcontext.gregs[REG_EIP],si->si_addr,(unsigned)u->uc_mcontext.gregs[REG_ESP]); fprintf(stderr,"ret=%#x %#x %#x\n",*(unsigned*)u->uc_mcontext.gregs[REG_ESP],((unsigned*)u->uc_mcontext.gregs[REG_ESP])[1],((unsigned*)u->uc_mcontext.gregs[REG_ESP])[2]); _exit(3); }
int main(int c,char**v){ { struct sigaction sa={0}; sa.sa_sigaction=segv; sa.sa_flags=SA_SIGINFO|SA_NODEFER; sigaction(SIGSEGV,&sa,0); sigaction(SIGFPE,&sa,0);}  setvbuf(stdout,0,_IOLBF,0); h_init(); softassert=0; int cases=c>1?atoi(v[1]):100, nm=c>2?atoi(v[2]):10; const char*only=c>3?v[3]:0;
  ctl_patch(); Snap s0=snap(); int bad=0,tot=0; uint64_t*dO=malloc(8*(nm+2)),*dN=malloc(8*(nm+2));
  for(int k=0;k<NCLASS;k++){ if(only&&strcmp(only,classes[k].name)) continue; int kb=0; for(int sd=0;sd<cases;sd++){ uint32_t seed=sd*7919+k*131+3+(getenv("SEED")?atoi(getenv("SEED")):0); setcw(0x27f);
      if(getenv("PH")) fprintf(stderr,"seed %u orig\n",seed); restore(s0); hooks_off(); if(sigsetjmp(origJb,1)){ nSkip++; kSkip++; continue; } inOrig=1; run(&classes[k],seed,nm,dO); inOrig=0; Snap o=snap(); if(getenv("PH")) fprintf(stderr,"ours\n"); restore(s0); hooks_on(); counting=1; run(&classes[k],seed,nm,dN); counting=0; hooks_off();
      int first=-1; for(int i=0;i<=nm;i++) if(dO[i]!=dN[i]){ first=i; break; } int d=cmp3(o,2); tot++;
      if(first>=0||d){ kb++; if(kb<=3) printf("BAD %s seed %u: first diff at call %d, final mem diffs %d\n",classes[k].name,seed,first,d); if(getenv("TRACE")&&kb<=1){ trn[0]=trn[1]=0; trsel=0; restore(s0); hooks_off(); run(&classes[k],seed,first<0?nm:first+1,dO); trsel=1; restore(s0); hooks_on(); run(&classes[k],seed,first<0?nm:first+1,dN); hooks_off(); trsel=-1; trace_report(); } } free(o.g); free(o.a); }
    printf("%s: %d bad of %d cases",classes[k].name,kb,cases); if(kSkip) printf(" (%d skipped: the original crashed)",kSkip); printf("\n"); kSkip=0; bad+=kb; }
  printf("hooks %d; calls dirlist %ld ticks %ld drawf %ld notify %ld fill %ld keys %ld\n",nhk,cnt[45],cnt[43],cnt[44],cnt[41],cnt[20],cnt[38]);
  printf("total %d cases x %d calls, %d bad\n",tot,nm,bad); return bad!=0; }
