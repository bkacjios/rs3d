# Passcode_Screen 0x455dea: the paged 5-record table screen; all four phases, random records/state/inputs
from eqv import *
import struct,random as R
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(x): return struct.unpack('<f',struct.pack('<I',x))[0]
TAB=0x7e4000; ST=0x7e6000; LAY=0x7e7000; STR=0x7e9000; BD=0x7ea000
st={'k':0}
def gen(rng,it):
    phase=rng.choice([0,0,1,1,2,2,3,3,4]); b1=rng.choice([0,5,0,5,3,9])
    b2=rng.choice([1,-1,1,-1,0,2])
    timer=rng.choice([0.0,0.3,0.5,0.9,1.0,0.0,1.2,2.0,9.9,9.99,10.0,12.0])
    dt=rng.choice([0.0,0.016,0.05,0.4,0.9,3.0,8.0]); fade=rng.choice([1.0,0.5,0.0,0.7])
    keys=rng.choice([0,1,1,0xff]); player=rng.randrange(4)
    cursor=rng.choice([0,1,3,5,6,10,9,255]); gtime=rng.choice([0.0,3.3,17.7,rng.uniform(0,500)])
    recs=[[rng.randrange(33,127) for _ in range(rng.randrange(0,0x13))]+[0] for _ in range(16)]
    kinds=[rng.randrange(0,6) for _ in range(16)]
    packed=[rng.choice([rng.randrange(65536),0,0x7fff,0x1234]) for _ in range(16)]
    keyseq=[rng.choice([0,0,0x200800,0x100400,0x300c00,0x1000,0x200000,0x800,0x100000,0x400]) for _ in range(4)]
    lay=[(rng.uniform(-300,300),rng.uniform(-200,200)) for _ in range(60)]
    stx=[rng.uniform(-100,100) for _ in range(40)]
    cur_a=rng.choice([0,0x200,0x80])
    def init(e):
        st['k']=0
        for i in range(16):
            b=TAB+i*0x1a
            for j,c in enumerate(recs[i]): e.wr(b+j,c,1,False)
            e.wr(b+0x14,kinds[i],1,False); e.wr(b+0x16,packed[i],2,False)
        e.wr(ST,phase,1,False); e.wr(ST+1,b1&0xff,1,False); e.wr(ST+2,b2&0xff,1,False); wrf(e,ST+4,timer)
        for i in range(40): wrf(e,ST+8+4*i,stx[i]) if 8+4*i<0xa4 else None
        for f in range(12):
            for l in range(20):
                a=LAY+f*0x400+l*0x30; x,y=lay[(f*7+l)%60]
                wrf(e,a+0x18,x); wrf(e,a+0x1c,y); e.wr(a+0x14,cur_a,4,False)
        for i in range(0x100):
            for j,c in enumerate(b'str%d_'%i): e.wr(STR+i*0x20+j,c,1,False)
            e.wr(STR+i*0x20+7,0,1,False)
        e.wr(0x704254,cursor,1,False); e.wr(0x64a958,BD,4,False); e.wr(0x6493e0,0x7eb000,4,False); e.wr(0x649708,0x7eb100,4,False)
        wrf(e,0x64a978,gtime)
        for a in (0x649c70,): e.wr(a,0x55,1,False); e.wr(a+1,0,1,False)
        # the layer for Backdrop_GetLayer
        for i in range(0x30): e.wr(0x7ec000+i,0,1,False)
        st['keys']=keyseq
    return [TAB,ST,player,fb(dt),fb(fade),keys],init,None
def tr(e,a): return STR+(a[0]&0xff)*0x20 if a[0]<0x100 else STR+0xff*0x20
def gl(e,a): return LAY+(a[0]&0xff)*0x400+(a[1]&0xff)*0x30
def km(e,a): v=st['keys'][st['k']&3]; st['k']+=1; return v
def ss(e,a): x=bf(a[0]); return x*x*(3-2*x)
def cl(e,a): return 12.5
over={'TextRes_GetString':tr,'Font_GetLayer':gl,'Input_GetMenuKeys':km,'Math_SmoothStep':ss,'Font_CentreLayer':cl,
      'Backdrop_GetLayer':lambda e,a:0x7ec000}
DEREF['Input_GetMenuKeys']=[(0,-1)]
DEREF['Font_SetText']=[(1,0)]   # text pointers differ (stack): logged through ST below
DEREF['Font_SetTabStops']=[(1,5)]
DEREF['Font_SetLayerColour']=[(2,1)]
def settext(e,a):
    e.log.append(('Text',e.cstr(a[1]))); return 0
over['Font_SetText']=settext
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
check(0x455dea,'Passcode_Screen',gen,iters=int(os.environ.get('ITERS','300')),over=over,limit=3000000,
      extra_o={0x59dcf0:af},extra_m={0x59dcf0:af},retcmp=False)
