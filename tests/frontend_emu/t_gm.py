from eqv import *
import itertools
seq={'n':0}
def gen(rng,it):
    mat=rng.choice([0xffff,0,5,0x1234]); lp=[rng.randrange(0x1000,0xfff000) for _ in range(3)]
    sp=rng.randrange(256)
    cnt=itertools.count(0)
    def init(e):
        seq['n']=0; seq['mat']=mat
        e.wr(0x704252,sp,1,False)
        for a in (0x64a5ac,0x64a5b8,0x64a5d0,0x64a960,0x6493ec,0x64a974): e.wr(a,0x77777777,4,False)
        e.wr(0x704fe4,0x55555555,4,False)
        e.fake=iter(lp+[0x1111,0x2222])
    return [],init,None
def lp(e,a):
    seq['n']+=1; return 0xa000+0x100*seq['n']
def glow(e,a): return seq['mat']
def linefn(e,a):
    e.log.append(('LineFn',a[0]==0x4548e0 or a[0]==SYMS.get('Title_GetTextWidth')))
    return 0
def getlayer(e,a): return 0xb000+a[0]*0x10+a[1]
def fgc(e,a): return 0xc0de
over={'LayerPool_Create':lp,'Glow_LoadTexture':glow,'Font_SetLineOffsetFn':linefn,'Font_GetLayer':getlayer,'FontGlow_Create':fgc}
# also compare the globals written (done by check through memory writes)
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
DEREF['Glow_LoadTexture']=[(0,4)]
check(0x4500a3,'Title_InitGoldMedals',gen,iters=int(os.environ.get('ITERS','40')),over=over,extra_o={0x59dcf0:af},extra_m={0x59dcf0:af},ignore=('Font_SetLineOffsetFn',),retcmp=False)
