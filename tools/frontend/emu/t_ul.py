from eqv import *
S=0x7e6000; SL=0x7e5000; V=0x7e7000
def gen(rng,it):
    n=rng.randrange(0,5)
    sl=[(rng.randrange(8),rng.randrange(0,0x14)) for _ in range(5)]
    vals=[rng.uniform(-3,3) for _ in range(12)]
    def init(e):
        e.wr(0x647630,SL,4,False); e.wr(S+0x4a,n,2,False)
        for i,(f,t) in enumerate(sl):
            e.wr(SL+i*0x13c+3,f,1,False); e.wr(SL+i*0x13c+2,t,1,False); e.wr(SL+i*0x13c+0x100,0x55,1,False)
        for k,v in enumerate(vals): wrf(e,V+4*k,v)
    return [S,V],init,None
for n in ('sndAddEmitter','sndAddEmitterEx'): DEREF[n]=[(2,3)]
DEREF['sndAddListener']=[(1,3),(2,3),(3,3),(4,3)]
check(0x42de1f,'Cutscene_UpdateListener',gen,iters=300,retcmp=False)
