from eqv import *
import struct
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
def gen(rng,it):
    t=rng.choice([0.0,0.05,0.06,0.5,1.0,2.0,rng.random()*3])
    vals=[[rng.randrange(-300,300)&0xffff,rng.randrange(-300,300)&0xffff,F(rng.random()*2),rng.choice([0,1,1]),F(rng.random()),F(rng.random()*1.5),F(rng.random()*400-100)] for i in range(3)]
    hd=rng.choice([0,0x7e9000])
    def init(e):
        for i in range(3):
            s=0x64a880+i*0x48
            v=vals[i]; e.wr(s+4,v[0],2,False); e.wr(s+6,v[1],2,False)
            e.wr(s+8,v[2],4,False); e.wr(s+0x15,v[3],1,False)
            e.wr(s+0x18,v[4],4,False); e.wr(s+0x1c,v[5],4,False); e.wr(s+0x44,v[6],4,False)
            e.wr(0x6493f8+4*i,0x7e4000+i*0x100,4,False)
        e.wr(0x64970c,hd,4,False)
    return [0,F(t)],init,None
def ss(e,a):
    x=struct.unpack('<f',struct.pack('<I',a[0]))[0]; return x*x*(3-2*x)
over={'Math_SmoothStep':ss}
for n in ('hal_MtxSetScale','hal_MtxRotateX','hal_MtxRotateY','hal_MtxRotateZ','hal_MtxAddTranslation'): DEREF[n]=[(0,0)]
import math
def rdd(e,o): return struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff+o,8).to_bytes(8,'little'))[0]
def fmod_(e):
    x=rdd(e,0);y=rdd(e,8); e.log.append(('fmod',x,y)); e.st.append(math.fmod(x,y)); return 0
def fabs_(e):
    x=rdd(e,0); e.log.append(('fabs',x)); e.st.append(abs(x)); return 0
ex={0x59e3d0:fmod_,0x59e160:fabs_}
check(0x4505f2,'Title_UpdateLogoFade',gen,iters=300,over=over,retcmp=False,extra_o=ex,extra_m=ex)
