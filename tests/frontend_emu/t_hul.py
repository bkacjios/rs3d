# Hangar_UpdateLights 0x443637: 8 floor lights + flagged entries, random positions/flags/visibility
from eqv import *
import struct,random as R
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(x): return struct.unpack('<f',struct.pack('<I',x))[0]
ENT=0x7e4000; INS=0x7e8000; MDL=0x7e9000
st={'k':0}
def gen(rng,it):
    nent=rng.choice([0,1,3,9]); 
    rows=[]
    for i in range(9):
        rows.append(dict(pos=[rng.uniform(-50,50),rng.choice([26.0,29.35,rng.uniform(20,40),rng.uniform(0,60)]),rng.uniform(-50,50)],
            rot=[rng.uniform(-180,180) for _ in range(3)],
            flags=rng.choice([0,0x40,0x80,0xc0,0x140,0x1040,0x10c0,0x1140,0x8,0xc8,0x100,0x1000]),
            box=[rng.uniform(-10,10) for _ in range(6)]))
    ly=[rng.choice([0.0,rows[[3,5,2,4,1,6,7,8][i]]['pos'][1],rng.uniform(0,60)]) for i in range(8)]
    seq=[rng.choice([0,1,1]) for _ in range(40)]
    head=rng.choice([0,0x7ec000]); oa=rng.choice([0,1]); ob=rng.choice([0,1])
    def init(e):
        st['k']=0; st['seq']=seq
        e.wr(0x6482fc,ENT,4,False); e.wr(0x6484dc,nent,2,False)
        for i,r in enumerate(rows):
            a=ENT+i*0x260
            for j in range(3): wrf(e,a+0xc+4*j,r['pos'][j]); wrf(e,a+0x18+4*j,r['rot'][j])
            e.wr(a+0x40,r['flags'],2,False); e.wr(a+4,INS+i*0x100,4,False); e.wr(INS+i*0x100,MDL+i*0x100,4,False)
            for j in range(6): wrf(e,MDL+i*0x100+0x5c+4*j,r['box'][j])
            e.wr(a+0x48,0x11111111,4,False)
        for i in range(8): wrf(e,0x648410+4*i,ly[i])
        e.wr(0x648430,head,4,False); e.wr(0x6482f8,oa,1,False); e.wr(0x648694,ob,1,False)
    return [],init,None
def sv(e,a): v=st['seq'][st['k']%40]; st['k']+=1; return v
def fab(e):
    v=struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
    e.log.append(('fabs',v)); e.st.append(abs(v)); return 0
over={'hal_SphereInView':sv,'Frustum_TestBox':sv}
DEREF['hal_SphereInView']=[(2,3),(4,0)]
DEREF['hal_MtxSetScale']=[]
check(0x443637,'Hangar_UpdateLights',gen,iters=int(os.environ.get('ITERS','300')),over=over,limit=500000,retcmp=False,
      extra_o={0x59e160:fab},extra_m={0x59e160:fab})
