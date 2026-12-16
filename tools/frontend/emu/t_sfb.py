from eqv import *
import struct
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def fl(v): return struct.unpack('<f',struct.pack('<I',v&M32))[0]
STR=0x7e1000; HEAP=0x7e5000; ACT=0x7e6000; SP=0x7e7000
st={}
def gen(rng,it):
    idx=rng.randrange(0,4)
    cnt=rng.randrange(0,5)
    names=['craft%d'%k for k in range(4)]
    pk=[rng.random()<0.6 for _ in range(4)]
    nsp=rng.choice([None,None,None,0,1,2,3])      # actor/spline failures
    actf=rng.choice([None,None,None,0,1])
    glowf=rng.choice([None,None,None,1,2])
    act=[rng.uniform(-9,9) for _ in range(9)]
    spv=[rng.uniform(-9,9) for _ in range(3)]
    tint=[rng.randrange(256) for _ in range(3)]
    def init(e):
        st['n']=0; st['gp']=0; st['nsp']=nsp; st['actf']=actf; st['glowf']=glowf; st['ai']=0; st['gl']=0
        e.wr(0x5f149c+idx,cnt,1,False)
        for k in range(4):
            e.wr(0x5f14a0+idx*16+4*k,STR+0x40*k,4,False)
            for j,ch in enumerate(names[k].encode()+b'\0'): e.wr(STR+0x40*k+j,ch,1,False)
            if pk[k]:
                e.wr(0x5f14e0+idx*16+4*k,STR+0x100+0x40*k,4,False)
                for j,ch in enumerate(('pkg%d'%k).encode()+b'\0'): e.wr(STR+0x100+0x40*k+j,ch,1,False)
            else:
                e.wr(0x5f14e0+idx*16+4*k,0,4,False)
        for k in range(3): e.wr(0x5f1520+k,tint[k],1,False)
        e.wr(0x648034,0x7e4000,4,False)
        for k,v in enumerate(act): wrf(e,ACT+0x10+4*k+(0 if k<3 else (0xc if k<6 else 0x18)) -(0 if k<3 else 0)*0,v) if False else None
        for k in range(3):
            wrf(e,ACT+0x10+4*k,act[k]); wrf(e,ACT+0x1c+4*k,act[3+k]); wrf(e,ACT+0x28+4*k,act[6+k]); wrf(e,SP+0x10+4*k,spv[k])
        for k in range(0x400): e.wr(HEAP+k*4,0,4,False)
    return [idx],init,None
def parse(e,a): e.log.append(('PL',e.cstr(a[0]))); return 0x7e8000
def create(e,a):
    st['n']+=1; inst=HEAP+0x100*st['n']
    # inst[0] -> node A (+0x10) -> B (+0x10) = objlist
    e.wr(inst,inst+0x40,4,False); e.wr(inst+0x40+0x10,inst+0x60,4,False); e.wr(inst+0x60+0x10,0x7e9000+st['n'],4,False)
    return inst
def findin(e,a):
    e.log.append(('FIN',e.cstr(a[1])))
    i=st['ai']; st['ai']+=1
    return 0 if st['actf']==i else ACT
def getpos(e,a):
    e.log.append(('GP',e.cstr(a[2])))
    i=st['gp']; st['gp']+=1
    for k in range(3): e.wr(a[1]+4*k,0x11111111*(k+1)+i,4,False)
    return 0 if st['nsp']==i else SP
def glow(e,a):
    i=st['gl']; st['gl']+=1
    return 0 if st['glowf']==i else 0x7e9100+i
def lp(e,a): e.log.append(('LP',e.cstr(a[0]))); return 0
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
DEREF['Hangar_ParseLabel']=[(0,0)]
DEREF['Actor_FindIn']=[(1,0)]
DEREF['Actor_GetPosition']=[(2,0)]
DEREF['Model_LoadPackage']=[(0,0)]
DEREF['Model_TintObjects']=[(1,3)]
DEREF['Camera_SplineLookAt']=[(0,3),(1,3)]
over={'Hangar_ParseLabel':parse,'Model_CreateInst':create,'Actor_FindIn':findin,'Actor_GetPosition':getpos,'Glow_Create':glow,'Model_LoadPackage':lp}
bad=0; N=int(os.environ.get('ITERS','200')); rng=random.Random(7)
SKIP=set(range(0x647d58,0x647d5c))|set(range(0x647d88,0x647d8c))
for it in range(N):
    args,init,_=gen(rng,it)
    r={}
    for side,entry in (('o',0x440b40),('m',SYMS['Scroller_StartFlyBy'])):
        w,l,e=runside(side,entry,args,init,over,200000,{0x59dcf0:af},None)
        r[side]=({k:v for k,v in w.items() if k not in SKIP},l)
    if r['o']!=r['m']:
        bad+=1
        if bad<=3:
            print('MISMATCH',it)
            wo,wm=r['o'][0],r['m'][0]
            for k in sorted(set(wo)|set(wm)):
                if wo.get(k)!=wm.get(k): print('  mem %#x %s %s'%(k,wo.get(k),wm.get(k))); break
            for i,(x,y) in enumerate(zip(r['o'][1],r['m'][1])):
                if x!=y: print('  log',i,x,y); break
            print('  loglen',len(r['o'][1]),len(r['m'][1]))
print('Scroller_StartFlyBy iterations',N,'mismatches',bad)
