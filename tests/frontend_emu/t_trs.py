# Title_Run 0x44aea0, scripted: each scenario opens one screen and presses the buttons a player would press there (no random input).
# Same stubs and comparison as t_tr.py. usage: EQV_DLL=... t_trs.py [name]; COV=1 coverage of the scripts, COV=2 together with t_tr's random runs.
import t_tr as T, os, sys, random, struct
from t_tr import cov, st, wrf, MENU, NAMEBUF, TXT, NODE, MENUCOPY, PASS
SEL,BACK,DOWN,UP,LEFT,RIGHT=0x1000,0x4000,0x100400,0x200800,0x800200,0x400100
OPT=0x5f2ac4                    # option rows of 0xc bytes: +0 u8 global flag, +2 u16 bit number (4 = the row hidden when speech is off)
SC=[]
def sc(name,rows,keys,b=0,a=0,sel=0,dt=0.5,frames=None,mem=(),at={},slot=0,slots=(1,1.0),head=False,clr=1,npass=2,pstar=1.0,save=1):
    """rows: (kind, value) of every menu row; keys: buttons from frame 4 on (the menu accepts them then); mem: (addr,size,value) at the
    start; at: {frame: mem} written while running (Title_Run clears many globals when it starts)."""
    SC.append(dict(name=name,rows=rows,keys=[0]*4+list(keys),b=b,a=a,sel=sel,dt=dt,frames=frames or len(keys)+14,mem=list(mem),at=at,slot=slot,
                   slots=slots,head=head,clr=clr,npass=npass,pstar=pstar,save=save))
P0=lambda *k: [x for i in k for x in (i,0)]          # press and release
# hidden option rows are skipped in both directions
for dirn in (DOWN,UP):
    for glob in ('hid','hid2'):
        sc('skip hidden row %s %#x'%(glob,dirn),[(1,1),(5,glob),(5,'vis'),(1,2)],P0(dirn,dirn,dirn,dirn),at={3:[(0x649c64,1,1)]})
# reset options (0xe) and volumes (0xf): confirm (0x10) or cancel (0x11), then both fades back to the menu
for kind in (0xe,0xf):
    for ans in (1,2):
        for flags in (0xffffffff,0xffffff7f):
            sc('reset %#x answer %d flags %#x'%(kind,ans,flags),[(kind,0),(0x10,0),(0x11,0)],[SEL]+[0]*9+P0(*[DOWN]*ans)+[SEL]+[0]*12,frames=45,
               mem=[(0x704240,4,flags)])
            sc('reset %#x answer %d flags %#x, uneven frames'%(kind,ans,flags),[(kind,0),(0x10,0),(0x11,0)],[0]*3+[SEL]+[0]*16+P0(*[DOWN]*ans)+[SEL]+[0]*20,
               dt=0.3,frames=62,mem=[(0x704240,4,flags)])
# volume sliders: turn down / up (also at both ends), leave with select or back, menu is usable again
for s in range(3):
    for v in (0,1,0x40,0x7f,0x80):
        for leave in (SEL,BACK):
            sc('volume %d at %#x'%(s,v),[(0x15+s,0),(1,2)],[SEL,0,0,0]+P0(LEFT,LEFT,RIGHT,RIGHT,RIGHT)+[leave]+[0]*5+P0(DOWN,UP),frames=40,
               mem=[(0x704250+i,1,v) for i in range(3)])
