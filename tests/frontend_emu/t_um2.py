from eqv import *
import struct
V=0x7e7000; M=0x6468b8
import os
ST=[int(x) for x in os.environ.get('ST','0,0,1,2,3,4,4,5').split(',')]
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
def gen(rng,it):
    dt=rng.choice([0.0,0.02,0.2,0.5])
    recs=[]
    for i in range(64):
        st=rng.choice(ST)
        recs.append(dict(st=st,sub=rng.choice([1,2,3]) if st==1 else rng.choice([0,1,2]),
           pos=[rng.choice([0.0,1.5,-3.0]) for _ in range(3)],sp=[rng.choice([0.5,2.0,10.0,0.01]) for _ in range(3)],
           sb=rng.choice([1.0,2.5]),ss=rng.choice([2.0,8.0]),life=rng.choice([0.0,0.01,0.8,5.0,99.0]),
           t=rng.choice([0.0,0.1,0.29,0.31,0.9,1.5,2.5,3.5]),inst=0x7e3000+0x400*(i%4)))
    seed=rng.randrange(1<<31); head=rng.choice([0,0x7e9000])
    def init(e):
        e.wr(V,head,4,False); e.wr(0x7e8000,seed,4,False)
        for i,r in enumerate(recs):
            b=M+i*0x30
            e.wr(b,r['st'],2,False); e.wr(b+2,r['sub'],2,False)
            for k in range(3): wrf(e,b+4+4*k,r['pos'][k]); wrf(e,b+0x10+4*k,r['sp'][k])
            wrf(e,b+0x1c,r['sb']); wrf(e,b+0x20,r['ss']); wrf(e,b+0x24,r['life']); wrf(e,b+0x28,r['t']); e.wr(b+0x2c,r['inst'],4,False)
    return [V,F(dt)],init,None
def rnd(e):
    v=e.rd(0x7e8000,4); v=(v*214013+2531011)&0xffffffff; e.wr(0x7e8000,v,4,False); return (v>>16)&0x7fff
def rcd(e,a):
    for k in range(3): wrf(e,a[0]+4*k,0.3*k); wrf(e,a[1]+4*k,0.1+k)
    return 0
def rr(e,a): wrf(e,a[0],4.5); return 0
def ss(e,a):
    x=struct.unpack('<f',struct.pack('<I',a[0]))[0]; return x*x*(3-2*x)
def ffm(e,a):
    p=a[0]
    e.log.append(('ffm',e.rd(p,2),e.rd(p+2,2),e.rd(p+4,4),e.rd(p+8,4),e.rd(p+12,4),e.rd(p+0x24,4),e.rd(p+0x28,4)))
    return 0
over={'Sfx_RandomConeDir':rcd,'Sfx_RandomRange':rr,'Math_SmoothStep':ss,'Model_CreateInst':lambda e,a:0x7e3800,'Cutscene_FindFreeMissile':ffm}
DEREF['Explosion_Spawn']=[(0,3)]
DEREF['Sfx_RandomConeDir']=[(0,0),(1,0)]
DEREF['Sfx_SpawnDebris']=[(1,3)]
DEREF['Sfx_SpawnExplosionFlash']=[(1,3),(2,3),(3,2)]
DEREF['sndAddEmitter']=[(1,3),(2,3)]
DEREF['Model_CreateInst']=[(0,-1)]
DEREF['Cutscene_UpdateObject']=[(3,3)]
DEREF['Sfx_RandomRange']=[(0,0)]
ex={0x59dcb0:rnd}
check(0x42ff98,'Cutscene_UpdateMissiles',gen,iters=200,over=over,extra_o=ex,extra_m=ex,retcmp=False,ignore=('Cutscene_FindFreeMissile','Model_CreateInst'),limit=200000)
