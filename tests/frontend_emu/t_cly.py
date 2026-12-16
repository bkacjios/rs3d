# Credits_Layout 0x45a869: random page scripts with tabs, newlines, '#' mid lines and '~'; scroll anywhere
from eqv import *
import struct,random as R
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(x): return struct.unpack('<f',struct.pack('<I',x))[0]
C=0x7e6000; SCR=0x7e7000; BUF=0x7e9000; LAY=0x7e8000
st={}
def gen(rng,it):
    s=b''
    for _ in range(rng.randrange(1,60)):
        k=rng.choice('tnnnnn#~aaaaaa')
        if k=='t': s+=b'\t'
        elif k=='n': s+=b'\n'
        elif k=='#': s+=b'#'
        elif k=='~' and rng.random()<0.1: s+=b'~'
        else: s+=bytes(rng.choice(b'ABCdef gh') for _ in range(rng.randrange(1,10)))
    s+=rng.choice([b'\0',b'\n\0'])
    adv=rng.choice([16,20,30,40,60,rng.randrange(1,100),-5]); scroll=rng.choice([0.0,100.0,-100.0,200.0,rng.uniform(-300,300),50.0,340.0])
    spd=rng.choice([1.0,2.0,0.5,0.0,rng.uniform(0,3)]); dt=rng.choice([0.0,0.016,0.1,rng.uniform(0,1)])
    ys=[rng.randrange(0,5) for _ in range(5)]
    pre=[rng.randrange(0x20,0x7f) for _ in range(4)]
    def init(e):
        e.wr(C,SCR,4,False); e.wr(C+0x15,0x77,1,False); e.wr(C+0x10,0x1234,4,False)
        for i,ch in enumerate(s): e.wr(SCR+i,ch,1,False)
        for i in range(16):
            e.wr(C+0x18+4*i,BUF+i*0x2000,4,False); e.wr(BUF+i*0x2000,pre[i&3],1,False); e.wr(BUF+i*0x2000+1,pre[i&3],1,False)
            e.wr(LAY+i*0x40+0x28,0x11111111,4,False)
        wrf(e,C+0x58,scroll); wrf(e,C+0x5c,spd); e.wr(0x6493e0,0x7eb000,4,False)
        st['adv']=adv
    return [C,fb(dt)],init,None
def settext(e,a): e.log.append(('Text',e.cstr(a[1]))); return 0
over={'Font_SetText':settext,'Font_GetLayer':lambda e,a:LAY+(a[1]&0xffff)*0x40,'Font_CentreLayer':lambda e,a:0.0,
      'Font_GetLineAdvance':lambda e,a:st['adv']&0xffff}
DEREF['Font_SetText']=[(1,0)]
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.arg(2))); return 0
check(0x45a869,'Credits_Layout',gen,iters=int(os.environ.get('ITERS','400')),over=over,limit=2000000,retmask=0xff,
      extra_o={0x59dcf0:af},extra_m={0x59dcf0:af})
