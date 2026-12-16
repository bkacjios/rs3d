from eqv import *
import struct
S=0x7e6000; SL=0x7e5000
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
CALLEES[0x5933da]['conv']='fastcall' if 0x5933da in CALLEES else None
def gen(rng,it):
    n=rng.randrange(1,6)
    evs=[]
    for i in range(n):
        t=rng.choice(list(range(0,0x17)))
        ops=[rng.choice([0,1,2,3,5,0xd,0xf,0x10,0x7f,300,rng.randrange(1,20),0x1ff]) for _ in range(4)]
        if t in(5,): ops[2]=rng.choice([0,1,2,3,4,7])
        if t==8: ops[1]=rng.choice([0,3,0xd,0xe,0xf,0x20])
        evs.append((t,rng.randrange(0,6)*10,ops))
    evs.sort(key=lambda e:e[1])
    idx=rng.choice([0,0,3,198,199,200])
    idv=rng.choice([0,10,25,100])
    c=rng.choice([0,0,1]); a=rng.randrange(256); lvl=rng.choice([0x13,5])
    cnt=rng.choice([n,n,250,2])
    seq=[rng.choice([-1,-1,7]) for _ in range(4)]; fx=[rng.choice([-1,5]) for _ in range(4)]
    inst=[rng.choice([0,1]) for _ in range(8)]; ty=[rng.choice([0xb,1]) for _ in range(8)]
    def init(e):
        e.wr(0x647630,SL,4,False); e.wr(S+0x4a,rng_cnt:=rng.choice([2,9]) if False else 9,2,False)
        e.wr(S+0x4e,cnt,2,False); wrf(e,S+0x50,2.0); wrf(e,S+0x54,3.0)
        e.wr(0x64775c,idx,2,False); e.wr(0x704264,lvl,4,False); e.wr(0x5ecd14,0x123,4,False)
        for i,(t,tm,ops) in enumerate(evs):
            b=S+0x58+(idx+i)*0x18 if idx+i<200 else S
            if idx+i>=199: continue
            e.wr(b,t,4,False); e.wr(b+4,tm,4,False)
            for k,o in enumerate(ops): e.wr(b+8+4*k,o,4,False)
            e.wr(b+0x18-0,0,0) if False else None
        for i in range(4): e.wr(0x646810+4*i,seq[i]&0xffffffff,4,False); e.wr(0x647648+4*i,fx[i]&0xffffffff,4,False)
        for i in range(8):
            e.wr(SL+i*0x13c+0x50,0x7e4000 if inst[i] else 0,4,False); e.wr(SL+i*0x13c+2,ty[i],1,False)
        for i in range(16): e.wr(0x5ece10+4*i,100+i,2,False)
        e.wr(0x7e8000,rng.randrange(1<<31) if False else 12345,4,False)
    return [S,idv,a,0x77,c],init,None
def rnd(e):
    v=e.rd(0x7e8000,4); v=(v*214013+2531011)&0xffffffff; e.wr(0x7e8000,v,4,False); return (v>>16)&0x7fff
def rcd(e,a):
    for k in range(3): wrf(e,a[0]+4*k,0.3*k); wrf(e,a[1]+4*k,0.1+k)
    return 0
def rr(e,a): wrf(e,a[0],4.5); return 0
def fr(e,a):
    for k in range(12): wrf(e,a[0]+4*k,0.25*k+0.5)
    return 0
def loc(e,a):
    for k in range(12): wrf(e,a[3]+4*k,0.25*k+0.5)
    return (a[2]*3+1)&1
def fn(e,a): return (a[2]+len(str(a[1])))&1
over={'Sfx_RandomConeDir':rcd,'Sfx_RandomRange':rr,'Frame_FromMatrix':fr,'Model_GetLocator':loc,'Cutscene_FindNode':fn,
      'Cutscene_FindGroup':lambda e,a:3,'sndSeqPlay':lambda e,a:0x40+(a[1]&0xffff),'sndFXStart':lambda e,a:0x70+(a[1]&0xff)}
DEREF['Explosion_Spawn']=[(0,3)]
DEREF['Sfx_RandomConeDir']=[(0,0),(1,0)]
DEREF['Sfx_RandomRange']=[(0,0)]
DEREF['Frame_FromMatrix']=[(0,0)]
DEREF['hal_VecNormalize']=[(0,3)]
DEREF['Sfx_SpawnDebris']=[(0,3),(1,3)]
DEREF['Sfx_SpawnExplosionFlash']=[(1,3),(2,3),(3,1)]
DEREF['Weapon_Fire']=[(2,12),(3,3)]
DEREF['Model_GetLocator']=[(3,0)]
ex={0x59dcb0:rnd}
check(0x42ca35,'Cutscene_ProcessEvent',gen,iters=1500,over=over,extra_o=ex,extra_m=ex,retcmp=False,limit=200000)
