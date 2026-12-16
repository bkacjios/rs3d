from eqv import *
import struct
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
S=0x7e6000
def gen(rng,it):
    w=rng.choice([1,3,8,20,40]); r=rng.choice([0,1,2,5]); mode=rng.choice([0,1,0,1,2])
    t=rng.choice([0.0,0.5,1.0,2.0,5.0,w+1.0,w+3.0,w+2.5,rng.uniform(0,w+6)]); dt=rng.choice([0.0,0.016,0.1,rng.uniform(0,0.3)])
    last=rng.choice([0xcdcd,0xffffffff,0,1,3,rng.randrange(0,w+3)])
    rnd=[rng.randrange(65536) for _ in range(4*(w*r+2))]
    def init(e):
        wrf(e,S,t); e.wr(S+4,0x7e7000,4,False); e.wr(S+8,0x7e8000,4,False); e.wr(S+12,mode,1,False); e.wr(S+16,last,4,False)
        for base,dat,p0,p1 in ((0x7e7000,0x7e7100,0x7e7400,0x7e7800),(0x7e8000,0x7e8100,0x7e8400,0x7e8800)):
            e.wr(base+0xc,dat,4,False); e.wr(dat+8,w,2,False); e.wr(dat+0xa,r,2,False); e.wr(dat+0xc,p0,4,False); e.wr(base+0x14,p1,4,False)
            for k in range(w*r+2):
                e.wr(p0+2*k,rnd[4*k+(base>>15&1)],2,False); e.wr(p1+2*k,rnd[4*k+2+(base>>15&1)],2,False)
    return [S,fb(dt)],init,None
DEREF['Starfield_BuildMesh']=[(0,0)]
check(0x453027,'Star_Update',gen,iters=int(os.environ.get('ITERS','500')),over={},retmask=0xff,limit=60000)