# the speech slider at 0 hides the row: the real way into the skip loops
sc('speech off, then navigate',[(0x17,0),(5,'hid'),(1,2)],[SEL,0,0,0]+P0(LEFT,LEFT,SEL)+[0]*5+P0(DOWN,DOWN,UP,UP),frames=45,mem=[(0x704252,1,1)])
# erase pilot: confirm row 0xc, card fades, back to the cards (6) or through state 0xc
for s in range(3):
    for after in (0,1):
        for first in (0,1):
            sc('erase pilot %d after %d'%(s,after),[(0xc,0),(1,2)],[SEL],frames=34,slot=s,at={3:[(0x64aad0,1,after),(0x64aad8,1,0),(0x64aad4,1,first)],
               4:[(0x64aac4,4,0x3f800000),(0x64aacc,1,0),(0x64aac8,4,0)]})
            sc('erase pilot %d after %d, card not loaded'%(s,after),[(0xc,0),(1,2)],[SEL],frames=34,slot=s,slots=(0,0.5),
               at={3:[(0x64aad0,1,after),(0x64aad8,1,0)],4:[(0x64aac4,4,0x3f800000),(0x64aacc,1,0)],14:[(0x64a896+0x48*i,1,1) for i in range(3)],
                   18:[(0x64a898+0x48*i,4,0x3f800000) for i in range(3)]})
# the new card is ready before the old text has faded out
sc('erase pilot, card ready early',[(0xc,0),(1,2)],[0]*8+[SEL],dt=0.11,frames=40,at={3:[(0x64aad0,1,0),(0x64aad4,1,0)],12:[(0x64aac4,4,0x3f800000),(0x64aacc,1,0)]})
# info screen: next page (8), previous page (7), leave (6 and the back button)
for b in (0x10,0x12):
    for k,key in ((8,SEL),(7,SEL),(6,SEL),(1,BACK)):
        for page in (1,2):
            sc('info key %d b %#x'%(k,b),[(k,1),(1,2)],[0]*12+P0(key),b=b,frames=36,mem=[(0x649804,1,page)])
# title carousel: left and right from every entry, with the wrap at both ends
for entry in range(4):
    for key in (LEFT,RIGHT):
        for dt in (0.5,0.11,0.3):
            sc('carousel entry %d %#x'%(entry,key),[(1,5),(1,2)],[SEL]+[0]*24+[key]+[0]*12+[key]+[0]*12,dt=dt,frames=70,mem=[(0x704225,1,entry)])
# carousel: a frame so long that it passes both ends at once, also backwards
for key in (LEFT,RIGHT): sc('carousel long frames %#x'%key,[(1,5),(1,2)],[SEL]+[0]*9+[key]+[0]*4+[key]+[0]*4,dt=2.0,frames=30,mem=[(0x704225,1,1)])
# passcode typing: delete with nothing typed, type more letters than fit, delete them all again, submit row
sc('passcode typing',[(1,7),(0x12,0)],[SEL]+[0]*8+P0(BACK)+P0(*[SEL]*10)+P0(*[BACK]*9)+P0(SEL,SEL),frames=80)
sc('passcode too long',[(1,7),(0x12,0)],[SEL]+[0]*8+P0(*[SEL]*10)+P0(*[BACK]*9),frames=70,at={11:[(MENU+0x28,1,0x14)]})
sc('new pilot name typing',[(3,0),(0xb,0)],[SEL]+[0]*12+P0(BACK)+P0(SEL)+P0(BACK,BACK)+P0(SEL,SEL,SEL)+[0]*8,frames=50,save=0)
# passcode screen: leave from row 0 / another row, with and without the b & 2 flag; with back and select
for b in (4,6,0xc):
    for sel in (0,1):
        for key in (SEL,BACK):
            sc('passcode leave b %d row %d'%(b,sel),[(1,5),(1,2)],[0]*3+P0(key)+[0]*10,b=b,sel=sel,frames=34)
# ... and back into it, which restores the flag that leaving cleared
sc('passcode leave and return',[(1,4),(1,2)],[0]*3+P0(SEL)+[0]*14+[SEL]+[0]*14,b=6,frames=50)
# star field with another node already in the list; backdrop still loading
sc('star field after another node',[(1,5),(1,2)],[SEL],head=True,pstar=0.0)
for busy in (0,1): sc('backdrop not ready, %d'%busy,[(1,5),(1,2)],[SEL],clr=0,mem=[(0x649850,1,0)],at={5:[(0x649850,1,busy)]})

