from eqv import *
import struct
C=0x7f0100
def det(e,a):
    c=e.rd(0x7e8100,4); e.wr(0x7e8100,c+1,4,False); s=e.rd(0x7e8104,4); return ((c+s)*2654435761>>11)&0xff
def parse(e,a):
    return [0,0,0x5,0xffff,0x8000][det(e,a)%5]
def gen(rng,it):
    st=rng.randrange(0,6); t=rng.choice([0,0.2,0.9,1.0,0.99]); h=rng.choice([0,0.1,5.0,-1]); fl=rng.randrange(3); f60=rng.randrange(2)
    mask=rng.choice([0,0xff,0x1234]); sd=rng.randrange(1000); a=rng.choice([0.0,0.5,1.0]); dt=rng.choice([0.0,0.0166,0.5,2.0])
    txt=bytes(rng.choice([65,126,66]) for _ in range(8))
    def init(e):
        e.wr(C,0x7f2000,4,False); wrf(e,C+8,h); wrf(e,C+0xc,t); e.wr(C+0x10,mask,4,False); e.wr(C+0x14,st,1,False); e.wr(C+0x15,fl,1,False); e.wr(C+0x60,f60,1,False)
        for i,b in enumerate(txt): e.wr(0x7f2000+i,b,1,False)
        e.wr(0x7e8100,0,4,False); e.wr(0x7e8104,sd,4,False); e.wr(0x6493e0,0x555,4,False)
    f=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
    return [C,f(a),f(dt)],init,None
over={'Credits_Parse':parse,'Credits_Layout':det,'Font_GetLayer':lambda e,a:0x7f3000+a[1]}
check(0x459b05,'Credits_Update',gen,iters=1500,over=over,retcmp=False)
