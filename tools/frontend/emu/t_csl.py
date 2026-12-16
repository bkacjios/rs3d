from eqv import *
import struct
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(b): return struct.unpack('<f',struct.pack('<I',b&M32))[0]
S=0x7e6000; OFF=0x7e6100; OUT=0x7e6200; ANG=0x7e6300
CALLEES[0x568020]['conv']='stdcall'
def rdf(e,a): return bf(e.rd(a,4))
def gen(rng,it):
    t=rng.choice([0.0,0.3,1.0,0.77,rng.random(),rng.random()*1.1])
    smooth=rng.choice([1.0,0.5,0.25,rng.uniform(0,2)])
    off=[rng.uniform(-50,50) for _ in range(3)]
    ang=[rng.uniform(-180,180) for _ in range(3)]
    if it%7==0: ang[1]=rng.choice([179.0,-179.0,170.0,-170.0,0.0])
    # spline stub: position = base + t * dir, dir sign pattern covers all quadrants
    sx,sy,sz=[rng.choice([-1,1])*rng.uniform(0.2,30) for _ in range(3)]
    if it%11==0: sy=0.0
    if it%13==0: sx=0.0
    bx,by,bz=[rng.uniform(-100,100) for _ in range(3)]
    def init(e):
        for k,v in enumerate(off): wrf(e,OFF+4*k,v)
        for k,v in enumerate(ang): wrf(e,ANG+4*k,v)
        for k,v in enumerate((bx,by,bz,sx,sy,sz)): wrf(e,S+4*k,v)
    return [S,OFF,OUT,ANG,fb(smooth),fb(1.0),fb(t)],init,None
def spline(e,a):
    t=bf(a[2]); out=a[1]
    b=[rdf(e,S+4*k) for k in range(6)]
    for k in range(3): wrf(e,out+4*k,b[k]+t*b[3+k]+0.37*t*t*b[3+(k+1)%3])
    return 0
def vnorm(e,a):
    p=a[0]; v=[rdf(e,p+4*k) for k in range(3)]
    l=math.sqrt(sum(x*x for x in v))
    if l>0:
        for k in range(3): wrf(e,p+4*k,v[k]/l)
    return l
def rotY(e,a):
    m=a[0]; d=math.radians(bf(a[1])); c,s=math.cos(d),math.sin(d)
    for k,v in enumerate([c,0,s, 0,1,0, -s,0,c, 0,0,0]): wrf(e,m+4*k,v)
    return 0
def xform(e,a):
    m,i,o=a[0],a[1],a[2]; M=[rdf(e,m+4*k) for k in range(12)]; v=[rdf(e,i+4*k) for k in range(3)]
    for r in range(3): wrf(e,o+4*r,M[r*3]*v[0]+M[r*3+1]*v[1]+M[r*3+2]*v[2]+M[9+r])
    return 0
def asin(e,a):
    x=bf(a[0]); x=max(-1.0,min(1.0,x)); return math.asin(x)
def fabs_(e): 
    import struct as _s; _v=_s.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
    e.st.append(abs(_v)); return 0
DEREF['hal_SplineEval']=[(1,0)]; DEREF['hal_VecNormalize']=[(0,3)]; DEREF['hal_MtxSetRotY']=[(0,0)]
DEREF['hal_MtxTransformPoint']=[(0,12),(1,3),(2,0)]
over={'hal_SplineEval':spline,'hal_VecNormalize':vnorm,'hal_MtxSetRotY':rotY,'hal_MtxTransformPoint':xform,'Math_Asin':asin}
check(0x43d62a,'Camera_SplineLookAtEx',gen,iters=int(os.environ.get('ITERS','400')),over=over,extra_o={0x59e160:fabs_},extra_m={0x59e160:fabs_},retcmp=False)
