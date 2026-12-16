from eqv import *
import struct,random
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
S=0x64a880
def setup(rng):
    sp=rng.choice([0.0,0.5,-0.5,1.3]); pos=rng.choice([0.0,0.2,0.5,0.7,1.0,-0.1,0.99])
    st=[rng.choice([0,1,2,3,4,4]) for _ in range(3)]
    tm=[rng.choice([0.0,0.3,1.0,-0.2,0.9]) for _ in range(3)]
    c9=rng.choice([0,1,2,0xff]); c6=rng.choice([0,1]); al=[rng.choice([1.0,0.5]) for _ in range(3)]; ids=[rng.randrange(3) for _ in range(3)]
    def init(e):
        wrf(e,0x649800,sp); wrf(e,0x64a9c8,pos); e.wr(0x64a9cc,c9,1,False)
        e.wr(0x64a968,c6,1,False); e.wr(0x6493e0,0x7e1111,4,False)
        for i in range(3):
            b=S+i*0x48
            e.wr(b,0x7e2000+i*0x100,4,False)
            e.wr(b+0x41,st[i],1,False); wrf(e,b+0x18,tm[i]); wrf(e,b+0x1c,al[i]); e.wr(b+0x20,ids[i],1,False)
            e.wr(b+0x21,0x70616d65,4,False)
            e.wr(b+0x24,0,4,False)
            e.wr(0x7e2000+i*0x100+0x14,3,4,False)
    return init
over={'Backdrop_GetLayer':lambda e,a:a[0],'Math_SmoothStep':lambda e,a:(struct.unpack('<f',struct.pack('<I',a[0]))[0]*0.7),'SaveSlots_GetSlotIndex':lambda e,a:2,
      'Backdrop_ReloadMasked':lambda e,a:e.rd(a[0]+0x14,4)&3,'Frontend_ClearByte':lambda e,a:(e.wr(a[0],e.rd(a[0],1) if False else 1,1,False) or 1)}
DEREF['Frontend_ClearByte']=[(0,0)]
DEREF['Backdrop_ReloadMasked']=[(1,2)]
def mk(args_f,name,addr,it=80):
    def gen(rng,i):
        return args_f(rng),setup(rng),None
    check(addr,name,gen,iters=it,over=over,retcmp=False)
mk(lambda rng:[fb(rng.choice([0.0,0.1,0.77,3.2,-0.4]))],'SaveSlots_Update',0x44fb8c)
mk(lambda rng:[0x7e9000,fb(rng.choice([0.0,0.1,0.016,0.5]))],'SaveSlots_UpdateScroll',0x44f911)
mk(lambda rng:[rng.randrange(0,3),0,fb(rng.choice([0.0,0.1,0.5,0.9]))],'SaveSlots_Refresh',0x44f489)
mk(lambda rng:[rng.randrange(0,3),0x7e5000,0],'SaveSlots_Refresh',0x44f489,10)
