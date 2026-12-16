from eqv import *
import struct, math
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
EV=0x7e6000
def gen(rng,it):
    scene=rng.choice([0,1,2,3,4,5,6,7,8,9,10,1,3,5,6,7])
    fl=[rng.uniform(-50,50) for _ in range(40)]
    seed=rng.randrange(1<<31)
    def init(e):
        e.wr(EV+8,scene,4,False); e.wr(0x647630,0x7e5000,4,False); e.wr(0x7e8000,seed,4,False)
        e.wr(0x7e4000+4,0x7e3000,4,False); e.wr(0x7e4000+8,0x7e4100,4,False)
        for k in range(3): wrf(e,0x7e3000+4*k,fl[k]); wrf(e,0x7e4100+4*k,fl[3+k])
        e.wr(0x7e3000+0x30,0x7e3100,4,False); e.wr(0x7e3000+0x34,0x7e3300,4,False)
        e.wr(0x7e3100,0x7e3200,4,False); wrf(e,0x7e3200+0x48,abs(fl[10])+0.5); wrf(e,0x7e3300+0x28,fl[11])
        for k in range(3): wrf(e,0x7e5000+0x2ce0+4*k,fl[12+k])
    return [EV],init,None
def rnd(e):
    v=e.rd(0x7e8000,4); v=(v*214013+2531011)&0xffffffff; e.wr(0x7e8000,v,4,False); return (v>>16)&0x7fff
def rcd(e,a):
    for k in range(3): wrf(e,a[0]+4*k,0.3*k+0.1); wrf(e,a[1]+4*k,0.1+k)
    return 0
def rr(e,a): wrf(e,a[0],4.5); return 0
def co(e,a):
    if a[2]: e.wr(a[2],0x1234,2,False)
    e.log.append(('co',a[1]&0xffff)); return 0x7e4000
def ffm(e,a):
    p=a[0]; st=e.rd(p,2); l=[('ffm',st)]
    pos=[e.rd(p+4+4*k,4) for k in range(3)]
    l+=pos
    sp=[e.rd(p+0x10+4*k,4) for k in range(3)]
    if st==1: l+=[e.rd(p+2,2)]+sp+[e.rd(p+0x1c,4),e.rd(p+0x20,4),e.rd(p+0x24,4)]
    if st==2: l+=[e.rd(p+0x24,4)]
    if st==3: l+=[sp[0],e.rd(p+0x24,4)]
    if st==5: l+=sp+[e.rd(p+0x24,4),e.rd(p+0x28,4)]
    e.log.append(tuple(l)); return 0
def rdd(e,o): return struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff+o,8).to_bytes(8,'little'))[0]
def sqrt_(e): x=rdd(e,0); e.log.append(('sqrt',x)); e.st.append(math.sqrt(x)); return 0
def fabs_(e): x=rdd(e,0); e.log.append(('fabs',x)); e.st.append(abs(x)); return 0
def vn(e,a):
    return 0
def msg(e,a):
    p=a[2]; q=e.rd(p+8,4); e.log.append(('msg',a[0]&0xffff,a[1]&0xffff,e.rd(p,4),e.rd(p+4,4),tuple(e.rd(q+4*k,4) for k in range(3)))); return 0
over={'msg_SendToList':msg,'Sfx_RandomConeDir':rcd,'Sfx_RandomRange':rr,'Cutscene_CreateObject':co,'Cutscene_FindFreeMissile':ffm}
DEREF['Sfx_RandomConeDir']=[(0,0),(1,0)]
DEREF['Sfx_RandomRange']=[(0,0)]
DEREF['Cutscene_FindFreeMissile']=[(0,0)]
DEREF['msg_SendToList']=[(2,0)]
DEREF['Sfx_SpawnDebris']=[(0,3),(1,3)]
DEREF['Sfx_SpawnExplosionFlash']=[(1,3),(2,3),(3,1)]
DEREF['Sfx_SpawnSprite']=[(0,3)]
DEREF['Cutscene_UpdateObject']=[(2,3),(3,3)]
DEREF['hal_VecNormalize']=[(0,3)]
DEREF['Cutscene_CreateObject']=[(0,0),(2,0)]
ex={0x59dcb0:rnd,0x59e274:sqrt_,0x59e160:fabs_}
check(0x42f171,'Cutscene_BuildScene',gen,iters=300,over=over,extra_o=ex,extra_m=ex,retcmp=False,ignore=('Cutscene_FindFreeMissile_',),limit=200000)
