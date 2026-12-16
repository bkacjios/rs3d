from eqv import *
import struct,random as R
MENU=0x7e8000
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def mkcase(it):
    rng=R.Random(it)
    dts=[rng.choice([0.05,0.4,0.7,1.5,3.0]) for _ in range(40)]
    keys=[rng.choice([0,0,0x1000,0x9000,0x500500,0xa00a00,0x4000,0x8000,0x5000,0xd000]) for _ in range(120)]
    scs=[rng.choice([0,1,0,1]) for _ in range(40)]
    gm=[rng.choice([0,1]) for _ in range(40)]
    prog=rng.choice([0,0x20,0x80000,0x180000,0])
    types=[rng.choice([1,2,0x19,0x1c,0x1d,0x1e,0,0xd,3]) for _ in range(8)]
    nxt=[rng.choice([0xc,0xd,5,7]) for _ in range(8)]
    mtype=rng.choice([0xb,0xc,3]); mnext=rng.randrange(1,9); cnt=rng.randrange(2,9); mask=rng.randrange(1<<cnt)|3; sel=rng.randrange(cnt)
    st={'d':0,'k':0,'s':0,'g':0}
    def init(e):
        for k in ('d','k','s','g'): st[k]=0
        e.wr(0x704248,prog,4,False)
        e.wr(MENU+4,mtype,1,False); e.wr(MENU+5,mnext,1,False); e.wr(MENU+0x94,sel,1,False); e.wr(MENU+0x95,cnt,1,False); e.wr(MENU+0x98,mask,2,False)
        for i in range(8): e.wr(MENU+0x28+i,types[i],1,False); e.wr(MENU+0x74+4*i,nxt[i],4,False)
        e.wr(MENU+0xc,0x7e9000,4,False); wrf(e,MENU+0xa0,0.3)
        e.wr(0x6493f4,0x7e6200,4,False)
    def dt(e,a): v=dts[st['d']%40]; st['d']+=1; return v
    def ky(e,a): v=keys[st['k']%120]; st['k']+=1; return v
    def sc(e,a): v=scs[st['s']%40]; st['s']+=1; return v
    def gmf(e,a): v=gm[st['g']%40]; st['g']+=1; return v
    ov={'Frontend_GetFrameDelta':dt,'Input_GetMenuKeys':ky,'sndSeqCheck':sc,'gsys_GetMsg':gmf,'Menu_Build':MENU,'Ending_CreateShuttle':0x7e7000,
        'Backdrop_Load':0x7e6000,'Backdrop_GetLayer':0x7e6100,'Backdrop_CreateBlank':0x7e6300,
        'Math_SmoothStep':lambda e,a:struct.unpack('<f',struct.pack('<I',a[0]))[0]*0.5,'Audio_GetSongData':0x7ea000}
    return [R.Random(it).randrange(0,2)],init,ov
DEREF['Font_SetLayerColour']=[(0,0),(1,0),(2,3)]
DEREF['Backdrop_Load']=[(0,2)]
DEREF['Backdrop_CreateBlank']=[(0,2)]
XA={0x59dcf0:lambda e:0}
ign=('Ending_LoadLevel','Ending_StartMusic','Title_NoOp6','Title_NoOp7','Title_Shutdown','Menu_ShowItems','Font_SetLayerColour2')
check(0x45b880,'Ending_Run',lambda rng,it:mkcase(it),iters=int(os.environ.get('N','4')),limit=3000000,ignore=ign,retcmp=False)
