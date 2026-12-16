from eqv import *
import struct
S=0x7e6000; SL=0x7e5000
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
def gen(rng,it):
    fl=rng.choice([0,0x40,0x80,0xc0]); id_=rng.randrange(0,4)|rng.choice([0,0x100])
    ty=rng.choice([0x1a,0x1b,1,2,5]); t=rng.choice([0.0,0.3,1.5])
    vals=[F(rng.choice([0.0,1.0,-2.5,8.0,0.37])) for _ in range(20)]
    name=rng.choice([b'l_x',b'abc'])
    def init(e):
        e.wr(0x647630,SL,4,False)
        for i in range(4): e.wr(SL+i*0x13c+2,ty if i==(id_&0xff) else 1,1,False)
        rec=S+0x13d8+(id_&0xff)*0x4c
        for k in range(0x4c): e.wr(rec+k,0,1,False)
        for k,v in enumerate(vals): e.wr(rec+0x20+(k%16)*4 if k<16 else rec+0x20,v,4,False)
        e.wr(rec+0x1f,fl,1,False)
        for i,b in enumerate(name+b'\0'): e.wr(rec+i,b,1,False)
        for k in range(0,0x30): pass
        for i in range(8): e.wr(0x5ecfdc+i*0x5c if False else 0x7e5f00+i,0,1,False)
        wrf(e,0x64761c,1.7)
    return [S,id_,0x7e7000,F(t)],init,None
cnt=[0]
def po(e,a):
    cnt[0]+=1
    e.wr(a[1],F(0.5*(cnt[0]%7)-1.0),4,False); return 0
def bd(e,a):
    return 0 if e.rd(a[0],1)==ord('l') else 1
over={'Cutscene_PlaceObject':po,'Cutscene_BytesDiffer':bd}
DEREF['Cutscene_PlaceObject']=[(1,0)]
DEREF['hal_QuatFromAxisAngle']=[(0,0),(1,3)]
DEREF['hal_MtxMulQuat']=[(1,4)]
class _R:  # reset counter per run
    pass
import eqv
_o=eqv.runside
def rs(*a,**k):
    cnt[0]=0; return _o(*a,**k)
eqv.runside=rs
check(0x42c402,'Cutscene_AttachObject',gen,iters=300,over=over,ignore=('Cutscene_BytesDiffer',))
