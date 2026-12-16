# Ending_UpdateShuttle 0x45ca82: all three phases, random state, model swap incl. imp_shuttle and glow-less models
from eqv import *
import struct,random as R
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(x): return struct.unpack('<f',struct.pack('<I',x))[0]
S=0x7e6000; INST=0x7e7000; VIEW=0x7e5000
st={'r':0,'fn':0}
def gen(rng,it):
    phase=rng.choice([0,1,2,2,1,0,3])
    s1=rng.randrange(18); dt=rng.choice([0.0,0.016,0.05,0.4,1.0,rng.uniform(0,2)])
    fade=rng.choice([1.0,0.5,0.0,0.03,rng.uniform(0,1)])
    t8={0:rng.choice([0.0,0.5,0.9,0.99,1.0,1.2]),1:rng.choice([0.2,1.0]),2:rng.choice([0.0,0.01,0.3,0.99,1.0]),3:rng.choice([0.5,0.0])}[phase]
    t4=rng.choice([0.0,5.0,14.9,15.0,15.1,20.0]); spin=rng.uniform(0,400); glow=rng.choice([0,0,0x7e8000]); gcnt=rng.choice([0,0xff,1,2])
    keys=rng.choice([0,0x2000,0x1000,0xffff]); gtime=rng.choice([0.0,1.0,17.3,rng.uniform(0,3000)])
    glowmark=rng.choice([-1,5,0,32767]); rnd=[rng.randrange(1<<15) for _ in range(4)]
    headp=rng.choice([0,0x7e5800]); inst=rng.choice([0,INST])
    st['ci']=rng.choice([INST,INST,INST,0])
    sm=rng.choice([0.0,0.3,0.7,1.0])
    def init(e):
        st['r']=0; st['fn']=0
        e.wr(S,phase,1,False); e.wr(S+1,s1,1,False); wrf(e,S+4,t4); wrf(e,S+8,t8); wrf(e,S+0xc,spin)
        e.wr(S+0x10,inst,4,False); e.wr(S+0x14,glow,4,False); e.wr(S+0x18,gcnt,1,False)
        e.wr(0x7e8002,glowmark&0xffff,2,False); wrf(e,0x64a978,gtime); e.wr(VIEW,headp,4,False)
        e.wr(INST+0xc,0x1234,4,False); e.wr(INST+0x10,0x5678,4,False)
        for i in range(0x40): e.wr(INST+0x28+i,0x11*(i&7),1,False)
        e.wr(0x64a9d0,0x77777777,4,False)
    st['keys']=keys; st['sm']=sm; st['rnd']=rnd
    return [VIEW,S,fb(fade),fb(dt)],init,None
def rand_(e): v=st['rnd'][st['r']&3]; st['r']+=1; return v
def keys_(e,a): return st['keys']
def ci(e,a): return st['ci']
def fnode(e,a):
    k=st['fn']; st['fn']+=1
    e.log.append(('FindName',e.cstr(a[1])))
    e.wr(a[2],0x7e7800+0x100*k,4,False); return 0x7e7400+k
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
DEREF['Model_FindNode']=[(1,0),(2,0)]
DEREF['hal_MtxIdentity']=[(0,0)]
DEREF['Glow_Draw']=[(1,3)]
DEREF['Frame_FromMatrix']=[(1,12)]
def ident(e,a):
    for i in range(12): e.wr(a[0]+4*i,0x3f800000 if i in(0,4,8) else 0,4,False)
    return 0
over={'hal_MtxIdentity':ident,'Input_GetMenuKeys':keys_,'Model_CreateInst':ci,'Glow_Create':lambda e,a:0x7e8000,'Model_FindNode':fnode,
      'Math_SmoothStep':lambda e,a:bf(a[0])*st['sm']}
def mk(rng,it):
    st['fn']=0; return gen(rng,it)
check(0x45ca82,'Ending_UpdateShuttle',mk,iters=int(os.environ.get('ITERS','300')),over=over,
      extra_o={0x59dcb0:rand_,0x59dcf0:af},extra_m={0x59dcb0:rand_,0x59dcf0:af},retcmp=False)
