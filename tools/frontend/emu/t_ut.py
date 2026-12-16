from eqv import *
import struct,math
CALLEES[0x583e90]['conv']='thiscall'; CALLEES[0x583f70]['conv']='thiscall'
S=0x7e6000; SL=0x7e5000; V=0x7e7000
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
def gen(rng,it):
    n=rng.randrange(0,4)
    recs=[rng.choice([0,0x80,0x80|0x3f,0x3f,0x80|rng.randrange(0,3),rng.randrange(0,3)]) for _ in range(n)]
    dt=rng.choice([0.0,0.3,1.7]); gd=rng.choice([0.0,0.25])
    sl=[dict(f0=rng.choice([0,0,1]),f3=rng.randrange(8),ty=rng.randrange(3),inst=rng.choice([0,1,1,1]),
             w58=rng.choice([0xffff,5]),f54=rng.choice([0,0,1]),f104=rng.choice([0xff,3]),sc=rng.choice([0.5,2.0]),sp=rng.choice([0.5,1.0,3.3])) for _ in range(4)]
    head=rng.choice([0,0x7e9000])
    def init(e):
        e.wr(0x647630,SL,4,False); e.wr(S+0x4a,n,2,False)
        e.wr(V,head,4,False); e.wr(0x647624,0x7e3333,4,False)
        for i,r in enumerate(recs): e.wr(S+0x13f7+i*0x4c,r,1,False)
        for i,s in enumerate(sl):
            b=SL+i*0x13c
            e.wr(b,s['f0'],1,False); e.wr(b+3,s['f3'],1,False); e.wr(b+2,s['ty'],1,False)
            inst=0x7e4000+i*0x100 if s['inst'] else 0
            e.wr(b+0x50,inst,4,False); e.wr(b+0x54,s['f54'],4,False); e.wr(b+0x58,s['w58'],4,False)
            e.wr(b+0x6c,0x7e3100+i,4,False); e.wr(b+0x60,0x7e3200+i,4,False)
            wrf(e,b+0x64,s['sc']); wrf(e,b+0x68,s['sp']); e.wr(b+0x104,s['f104'],1,False)
            if inst: e.wr(inst,0x7e4800,4,False)
        wrf(e,0x7e4844,3.0)
    return [V,S,F(dt),F(gd)],init,None
def fr(e,a):
    for k in range(12): wrf(e,a[0]+4*k,0.5*k+1)
    return 0
cnt=[0]
def sph(e,a):
    cnt[0]=(cnt[0]*5+3)%7; return 1 if cnt[0]%3 else 0
def fmod_(e):
    x=struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
    y=struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff+8,8).to_bytes(8,'little'))[0]
    e.log.append(('fmod',x,y)); e.st.append(math.fmod(x,y)); return 0
over={'Frame_FromMatrix':fr,'hal_SphereInView':sph}
DEREF['Frame_FromMatrix']=[(0,0)]
DEREF['Shadow_Draw']=[(2,12)]
DEREF['hal_SphereInView']=[(4,0)]
import eqv
_o=eqv.runside
def rs(*a,**k):
    cnt[0]=0; return _o(*a,**k)
eqv.runside=rs
ex={0x59e3d0:fmod_}
check(0x42bcf4,'Cutscene_UpdateTracks',gen,iters=400,over=over,extra_o=ex,extra_m=ex,retcmp=False)
