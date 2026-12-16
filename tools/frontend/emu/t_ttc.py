from eqv import *
B=0x7e6000
seq={'mode':0}
def gen(rng,it):
    mode=rng.choice(['ok','ok','ok','null','bad','ok'])
    junk=rng.randrange(256)
    def init(e):
        seq['mode']=mode; seq['n']=0
        for k in range(0x14d4): e.wr(B+k,junk,1,False)
        for a in (0x5f29cc,0x5f29d0,0x5f29b8): pass
    return [],init,None
def malloc(e,a): return 0 if seq['mode']=='null' else B
def mat(e,a):
    seq['n']+=1
    if seq['mode']=='bad' and seq['n']==7: return 0xffff
    return (a[1]&0xff)*0x101 & 0xfffe | 1
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
over={'gsys_malloc':malloc,'Font_GetAlphaMaterial':mat}
check(0x454944,'TitleText_Create',gen,iters=int(os.environ.get('ITERS','30')),over=over,extra_o={0x59dcf0:af},extra_m={0x59dcf0:af},retmask=0xffffffff,limit=200000)
