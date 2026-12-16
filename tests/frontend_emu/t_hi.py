# Hangar_Init 0x4413d5: ~35 callees stubbed, the entry table is built by a Python model of Hangar_AddEntry
from eqv import *
import cov, struct, random as R
STR=0x7e1000; ENT=0x7e2000; TXT=0x7ea600; ACT=0x7ec000; TAB=0x7ef000; INST=0x7f0000
KIND=0x5f1a58
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def mkstate(it,seed):
    rng=R.Random(seed*100003+it)
    P=dict(rng=rng,seed=rng.randrange(1<<30))
    P['player']=rng.randrange(256)
    P['level']=rng.choice([0,1,2,3,4,5,6,8,7,9,0x84,0xff])
    P['mask']=rng.randrange(1<<32)
    P['index']=rng.choice(list(range(20))*3+[16,18,20,21,40,255])
    P['bit2']=rng.choice([0,1])
    kinds=[rng.randrange(0,9) for _ in range(9)]
    if rng.random()<0.15: kinds[rng.randrange(1,9)]=rng.choice([7,9,200])
    if rng.random()<0.5: kinds=[0,4,0,2,1,3,5,6,8]; 
    P['kinds']=kinds
    cm=[1,2,3,4,5,6,7,8]
    if rng.random()<0.6: rng.shuffle(cm)
    elif rng.random()<0.5: cm=[rng.randrange(0,10) for _ in range(8)]
    P['cmap']=cm
    P['mats']=[rng.randrange(65536) for _ in range(40)]
    P['sh90']=[rng.randrange(0,14) if rng.random()<0.9 else rng.randrange(14,40) for _ in range(9)]
    P['flags60']=[rng.randrange(0,3) for _ in range(24)]
    P['f78']=[rng.choice([1.0,5.8,rng.uniform(-9,9),float('nan')]) if rng.random()<0.2 else rng.uniform(0,13) for _ in range(24)]
    P['bac']=rng.choice([6.0,rng.uniform(-9,9),float('inf')])
    P['p_malloc0']=0.5 if rng.random()<0.06 else 0
    P['p_skipadd']=0.02 if rng.random()<0.05 else 0
    P['p_b0']=0.1 if rng.random()<0.1 else 0
    P['p_l3d0']=0.5 if rng.random()<0.06 else 0
    P['p_inst0']=0.03 if rng.random()<0.1 else 0
    P['p_find0']=0.04 if rng.random()<0.12 else 0
    P['p_route']=rng.choice([0.0,0.5,1.0,0.9])
    P['p_camroute0']=0.15 if rng.random()<0.08 else 0
    P['hi']=rng.choice([0,1,4,0x80000000])
    P['vol']=rng.randrange(256)
    return P
st={}
def mkinit(P):
    def init(e):
        st.clear(); st.update(P=P,rng=R.Random(P['seed']),n=0,ac={},ai=0,ct=0,rc=0,ti=0)
        e.wr(0x704248,P['bit2']*2+P['hi'],4,False); e.wr(0x704252,P['vol'],1,False)
        for k,v in enumerate(P['kinds']): e.wr(KIND+k,v,1,False)
        for k,v in enumerate(P['cmap']): e.wr(0x5f1a68+k,v,1,False)
        for k,v in enumerate(P['sh90']): e.wr(0x5f1b90+k,v,1,False)
        for k,v in enumerate(P['mats']): e.wr(0x704ca0+2*k,v,2,False)
        for k,v in enumerate(P['flags60']): e.wr(0x5f1c60+k,v,1,False)
        for k,v in enumerate(P['f78']): wrf(e,0x5f1c78+4*k,v)
        wrf(e,0x5f1bac,P['bac']); e.wr(0x5f1b95,0x55,1,False)
        e.wr(0x648210,0x5555,2,False)
        for a in (0x648400,0x648164,0x648160,0x6482f0,0x648404,0x6481d8,0x648308,0x6482f8,0x648694,0x648304,0x6486b0): e.wr(a,0xa5,1,False)
    return init
def rnd(): return st['rng']
def parse(e,a):
    s=e.cstr(a[0]); n=b''
    for ch in s[1:]:
        if ch in b'#*': break
        n+=bytes([ch])
    for k,ch in enumerate(n+b'\0'): e.wr(0x648130+k,ch,1)
    return 0x648130
def addentry(e,a):
    out,model,flags=e.arg(0),e.arg(1),e.arg(2)&0xffff
    cnt=e.rd(0x648210,2); name=e.cstr(model)
    tp=STR+0x40*(cnt&0x3f)
    for k,ch in enumerate(name+b'\0'): e.wr(tp+k,ch,1,False)
    base=e.rd(0x6482fc,4)+cnt*0x260
    e.wr(out,cnt,2); e.wr(base,tp,4); e.wr(base+0x40,flags,2)
    if not (st['P']['p_skipadd'] and rnd().random()<st['P']['p_skipadd']): e.wr(0x648210,cnt+1,2)   # a count that stays short trips the final assert
    return 0
def actor(name):
    P=st['P']
    if name not in st['ac']:
        k=len(st['ac']); st['ac'][name]=ACT+0x60*k
    return st['ac'][name]
