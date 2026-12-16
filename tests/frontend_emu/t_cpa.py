# Credits_Parse 0x459da0: random credit scripts (all commands, asserts, early "m:1" return)
from eqv import *
import struct,random as R
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(x): return struct.unpack('<f',struct.pack('<I',x))[0]
C=0x7e6000; SCR=0x7e7000; LAY=0x7e9000; OFS=0x7ea000
def gen(rng,it):
    s=b''
    gs=0; badp=rng.random()<0.08
    many=rng.random()<0.12   # enough layers to reach the 'curr_layer < CREDIT_NUM_LAYERS' limit (14 to 17)
    for _ in range(rng.randrange(14,19) if many else rng.randrange(1,24)):
        k='s' if many else rng.choice('ssspgecrlqmpe#x')
        if k=='s': s+=b'#s:'+bytes([48+rng.choice([0,1,2,0,1,2,3,7])])
        elif k=='p': s+=b'#p:'+bytes([48+(rng.randrange(0,10) if not badp else rng.randrange(10,16))])
        elif k=='g': gs=rng.choice([1,2,3,2,3,0,4]); s+=b'#g:'+bytes([48+gs])
        elif k=='e': s+=b'#e:'+bytes([48+rng.choice([1,1,2,3,0,4])])
        elif k in 'crlq': s+=b'#'+k.encode()
        elif k=='m': s+=b'#m:'+bytes([48+rng.choice([0,2,3,1,0,0])]) if rng.random()<0.3 else b''
        elif k=='#': s+=b'##:'+str(rng.choice([0,7,9,123,990,4000,199999])).encode(); break
        elif k=='x': s+=rng.choice([b'#z',b'#\x30',b'#e',b'#',b'#S'])
        s+=bytes(rng.choice(b'ABCdef gh\n') for _ in range(rng.randrange(0,12)))
    if not s.endswith(b'##') and rng.random()<0.5 and b'##:' not in s: s+=b'##:55'
    s+=b'\0'
    restart=rng.choice([0x7e7800,0x7e7000])
    nch=[rng.randrange(0,40) for _ in range(16)]
    far=rng.choice([0,0,0,2500]); ys=[far+rng.uniform(-300,300) for _ in range(16)]; sy=[rng.choice([0.5,0.6,1.0,rng.uniform(0.2,2)]) for _ in range(16)]
    hh=rng.choice([30,16,0,40,64])
    ofs=[rng.randrange(-20,200) for _ in range(120)]
    def init(e):
        e.wr(C,SCR,4,False); e.wr(C+4,restart,4,False); wrf(e,C+8,99.0); e.wr(C+0x15,0x77,1,False); e.wr(C+0x60,0,1,False)
        for i,ch in enumerate(s): e.wr(SCR+i,ch,1,False)
        for i in range(16):
            a=LAY+i*0x40
            e.wr(a+8,nch[i],2,False); e.wr(a+0x10,OFS+i*0x100,4,False); wrf(e,a+0x1c,ys[i]); wrf(e,a+0x28,sy[i])
            for j in range(120): e.wr(OFS+i*0x100+2*j,ofs[j]&0xffff,2,False)
        st['h']=hh
    return [C],init,None
st={}
def settext(e,a): e.log.append(('Text',e.cstr(a[1]))); return 0
def cl(e,a): return (a[1]&0xffff)*1.25+bf(a[2])
over={'Font_SetText':settext,'Font_GetLayer':lambda e,a:LAY+(a[1]&0xffff)*0x40,'Font_CentreLayer':cl,
      'Font_GetHeight':lambda e,a:st['h']}
DEREF['Font_SetText']=[(1,0)]
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.arg(2))); return 0
check(0x459da0,'Credits_Parse',gen,iters=int(os.environ.get('ITERS','400')),over=over,limit=2000000,
      extra_o={0x59dcf0:af},extra_m={0x59dcf0:af})
