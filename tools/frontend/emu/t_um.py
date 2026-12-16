from eqv import *
def rnd(e):
    v=e.rd(0x7e8000,4); v=(v*214013+2531011)&0xffffffff; e.wr(0x7e8000,v,4,False); return (v>>16)&0x7fff
ex={0x59dcb0:rnd}
def gen(rng,it):
    F=lambda: rng.choice([0.0,0.05,0.09,0.3,0.5,0.85,1.0,2.0,-0.5,-0.2,7.0,rng.uniform(-3,10)])
    vals={a:F() for a in (0x649198,0x6491b0,0x6491cc,0x648848,0x6491d0,0x64926c)}
    vals[0x6491d0]=rng.choice([0.09,0.5,0.8,0.85,0.01,0.79])
    b={0x6491b4:rng.choice([2,3,4,1,0]),0x6491bc:rng.choice([0,1,2,3]),0x649054:rng.choice([0,1]),0x6490bc:rng.randrange(0,20)}
    mask=rng.randrange(0,1<<10); seed=rng.randrange(1<<31); dt=rng.choice([0.0,0.03,0.0166,0.5])
    sc=[rng.uniform(0.5,2) for _ in range(18)]; xy=[rng.randrange(-300,300) for _ in range(18)]
    a0=rng.randrange(256); b0=rng.randrange(256); s2=rng.randrange(256); s3=rng.randrange(256)
    def init(e):
        for a,v in vals.items(): wrf(e,a,v)
        for a,v in b.items(): e.wr(a,v,1,False)
        e.wr(0x7e8000,seed,4,False)
        e.wr(0x648e98,0x7f0000,4,False); e.wr(0x6486e4,0x7f1000,4,False)
        e.wr(0x7f002f,a0,1,False); e.wr(0x7f102f,b0,1,False)
        for i in range(9):
            wrf(e,0x5f24e8+4*i,sc[i]); wrf(e,0x5f2510+4*i,sc[9+i])
            e.wr(0x649100+4*i,xy[2*i]&0xffff,2,False); e.wr(0x649102+4*i,xy[2*i+1]&0xffff,2,False)
        e.wr(0x6490fc,s2,4,False)
        e.wr(0x6486d8,0x1234,4,False)
    import struct
    return [struct.unpack('<I',struct.pack('<f',dt))[0]],init,None
def csmooth(e,a):
    import struct
    x=struct.unpack('<f',struct.pack('<I',a[0]))[0]; return x*x*(3-2*x)
over={'Math_SmoothStep':csmooth,'Level_GetCraftMaskBasic':lambda e,a:0x1ff^(a[0]*37&0x1ff)}
check(0x44953f,'Bridge_UpdateModels',gen,iters=300,over=over,retcmp=False,extra_o=ex,extra_m=ex)
import random
a,i,f=gen(random.Random(1),0)
ro=runside('o',0x44953f,a,i,over,extra=ex); rm=runside('m',SYMS['Bridge_UpdateModels'],a,i,over,extra=ex)
print([ (n,v) for n,v in ro[1]][:8]); print([(n,v) for n,v in rm[1]][:8])
import struct
for k in (0x6487bc,0x6487c0,0x6487c4,0x6491b0):
    print(hex(k),[hex(x[0].get(k+j,-1)) if k+j in x[0] else None for x in (ro,rm) for j in range(4)])