def fill(e,a,name):
    r=R.Random(hash(name.decode())%1000003 if False else sum(name)*131+len(name))
    for k in range(0x60//4):
        v=r.choice([0,fb(r.uniform(-60,60)),fb(r.uniform(-5,5)),r.randrange(1<<32)&0xfffff,fb(1.0)]) if k!=0x44//4 else fb(r.uniform(0.2,2))
        if k in(0x3c//4,): v=fb(r.uniform(0.5,4))
        e.wr(a+4*k,v,4,False)
def findin(e,a):
    n=e.cstr(a[1]); st['ai']+=1
    if st['P']['p_find0'] and rnd().random()<st['P']['p_find0']: return 0
    p=actor(n); fill(e,p,n); return p
def getpos(e,a):
    n=e.cstr(a[2]); out=a[1]
    P=st['P']
    iscam=n.startswith(b'camroute')
    if iscam:
        if P['p_camroute0'] and rnd().random()<P['p_camroute0']: return 0
    elif rnd().random()>=P['p_route']: return 0
    p=actor(n); fill(e,p,n)
    for k in range(3): e.wr(out+4*k,(p*7+k*0x1111+sum(n))&M32,4)
    return p
def malloc(e,a):
    P=st['P']
    if P['p_malloc0'] and rnd().random()<P['p_malloc0']: return 0
    for i in range(0x30):   # entries an AddEntry skipped keep a valid short name (the original's sprintf "%s_route" overflows its 0x80-byte buffer on a wild name)
        e.wr(ENT+i*0x260,STR+0x40*i,4,False)
        for k,ch in enumerate(b'zz1\0'): e.wr(STR+0x40*i+k,ch,1,False)
    return ENT
def l3d(e,a):
    return 0 if (st['P']['p_l3d0'] and rnd().random()<st['P']['p_l3d0']) else TAB
def cinst(e,a):
    st['ct']+=1
    if st['P']['p_inst0'] and rnd().random()<st['P']['p_inst0']: return 0
    return INST+0x40*(st['ct']%0x48)
def text(e,a):
    p=TXT+0x20*(a[0]&0x7f if isinstance(a[0],int) else 0)
    return p
def textf(e,a):
    i=e.arg(0)&0xff; p=TXT+0x20*i
    for k,ch in enumerate(b'text%d'%i+b'\0'): e.wr(p+k,ch,1,False)
    return p
def lpk(e,a):
    if st['P']['p_b0'] and rnd().random()<st['P']['p_b0']: e.wr(0x648694,0,1)   # stands in for anything that clears the option between the init and its uses
    return 0
def mask(e,a): return rnd().randrange(1<<32)
def ctr(base):
    def f(e,a): st['rc']+=1; return base+st['rc']
    return f
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
for n,l in (('Hangar_ParseLabel',[0]),('Hangar_AddEntry',[1]),('Model_LoadPackage',[0]),('Model_CreateInst',[0]),('Actor_FindIn',[1]),('Actor_GetPosition',[2]),
            ('L3d_Load',[0]),('Glow_LoadTexture',[0]),('TexAnim_Load',[0,1]),('Font_SetText',[1]),('FontFade_Create',[1])):
    STRARGS[n]=l
DEREF['Camera_SplineLookAt']=[(0,3),(1,3)]
DEREF['Spline_EvalOffset']=[(1,3)]
over={'Hangar_ParseLabel':parse,'Hangar_AddEntry':addentry,'Actor_FindIn':findin,'Actor_GetPosition':getpos,'gsys_malloc':malloc,'L3d_Load':l3d,
      'Model_CreateInst':cinst,'TextRes_GetString':textf,'Level_GetCraftMask':mask,'Model_LoadPackage':lpk,'sndSeqPlay':ctr(0x1000),'sndFXStart':ctr(0x2000),'TexAnim_Load':ctr(0x30),
      'Glow_Create':ctr(0x7e9000),'FontFade_Create':ctr(0x7e9800),'LayerPool_Create':0x7e9f00}
# our Hangar_AddEntry and ParseLabel are noipa: stubbed by symbol; the originals by address
def norm(x):   # the original passes cl=1 with stale upper bytes in ecx; the callee masks with 0xff
    return (x[0],(x[1][0]&0xff,)) if x[0]=='hal_SetDefaultRenderMode' else x
def run(iters,seed):
    bad=0; kinds=set()
    for it in range(iters):
        P=mkstate(it,seed); init=mkinit(P)
        res={}
        for side,entry in (('o',0x4413d5),('m',SYMS['Hangar_Init'])):
            w,l,e=runside(side,entry,[P['player'],P['level'],P['mask'],P['index']],init,over,2000000,{0x59dcf0:af},None)
            res[side]=(w,l)
        wo,lo=res['o']; wm,lm=res['m']
        lo=[norm(x) for x in lo]; lm=[norm(x) for x in lm]
        if any(x[0]=='LIMIT' for x in lo+lm): print('LIMIT at',it); bad+=1; continue
        if wo!=wm or lo!=lm:
            bad+=1
            if bad<=3:
                print('MISMATCH',it,P['level'],P['index'],hex(P['mask']))
                for k in sorted(set(wo)|set(wm)):
                    if wo.get(k)!=wm.get(k): print('  mem %#x orig=%s mine=%s'%(k,wo.get(k),wm.get(k)))
                for i,(x,y) in enumerate(zip(lo,lm)):
                    if x!=y: print('  log',i,x,y); break
                if len(lo)!=len(lm): print('  loglen',len(lo),len(lm))
            if os.environ.get('STOP'): break
    print('Hangar_Init iterations',iters,'mismatches',bad)
    return bad
if __name__=='__main__':
    cov.start(0x4413d5,0x1c1c)
    n=int(os.environ.get('ITERS','300'))
    b=run(n,int(os.environ.get('SEED','0')))
    cov.report()
    sys.exit(1 if b else 0)