def put(e,l):
    for adr,size,v in l: e.wr(adr,v,size,False)
MKSTATE=T.mkstate
def setup(s):
    P=MKSTATE(0,1)
    P.update(seed=12345,a=s['a'],b=s['b'],frames=s['frames'],dts=[s['dt']],keys=s['keys']+[0]*(s['frames']+5),pfade=0,pstar=s['pstar'],slot=s['slot'],
             ttf=0.0,pvis=1.0,pclr=1.0,pidle=1.0,pconf=0.0,quitframe=-1,s=s)
    return P
def menu(e,P,rng,screen,calls):
    s=P['s']; e_=lambda o,v,n: e.wr(MENU+o,v,n,False)
    hid=[]; vis=[]
    for i in range(22):
        (hid if e.rb(OPT+12*i) and e.rd(OPT+12*i+2,2)==4 else vis).append(i)
    for o in range(0,0xf8,4): e_(o,0,4)
    e_(0,TXT,4); e_(4,3,1); e_(5,1,1); e_(8,NAMEBUF,4); e_(0x94,s['sel'],1); e_(0x95,len(s['rows']),1); e_(0x98,0xffff,2)
    for i,(k,v) in enumerate(s['rows']):
        v={'hid':(hid or vis)[0],'hid2':(hid or vis)[-1],'vis':vis[1]}.get(v,v)
        e_(0x28+i,k,1); e_(0x74+4*i,v,4); e_(0x32+4*i,20*i,2)
def patch():
    T.mkmenu=menu
    rinit=T.mkinit
    def mkinit(P):
        f=rinit(P)
        def init(e):
            f(e); s=P['s']; st['e']=e
            for i in range(3): put(e,[(0x64a88c+0x48*i,4,s['save']),(0x64a896+0x48*i,1,s['slots'][0])]); wrf(e,0x64a898+0x48*i,s['slots'][1])
            put(e,[(PASS,1,s['npass']),(0x64a9cc,1,s['slot']),(0x64a960,4,0),(0x704248,4,0)]); put(e,s['mem'])
            # Menu_Setup's saved copy: the same menu again
            menu(e,P,None,0,0)
            for o in range(0,0xf8,4): e.wr(MENUCOPY+o,e.rd(MENU+o,4),4,False)
        return init
    T.mkinit=mkinit
    rover=T.over_
    def over():
        o=rover(); P=st['P']; s=P['s']; poll=o['Input_PollMenu']
        def poll2(e,a): put(e,s['at'].get(st['ki'],())); return poll(e,a)
        o['Input_PollMenu']=poll2
        o['Frontend_ClearByte']=lambda e,a: (e.wb(a[0],0),s['clr'])[1]
        o['FontGlow_IsIdle']=lambda e,a: 1 if st['ki']%2==0 else 0
        o['SaveSlots_Load']=o['SaveSlots_UpdateScroll']=lambda e,a: 0
        if s['head']: o['Title_UpdateLogoFade']=lambda e,a: (e.wr(0x64a5a8,NODE+0x40,4,False),0)[1]
        return o
    T.over_=over
    T.mkstate=lambda it,seed: setup(cur[0])
cur=[None]
if __name__=='__main__':
    c=os.environ.get('COV')
    if c: cov.start(0x44aea0,0x3c01)
    bad=0
    if c=='2': bad+=T.run(int(os.environ.get('ITERS','300')),0)
    patch(); n=0
    import io,contextlib
    for s in SC:
        if len(sys.argv)>1 and sys.argv[1] not in s['name']: continue
        cur[0]=s; n+=1; buf=io.StringIO()
        with contextlib.redirect_stdout(buf): r=T.run(1,0)
        if r: bad+=r; print('FAILED:',s['name']); print(buf.getvalue())
    print('Title_Run scripted scenarios',n,'failed',bad)
    if c: cov.report(120)
    sys.exit(1 if bad else 0)
