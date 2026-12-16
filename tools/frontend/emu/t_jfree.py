from eqv import *
D=0x7e6000
def gen(rng,it):
    mask=rng.randrange(16)
    vals={}
    for i in range(4): vals[0x5c+i*0xa8]=0x7e1000+i*0x10; vals[0x60+i*0xa8]=0x7e2000+i*0x10
    for i in range(3): vals[0x708+i*0x2c]=rng.choice([0,0x7e3000+i*8])
    for o in (0x77c,0x50,0x7d8,0x7dc,0x7e0,0x7e4,0x30): vals[o]=rng.choice([0,0x7e4000+o])
    nul=rng.random()<0.1
    def init(e):
        e.wr(D+0x48,mask,1,False)
        for o,v in vals.items(): e.wr(D+o,v,4,False)
    return [0 if nul else D],init,None
check(0x436b08,'JpegDec_Free',gen,iters=300)
