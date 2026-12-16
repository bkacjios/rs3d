from eqv import *
def gen(rng,it):
    g=rng.choice([0.0,0.25,1.0,0.7]); yaw=rng.uniform(-90,90); pl=rng.uniform(0,50); head=rng.choice([0,0x7e0000]); seed=rng.randrange(1<<31)
    def init(e):
        wrf(e,0x648848,g); wrf(e,0x6486dc,yaw); wrf(e,0x6491b0,pl); e.wr(0x649130,head,4,False)
        e.wr(0x7e8000,seed,4,False)
    return [],init,None
DEREF['hal_VecCross']=[(0,0),(1,3),(2,3)]; DEREF['hal_QuatFromAxisAngle']=[(0,0),(1,3)]; DEREF['hal_MtxMulQuat']=[(1,0)]
def rnd(e):
    v=e.rd(0x7e8000,4); v=(v*214013+2531011)&0xffffffff; e.wr(0x7e8000,v,4,False); return (v>>16)&0x7fff
ex={0x59dcb0:rnd}
check(0x448cbb,'Bridge_UpdateCamera',gen,iters=40,over={'Math_SmoothStep':lambda e,a:(a[0]*0.5)},retcmp=False,extra_o=ex,extra_m=ex)
import random
a,i,f=gen(random.Random(3),0)
ro=runside('o',0x448cbb,a,i,{'Math_SmoothStep':lambda e,a:(a[0]*0.5)},extra=ex); rm=runside('m',SYMS['Bridge_UpdateCamera'],a,i,{'Math_SmoothStep':lambda e,a:(a[0]*0.5)},extra=ex)
import struct
def fm(x):
    return (x[0],)+tuple(hex(v) for v in x[1:]) if len(x)>1 else x
for k,(x,y) in enumerate(zip(ro[1],rm[1])):
    print(k,fm(x),'|',fm(y), '' if x==y else '<<<')
