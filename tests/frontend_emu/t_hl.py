from eqv import *
LAY=0x7f0000
def lay(n): return LAY+0x100*n          # FontLayer for (font0, layer n)
def gen(rng,it):
    idx=rng.randrange(0,25); slot=rng.randrange(0,25); al=rng.choice([0.0,0.3,1.0,0.77])
    mask=rng.randrange(0,1<<32); clk=rng.choice([0.0,3.5,40.25])
    tbl=[rng.choice([0,0,1,2,3]) for _ in range(25)]
    nf=rng.randrange(1,5); nb=rng.randrange(1,5)
    fa=rng.choice([0,100,254,255]); ba=rng.choice([0,100,254,255])
    rv=[rng.randrange(0,600) for _ in range(20)]
    def init(e):
        wrf(e,0x6491cc,clk); e.wr(0x6491a4,mask,4,False)
        e.wr(0x64919c,0x7e1000,4,False)
        for i,v in enumerate(tbl): e.wr(0x70494c+i,v,1,False)
        for n in range(10):
            b=lay(n); e.wr(b+0xc,b+0x40,4,False); e.wr(b+0x10,b+0x60,4,False)
        for n,(cnt,a) in ((100,(nf,fa)),(101,(nb,ba))):
            b=lay(n); e.wr(b+8,cnt,2,False); e.wr(b+0x2f,a,1,False); e.wr(b+0x10,b+0x60,4,False)
            for k in range(cnt*2): e.wr(b+0x60+2*k,rv[k],2,False)
    return [idx|0xabcd00,slot|0x1200,al],init,None
over={'FontFade_GetFront':lambda e,a:lay(100),'FontFade_GetBack':lambda e,a:lay(101),
      'Font_GetLayer':lambda e,a:lay(a[1]&0xffff),'Font_GetAlphaMaterial':lambda e,a:0x40+(a[1]&0xff)}
import struct
# float arg: pass as raw dword
_g=gen
def gen2(rng,it):
    a,i,f=_g(rng,it); a[2]=struct.unpack('<I',struct.pack('<f',a[2]))[0]; return a,i,f
check(0x44a9aa,'Bridge_SetHighlight',gen2,iters=300,over=over)
import random
a,i,f=gen2(random.Random(3),0)
ro=runside('o',0x44a9aa,a,i,over); rm=runside('m',SYMS['Bridge_SetHighlight'],a,i,over)
for x in ro[1]: print('O',x)
for x in rm[1]: print('M',x)
