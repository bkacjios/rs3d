from eqv import *
import struct
def rnd(e):
    v=e.rd(0x7e8000,4); v=(v*214013+2531011)&0xffffffff; e.wr(0x7e8000,v,4,False); return (v>>16)&0x7fff
def assertf(e):
    e.log.append(('ASSERT',e.arg(2) if e.argoff==0 else e.arg(2))); return 0
def fmt_ints(e,fmt,vals):
    out=''; k=0; i=0
    while i<len(fmt):
        if fmt[i]=='%' and fmt[i+1]=='d': out+=str(vals[k]); k+=1; i+=2
        else: out+=fmt[i]; i+=1
    return out
def osprintf(e):
    buf=e.arg(0); f=e.cstr(e.arg(1)); s=fmt_ints(e,f.decode() if isinstance(f,bytes) else f,[e.arg(2)]).encode()+b'\0'
    for i,b in enumerate(s): e.wb(buf+i,b)
    return len(s)-1
def vsprintf(e):
    buf=e.arg(2); f=e.cstr(e.arg(4)); f=f.decode() if isinstance(f,bytes) else f; ap=e.arg(6)
    s=fmt_ints(e,f,[e.rd(ap,4)]).encode()+b'\0'
    for i,b in enumerate(s): e.wb(buf+i,b)
    return len(s)-1
ex={0x59dcb0:rnd,0x59dcf0:assertf,0x59e470:osprintf,'__stdio_common_vsprintf':vsprintf}
DEREF.update({'hal_MtxIdentity':[(0,0)],'hal_MtxRotateX':[(0,0)],'hal_MtxRotateY':[(0,0)],'hal_MtxAddTranslation':[(0,0)],'hal_MtxInverse':[(1,0)],'Frontend_ClearByte':[(0,0)],'Input_GetMenuKeys':[(0,-1)]})
def det(e,a):
    c=e.rd(0x7e8100,4); e.wr(0x7e8100,c+1,4,False); s=e.rd(0x7e8104,4)
    return ((c+s)*2654435761>>11)&0xff
KEYS=[0,0,0x200,0x100,0x800000,0x400000,0x1000,0x8000,0x4,0x9000,0x1,0xf]
def keys(e,a):
    c=e.rd(0x7e8100,4); e.wr(0x7e8100,c+1,4,False); s=e.rd(0x7e8104,4)
    return KEYS[(((c+s)*2654435761)>>9)%len(KEYS)]
def csmooth(e,a):
    x=struct.unpack('<f',struct.pack('<I',a[0]))[0]; return x*x*(3-2*x)
over={'Math_SmoothStep':csmooth,'Input_GetMenuKeys':keys,'Fade_IsActive':det,'FontFade_IsBusy':det,'FontGlow_IsIdle':det,'Frontend_ClearByte':det,
 'sndFXStart':lambda e,a:0x1000+a[0],'TextRes_GetString':lambda e,a:0x5f0000+a[0]}
def gen(rng,it):
    F=lambda: rng.choice([0.0,0.05,0.3,0.5,0.99,1.0,2.0,-0.5,7.0,rng.uniform(-3,10)])
    fl={a:F() for a in (0x64906c,0x6486dc,0x6491c4,0x6491dc,0x6491b8,0x64918c,0x6490f8,0x649058,0x6491cc)}
    fl[0x64906c]=rng.choice([0.0,0.0166,0.03,0.5]); fl[0x6491c4]=rng.choice([0.0,0.5,0.9,1.0,0.99]); fl[0x6486dc]=rng.choice([0.0,358.0,359.99,100.0])
    fl[0x6491dc]=rng.choice([0.0,0.4,0.49,0.5,1.5,2.0])
    by={0x6491bc:rng.choice([0,0,1,2,3,3,5]),0x6491b4:rng.choice([0,1,2,2,3,3,4,5]),0x649050:rng.randrange(0,4),0x6490bc:rng.choice([0,1,2,3,18]),
        0x6491d8:rng.randrange(2),0x6491ac:rng.randrange(2),0x649064:rng.randrange(2),0x649054:rng.randrange(3),0x6491e0:rng.choice([0,0,0xff]),
        0x6491d4:rng.randrange(2),0x648850:rng.randrange(2),0x649068:rng.randrange(4),0x6490b8:5,0x6491a0:7,0x6491c8:0}
    mask=rng.choice([0,0xffffffff,0xf,0x6,rng.randrange(1<<32)]); voice=rng.choice([0xffffffff,0x1234])
    sc=rng.randrange(1<<30); sd=rng.randrange(1<<10)
    c4raw=None
    def init(e):
        for a,v in fl.items(): wrf(e,a,v)
        for a,v in by.items(): e.wr(a,v,1,False)
        e.wr(0x6491a4,mask,4,False); e.wr(0x5f24e0,voice,4,False)
        e.wr(0x7e8000,sc,4,False); e.wr(0x7e8100,0,4,False); e.wr(0x7e8104,sd,4,False)
        e.wr(0x6491c0,rng.choice([0,0]) ,4,False)
    return [],init,None
for k in range(3):
    pass
check(0x4482c6,'Bridge_Update',gen,iters=4000,over=over,retcmp=False,extra_o=ex,extra_m=ex)
import collections,random
cnt=collections.Counter(); rng=random.Random(1)
for it in range(4000):
    a,i,f=gen(rng,it)
    r=runside('o',0x4482c6,a,i,over,extra=ex)
    for x in r[1]: cnt[x[0]]+=1
print(dict(cnt))
