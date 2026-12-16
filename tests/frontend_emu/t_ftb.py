from eqv import *
import struct
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(b): return struct.unpack('<f',struct.pack('<I',b&M32))[0]
V=0x7e6000; M=0x7e6400; MN=0x7e6500; MX=0x7e6600
def rdf(e,a): return bf(e.rd(a,4))
def gen(rng,it):
    near=rng.choice([0.1,1.0,5.0,rng.uniform(0,20)])
    sk=rng.choice([0,0,1,0xff])
    mn=[rng.uniform(-30,5) for _ in range(3)]; mx=[a+rng.uniform(0.1,40) for a in mn]
    if it%9==0: mn[2]=0.0; mx[2]=rng.uniform(0.5,3)
    sc=rng.choice([0.05,0.3,1.0,3.0])
    mat=[sc*rng.uniform(-1,1) for _ in range(9)]+[rng.uniform(-40,40),rng.uniform(-40,40),rng.uniform(-20,60)]
    if it%5==0: mat=[1,0,0,0,1,0,0,0,1,0,0,rng.choice([0,2,10,30,-10])]
    view=[rng.uniform(-3,3) for _ in range(12)]
    def init(e):
        wrf(e,V+0x24,near)
        for k,v in enumerate(view): wrf(e,V+0x2c+4*k,v)
        for k,v in enumerate(mat): wrf(e,M+4*k,v)
        for k in range(3): wrf(e,MN+4*k,mn[k]); wrf(e,MX+4*k,mx[k])
    return [V,M,MN,MX,sk],init,None
def mul(e,a):
    A,B,O=a[0],a[1],a[2]
    for k in range(12): wrf(e,O+4*k,rdf(e,B+4*k)+(rdf(e,A+4*k)*0.01 if k>=9 else 0))
    return 0
def xform(e,a):
    m,i,o=a[0],a[1],a[2]; Mx=[rdf(e,m+4*k) for k in range(12)]; v=[rdf(e,i+4*k) for k in range(3)]
    for r in range(3): wrf(e,o+4*r,Mx[r*3]*v[0]+Mx[r*3+1]*v[1]+Mx[r*3+2]*v[2]+Mx[9+r])
    return 0
def fabs_(e):
    import struct as _s; _v=_s.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
    e.st.append(abs(_v)); return 0
DEREF['hal_MtxMul']=[(0,12),(1,12),(2,0)]
DEREF['hal_MtxTransformPoint']=[(0,12),(1,3),(2,0)]
over={'hal_MtxMul':mul,'hal_MtxTransformPoint':xform}
n=int(os.environ.get('ITERS','600'))
check(0x43da43,'Frustum_TestBox',gen,iters=n,over=over,extra_o={0x59e160:fabs_},extra_m={0x59e160:fabs_},retmask=0xff,limit=40000)
