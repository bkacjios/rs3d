from eqv import *
import struct
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
M=0x647d28
DEREF['sndUpdateListener']=[(1,3),(2,3),(3,3),(4,3)]
DEREF['snd3d_SetEmitter']=[(1,3),(2,3)]
def gen(rng,it):
    a=rng.choice([0.0,0.016,0.033,rng.uniform(0,0.2),-0.5]); b=rng.choice([0.0,0.0,rng.uniform(-5,5),1.0])
    idx=rng.randrange(0,4)
    g=rng.choice([0.0,0.5,0.99,1.0,rng.uniform(0,1)])
    mm=[rng.uniform(-2,2) for _ in range(12)]
    prev=[rng.uniform(-20,20) for _ in range(3)]
    fly=[[rng.uniform(-30,30) for _ in range(6)]+[rng.randrange(256)] for _ in range(8)]
    def init(e):
        wrf(e,0x648124,g)
        for k,v in enumerate(mm): wrf(e,M+4*k,v)
        for k,v in enumerate(prev): wrf(e,0x647db8+4*k,v)
        for i,f in enumerate(fly):
            for k in range(6): wrf(e,0x647dc8+i*0x90+0x50+4*(k%6),f[k])
            e.wr(0x647dc8+i*0x90+0x4c,f[6],1,False)
    return [fb(a),fb(b),idx],init,None
over={'Scroller_SetMatrix':lambda e,a:M}
check(0x44089d,'Scroller_PlayFlyBy',gen,iters=int(os.environ.get('ITERS','300')),over=over,retcmp=False)
