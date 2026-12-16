# Hangar_DrawObjects 0x44624c: animate all hangar entries (spline, wobble, slide, drift, glow, 3d sound, visibility)
from eqv import *
import struct,math
ENT=0x7e2000; INS=0x7e8000
def gen(rng,it):
    n=rng.choice([0,1,2,4,6,8])
    fl=[0,1,2,3,0x201,0x401,0x601,0x801,0x2,0x401,0x1,0x0,0x201,0x41,0x400]
    def fv(): return rng.choice([0.0,1.0,-1.0,rng.uniform(-20,20),rng.uniform(-60,60),14.0,-14.0,float('nan')]) if rng.random()<0.05 else rng.choice([0.0,1.0,rng.uniform(-20,20),rng.uniform(-60,60),13.99,14.01,-14.01,-49.9,-50.2])
    rows=[]
    for i in range(8):
        rows.append(dict(flags=rng.choice(fl)|rng.choice([0,0,0,0x800]),x=[fv() for _ in range(0x60)],
            len=rng.choice([0.0,-1.0,5.0,rng.uniform(0.1,10)]),cur=rng.choice([0.0,rng.uniform(0,12),4.99,5.0]),
            w218=rng.choice([0,1]),w256=rng.choice([0,0,1,0xffff,2]),w254=rng.randrange(65536),bias=rng.choice([0,0,rng.uniform(-16,16),rng.uniform(-16,16)]),b25b=rng.randrange(256)))
    G=dict(dt=rng.choice([0.016,0.03,1.0,rng.uniform(0,3)]),clock=rng.uniform(0,500),pe=rng.randrange(0,8),pg=rng.uniform(0,9),
           sa=rng.randrange(0,max(n,1)),da=rng.randrange(0,9),db=rng.randrange(0,9),oa=rng.randrange(0,9),ob=rng.randrange(0,9),
           A=rng.choice([0,1]),B=rng.choice([0,1]),one=rng.uniform(0,2))
    def init(e):
        e.wr(0x6482fc,ENT,4,False); e.wr(0x6484dc,n,2,False)
        for i,r in enumerate(rows):
            a=ENT+i*0x260
            for j in range(0x60): 
                if 4*j in (0x40,): continue
                wrf(e,a+4*j,r['x'][j])
            e.wr(a+4,INS+i*0x100,4,False); e.wr(a+8,INS+0x800+i*0x40,4,False); e.wr(a+0x40,r['flags'],2,False)
            wrf(e,a+0x204,r['cur']); wrf(e,a+0x208,r['len']); e.wr(a+0x218,r['w218'],4,False)
            e.wr(a+0x256,r['w256'],2,False); e.wr(a+0x254,r['w254'],2,False); e.wr(a+0x25b,r['b25b'],1,False)
            e.wr(a+0x259,0x55,1,False)
            if r['bias']: wrf(e,a+0xc,r['bias'])
        wrf(e,0x64830c,G['dt']); wrf(e,0x6485d8,G['clock']); e.wr(0x648164,G['pe'],1,False); wrf(e,0x6481f8,G['pg'])
        for k,ad in (('sa',0x6485e4),('da',0x6481f0),('db',0x6484b0),('oa',0x6485dc),('ob',0x6485e0)): e.wr(ad,G[k],2,False)
        e.wr(0x6482f8,G['A'],1,False); e.wr(0x648694,G['B'],1,False); wrf(e,0x5f1a44,G['one']) if False else None
    return [],init,None
def sinf(e):
    v=struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
    r=math.sin(v) if math.isfinite(v) else float('nan'); e.log.append(('sin',v)); e.st.append(r); return 0
over={'sndCheckEmitter':lambda e,a:0x1234+(a[0]&0xff)}
DEREF['hal_MtxSetScale']=[]
check(0x44624c,'Hangar_DrawObjects',gen,iters=int(os.environ.get('ITERS','300')),over=over,limit=800000,retcmp=False,
      extra_o={0x59e334:sinf},extra_m={0x59e334:sinf})
