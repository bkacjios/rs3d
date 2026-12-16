# Frontend_DebugMenu 0x43cb2d: all five menu kinds (and 0/6 = no list), random key presses over several frames
from eqv import *
import struct,random as R
STR=0x7e9000; TTL=0x7e8000
st={'k':0}
def RND(e): e.log.append(('rand',)); return 0x1234
def gen(rng,it):
    kind=rng.choice([1,2,3,4,5,1,2,3,4,5])
    frames=rng.randrange(1,12)
    up=[0x200800,0x200000,0x800,0x300800]; dn=[0x100400,0x100000,0x400]
    keys=[]
    for f in range(frames):
        a=rng.choice([0,0,up[rng.randrange(4)]]); b=rng.choice([0,0,dn[rng.randrange(3)]]); c=rng.choice([0,0,0x1000,0x2000]) if f<frames-1 else rng.choice([0x1000,0x4000,0x5000,0x4000])
        # first call a, second b, third c; masks keep 0x5000 away from the first two
        keys+= [a,b,c]
    gi=rng.randrange(0,20)
    def init(e):
        st['k']=0; st['keys']=keys
        for i in range(0x40):
            for j,ch in enumerate(b'text%d'%i): e.wr(STR+i*0x20+j,ch,1,False)
            e.wr(STR+i*0x20+7,0,1,False)
        for j,ch in enumerate(b'CHOOSE: '): e.wr(TTL+j,ch,1,False)
        e.wr(0x704220,gi,1,False)
    return [kind,TTL],init,None
def tr(e,a): return STR+(a[0]&0x3f)*0x20
def km(e,a): v=st['keys'][min(st['k'],len(st['keys'])-1)]; st['k']+=1; return v
def dp(e,a): e.log.append(('Print',e.cstr(e.regs['ecx']))); return 0
over={'TextRes_GetString':tr,'Input_GetMenuKeys':km,'hal_DebugPrint':dp}
DEREF['hal_DebugPrint']=[(0,0)]
DEREF['hal_MtxIdentity']=[(0,0)]
DEREF['hal_RenderView']=[(0,0)]
check(0x43cb2d,'Frontend_DebugMenu',gen,iters=int(os.environ.get('ITERS','300')),over=over,limit=500000,
      retmask=0xffffffff,extra_o={0x59dcb0:RND},extra_m={0x59dcb0:RND})
