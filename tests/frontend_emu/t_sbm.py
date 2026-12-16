# Starfield_BuildMesh 0x453549: modes 0..5, widths/heights incl. > 16 rows (assert), sweep position anywhere
from eqv import *
import struct,random as R
S=0x7e6000
def gen(rng,it):
    w=rng.choice([1,2,3,8,20,40,100]); h=rng.choice([1,2,5,16,16,17,3,4]); mode=rng.choice([0,0,1,1,0,1,2,3,4,255])
    s0=rng.choice([0.0,0.5,1.0,2.5,w/2.0,w+0.0,w+3.2,-1.5,-0.0,rng.uniform(-3,w+5),rng.uniform(0,w),float('nan'),1e10,-1e10])
    plane=[rng.randrange(65536) for _ in range(w*h)]
    pre=rng.choice([0,0x5a])
    def init(e):
        wrf(e,S,s0); e.wr(S+4,0x7e7000,4,False); e.wr(S+8,0x7e8000,4,False); e.wr(S+0xc,mode,1,False); e.wr(S+0x14,0x7e9000,4,False)
        e.wr(0x7e7000+0xc,0x7e7100,4,False); e.wr(0x7e7100+8,w,2,False); e.wr(0x7e7100+0xa,h,2,False)
        e.wr(0x7e8000+0xc,0x7e8100,4,False); e.wr(0x7e8100+0xc,0x7e8400,4,False)
        for i,v in enumerate(plane): e.wr(0x7e8400+2*i,v,2,False)
        for i in range(0x1800): e.wr(0x7e9000+i,pre,1,False)
    return [S],init,None
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
check(0x453549,'Starfield_BuildMesh',gen,iters=int(os.environ.get('ITERS','400')),limit=400000,
      extra_o={0x59dcf0:af},extra_m={0x59dcf0:af},retcmp=False)
