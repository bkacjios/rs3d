from eqv import *
import struct
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
def gen(rng,it):
    b=rng.choice([0.0,0.05,0.06,0.5,1.0,2.0]); c=rng.choice([0.0,3.3,100.0]); d=rng.choice([0.0,0.3,0.5,0.7,1.0])
    head=rng.choice([0,0x7e9000])
    def init(e):
        e.wr(0x7e7000,head,4,False); e.wr(0x64a5a0,0x7e3000,4,False)
    return [0x7e7000,F(b),F(c),F(d)],init,None
def ss(e,a):
    x=struct.unpack('<f',struct.pack('<I',a[0]))[0]; return x*x*(3-2*x)
cnt=[0]
def fnode(e,a):
    s=''; p=a[1]
    while e.rd(p,1): s+=chr(e.rd(p,1)); p+=1
    e.log.append(('fn',s)); return 0x7e4000+int(s[-1])*0x100
def sset(e,a):
    for k in range(12): wrf(e,a[0]+4*k,k+0.5)
    return 0
over={'Math_SmoothStep':ss,'Model_FindNode':fnode,'hal_MtxSetScale':sset}
for n in ('hal_MtxSetScale','hal_MtxPreScale','hal_MtxRotateX','hal_MtxRotateY','hal_MtxRotateZ','hal_MtxAddTranslation'): DEREF[n]=[(0,0)]
DEREF['Model_FindNode']=[(1,0)]
check(0x4503e5,'Title_CreateLayer',gen,iters=200,over=over,retcmp=False)
