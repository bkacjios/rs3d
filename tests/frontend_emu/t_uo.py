from eqv import *
import struct
SL=0x7e5000
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
def gen(rng,it):
    id_=rng.randrange(0,3)|rng.choice([0,0x100])
    kind=rng.randrange(0,9)
    mode=rng.choice(['both','none','pos','out'])
    base=[0x7e3000,0x7e3100]
    pv=[rng.choice([0.0,1.5,-2.0,0.3]) for _ in range(3)]; ov=[rng.choice([0.0,1.0,-0.7,0.3,2.5]) for _ in range(3)]
    ref=rng.choice([0xffff,0x12])
    seed=rng.randrange(1<<31)
    def init(e):
        e.wr(0x647630,SL,4,False)
        for i in range(3): e.wr(SL+i*0x13c+0x50,0x7e4000,4,False); e.wr(SL+i*0x13c+0xb8,ref,2,False)
        for k in range(3): wrf(e,0x7e3000+4*k,pv[k]); wrf(e,0x7e3100+4*k,ov[k])
        e.wr(0x704cc4,0x7e2000,4,False); e.wr(0x704cc8,0x7e2400,4,False)
        for i in range(3): e.wr(0x646800+4*i,0x7e2800+i*0x100,4,False)
        e.wr(0x7e8000,seed,4,False)
    pos=base[0] if mode in('both','pos') else 0
    out=base[1] if mode in('both','out') else 0
    return [id_&0xffff|(0x5500<<16 if it%2 else 0),kind|0x7700,pos,out],init,None
def rnd(e):
    v=e.rd(0x7e8000,4); v=(v*214013+2531011)&0xffffffff; e.wr(0x7e8000,v,4,False); return (v>>16)&0x7fff
def ip(e,a):
    for k in range(32): e.wr(a[0]+4*k,0x1000+k,4,False)
    return 0
def fr(e,a):
    for k in range(12): wrf(e,a[0]+4*k,0.25*k+0.5)
    return 0
cnt=[0]
def ce(e,a): cnt[0]+=1; return 0x30+cnt[0]
def mk(e,a): return 0x500+(a[1]&0xff)
over={'Particle_InitParams':ip,'Frame_FromMatrix':fr,'Particle_CreateEmitter':ce,'Obj_MakeRef':mk}
DEREF['Particle_InitParams']=[(0,0),(1,12)]
DEREF['Frame_FromMatrix']=[(0,0)]
DEREF['Particle_CreateEmitter']=[(0,32)]
import eqv
_o=eqv.runside
def rs(*a,**k):
    cnt[0]=0; return _o(*a,**k)
eqv.runside=rs
ex={0x59dcb0:rnd}
check(0x430956,'Cutscene_UpdateObject',gen,iters=500,over=over,extra_o=ex,extra_m=ex,retcmp=False)
