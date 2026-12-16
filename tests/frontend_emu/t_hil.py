# Hangar_InitList 0x446c2d: list header + grid init; count may or may not equal the shadow materials 5/0xc
from eqv import *
LST=0x7e4000; MEM=0x7e7000
def gen(rng,it):
    m5=rng.choice([-1,3,rng.randrange(0,65536)]); m12=rng.choice([-1,5,rng.randrange(0,65536)])
    count=rng.choice([m5&0xffff,m12&0xffff,rng.randrange(0,65536),0xffff,0])
    junk=[rng.randrange(1<<32) for _ in range(0x1c0//4)]
    mb=[rng.randrange(256) for _ in range(8)]
    def init(e):
        for i,v in enumerate(junk): e.wr(LST+i*4,v,4,False)
        for i,v in enumerate(mb): e.wr(MEM+i,v,1,False)
        e.wr(0x704ca0+10,m5&0xffff,2,False); e.wr(0x704ca0+24,m12&0xffff,2,False)
    return [LST,count,MEM],init,None
DEREF['hal_MemCopy']=[]
check(0x446c2d,'Hangar_InitList',gen,iters=int(os.environ.get('ITERS','400')),limit=100000,retcmp=False)
