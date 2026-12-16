from eqv import *
import struct
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def gen(rng,it):
    t=rng.choice([0.0,0.05,0.06,0.5,1.0,0.77]); tm=rng.choice([0.0,3.5,40.25,123.7,999.1]); head=rng.choice([0,0x7e5000])
    def init(e):
        e.wr(0x6493f8,0x7e2000,4,False); e.wr(0x64a478,0x7e3000,4,False); e.wr(0x7e3000,0x7e4000,4,False)
        e.wr(0x7e6000,head,4,False)
        if head: e.wr(0x7e5004,0,4,False)
    return [0x7e6000,fb(t),fb(tm)],init,None
DEREF['Glow_MapCanopy']=[(1,0),(2,3)]
check(0x4576e9,'Tally_UpdateFlash',gen,iters=60,over={'Math_SmoothStep':lambda e,a:(a[0]*0.5)},retcmp=False)
