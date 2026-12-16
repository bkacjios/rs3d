# Hangar_Draw 0x443b88: the hangar state machine (states 0..8), the camera orientation and the wing animation, ~40 callees stubbed
from eqv import *
import eqv, cov, struct, math, random as R
eqv.MASKSTACK=True
ENT=0x7e2000; INST=0x7e5000; ACT=0x7e6000; VEC=0x7e7000; NODE=0x7e8000; TXT=0x7e9000
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(x): return struct.unpack('<f',struct.pack('<I',x&M32))[0]
def fbd(v): return struct.unpack('<Q',struct.pack('<d',v))[0]
def f32(x):
    try: return bf(fb(x))
    except OverflowError: return math.copysign(math.inf,x)
st={}
def mkstate(it,seed):
    rng=R.Random(seed*100003+it); P=dict(rng=rng,seed=rng.randrange(1<<30))
    def f(lo=0.0,hi=1.0):
        r=rng.random()
        if r<0.04: return float('nan')
        if r<0.08: return rng.choice([0.0,1.0,-1.0,0.5,26.0,26.5,180.0,-180.0])
        return rng.uniform(lo,hi)
    P['state']=rng.choice(list(range(9))*4+[3,3,4,4,4,4,5,5,9,10,255])
    if rng.random()<0.1: P['state']=rng.choice([2,3])
    P['player']=rng.choice(list(range(1,9))*3+[0,9])
    P['sel']=rng.choice(list(range(8))+[0,3])
    cm=[1,2,3,4,5,6,7,8]
    if rng.random()<0.7: rng.shuffle(cm)
    elif rng.random()<0.5: cm=[rng.randrange(0,10) for _ in range(8)]
    P['cmap']=cm
    P['labels']=[rng.choice([0,1,2,3,4,5,6,8,7]) for _ in range(8)] if rng.random()<0.6 else [0,8,3,1,5,4,2,6]
    P['kinds']=[rng.choice([0,0,1,2,3,4,5,6,7,8]) for _ in range(9)] if rng.random()<0.6 else [0,4,0,2,1,3,5,6,8]
    t78=[rng.random() for _ in range(9)]; t98=[rng.random() for _ in range(9)]
    P['t78']=t78; P['t98']=t98
    def near(t):
        r=rng.random()
        if r<0.25: return t
        if r<0.4: return t+rng.choice([1e-4,-1e-4,1.99e-4,2.01e-4,-2.01e-4,3e-4,0.5,-0.5,0.7,0.2])
        if r<0.45: return float('nan')
        if r<0.5: return rng.choice([0.0,1.0,0.99999,1.0001,-0.0001])
        return rng.random()*1.2-0.1
    P['pos']=near(t78[P['sel']]); P['tgt']=near(t98[P['sel']])
    P['posvel']=rng.choice([0.0,0.0,rng.uniform(-0.2,0.2),0.004,-0.004,0.13,-0.13,float('nan'),rng.uniform(-0.01,0.01)])
    P['tgtvel']=rng.choice([0.0,0.0,rng.uniform(-0.2,0.2),0.007,-0.007,0.17,-0.17,float('nan'),rng.uniform(-0.01,0.01)])
    P['dt']=rng.choice([0.016,0.03,1.0,rng.uniform(0,0.5),0.0,float('nan'),2.5,rng.uniform(0,5)])
    P['clock']=rng.uniform(0,3000)
    P['x']=dict(  # misc floats
        a6485e8=f(),a64820c=rng.choice([0.0,-1.0,1.0,rng.random(),float('nan')]),a64840c=rng.choice([0.0,0.94,0.96,0.99,rng.random(),1.0,float('nan')]),
        a6484d8=rng.choice([0.0,0.0,0.5,1.0,rng.random(),float('nan'),-0.1]),a648150=rng.choice([1.0,-1.0,0.0,float('nan')]),
        a6485fc=rng.uniform(20,40),a5f1a44=rng.choice([0.5,2.9,3.0,3.1,float('nan')]),a6484cc=rng.uniform(-400,400),a6484d0=rng.uniform(-50,50),a6484c8=rng.uniform(-100,100),
        a6481cc=rng.choice([-200.0,-180.0,-179.0,0.0,179.0,180.0,200.0,float('nan')]))
    P['pose']=[rng.choice([0.0,rng.uniform(-30,30),rng.uniform(-30,30)]) for _ in range(6)]   # 6486a0 and 6484b8
    P['bytes']=dict(a6482e4=rng.choice([0,0,1]),a648164=0,a648160=rng.choice([0,0,P['player'],rng.randrange(1,9)]),a648300=rng.randrange(0,8),
        a648308=rng.choice([0,1]),a6482f8=rng.choice([0,1]),a648694=rng.choice([0,1]),a648304=rng.choice([0,1]),a6482f0=rng.randrange(256),
        a648404=rng.randrange(8),a704250=rng.choice([0,0x6e,0x6f,0x80,255]),a6484ac=rng.randrange(6),a64815c=rng.randrange(6),a648690=rng.randrange(256))
    lab5=[i for i in range(8) if P['labels'][i]==5]
    if lab5 and rng.random()<0.5: P['bytes']['a648404']=rng.choice(lab5)
    if rng.random()<0.5: P['bytes']['a6482f8']=1
    k0=[i for i in range(1,9) if P['kinds'][i]==0]
    if k0 and rng.random()<0.6: P['bytes']['a648160']=rng.choice(k0)
    P['route']=[rng.uniform(-20,20) for _ in range(60)]
    P['ent']=[]
    for i in range(10):
        P['ent'].append(dict(t204=rng.choice([0.0,2.0,5.0,rng.uniform(0,10),float('nan'),9.99]),t208=rng.choice([0.0,10.0,5.0,rng.uniform(0.1,10),float('nan')]),
            smooth=rng.random(),scale=rng.uniform(0.5,4),w218=rng.choice([0,1]),pos=[rng.uniform(-30,30) for _ in range(3)],rot=[rng.uniform(-200,200) for _ in range(3)],
            ay=rng.choice([26.0,26.0,25.0,26.4,26.5,26.6,rng.uniform(24,30),float('nan')])))
    for en in P['ent']:
        if rng.random()<0.3 and en['t208']==en['t208']: en['t204']=en['t208']*rng.choice([0.9,0.99,0.999])
    P['angy']=rng.choice([9.0,9.0,-250.0,250.0,-190.0,190.0,-181.0,181.0,0.0,-180.0,180.0,float('nan')])
    pl=P['player']
    if P['state']==3 and rng.random()<0.5:   # the wing animation test: craft at rest, state 3
        P['posvel']=0.0; P['tgtvel']=0.0
        if pl<9 and rng.random()<0.5: P['kinds'][pl]=0
        if P['bytes']['a648160']==pl: P['bytes']['a648160']=rng.choice([0,pl%8+1])
    if P['state']==5: P['angy']=rng.choice([250.0,-250.0,190.0,-190.0,9.0])
    if P['state']==5 and rng.random()<0.7:   # walk the fly-in to its end: the spline time passes the end, then the turn state is entered
        P['ent'][pl]['t208']=rng.uniform(1,10); P['ent'][pl]['t204']=P['ent'][pl]['t208']*0.99
        P['ent'][pl]['ay']=rng.choice([rng.uniform(20,26.4),rng.uniform(26.4,30)]); P['dt']=rng.choice([1.0,0.5,0.1]); P['x']['a64840c']=rng.random()
        P['k5']=1
        if rng.random()<0.3: P['ent'][pl]['t204']=P['ent'][pl]['t208']*0.5; P['ent'][pl]['ay']=27.0; P['dt']=0.01; P['x']['a64840c']=0.01; P['x']['a6485fc']=40.0
    if P['state']==4 and rng.random()<0.85:
        P['x']['a648150']=rng.choice([1.0,1.0,-1.0]); P['x']['a6484d8']=rng.choice([1.0,1.0,0.3,0.0])
        P['cam']=[1]*20; P['k4']=1
        if rng.random()<0.3: P['x']['a6484d8']=0.5; P['x']['a648150']=1.0; P['dt']=rng.choice([4.0,4.5,5.0])
    P['idx']=rng.randrange(0,20)
    P['f60']=[rng.randrange(0,3) for _ in range(20)]
    P['ab']=[rng.choice([0.01,0.2,0.5]) for _ in range(9)]
    P['mats']=[rng.choice([0.5,1.0,1.5,2.0]) for _ in range(9)]
    P['xw']=rng.choice([1,2,3,5])
    KV=[0x9000,0x1000,0x8000,0x800200,0x400100,0x200800,0x100400,0x200,0x800000,0x100000,0x400000,0x200000,0x4000,0x800200|0x9000,0x400100|0x200800]
    km=rng.random()
    if km<0.45: P['keys']=[rng.choice([0,0,0]+KV) for _ in range(40)]
    elif km<0.65:   # mostly zero with one or two chosen keys
        P['keys']=[0]*40
        for _ in range(rng.choice([1,1,2])): P['keys'][rng.randrange(0,6)]=rng.choice(KV[:12])
        if rng.random()<0.4: P['keys'][0]=0x9000
    elif km<0.97:   # nav: the second key query decides left / right
        P['keys']=[0]*40; P['keys'][1]=rng.choice([0x800200,0x400100,0x200800,0x100400]); P['keys'][2]=rng.choice([0,0,0x400100,0x200800])
        P['state']=rng.choice([2,3]); P['bytes']['a6482e4']=0
        if rng.random()<0.35:   # the falcon detour key
            P['keys'][1]=0; P['keys'][2]=0; P['keys'][3]=0x200800; P['labels'][P['bytes']['a648404']%8]=5; P['bytes']['a6482f8']=1
            if rng.random()<0.5: P['keys'][0]=0
        if rng.random()<0.15: P['keys'][0]=0x9000
        if rng.random()<0.5: P['labels']=[rng.choice([5,8,8,1,5,8]) for _ in range(8)]; P['bytes']['a648308']=0; P['bytes']['a648694']=0
        if rng.random()<0.5: P['sel']=rng.choice([0,6,7])
    else: P['keys']=[rng.choice(KV[:6]) for _ in range(40)]
    P['mask600']=rng.choice([0xffffffff,0xffffffff,0,rng.randrange(1<<32)])
    P['active']=[rng.choice([0,0,1]) for _ in range(20)]
    P['cam']=[rng.choice([0,1]) for _ in range(20)]
    P['xrun']=rng.choice([0,1,1])
    if all(x in (5,8) for x in P['labels'][:7]): P['labels'][rng.randrange(7)]=rng.choice([1,2,3])   # the original loops forever when no craft may be picked
    if P.get('k4'):
        P['keys'][0]=rng.choice([0x9000,0,0,0x800000]); P['keys'][1]=rng.choice([0x100400,0,0x9000])
        sc=rng.random()
        if sc<0.3: P['x']['a6484d8']=1.0; P['x']['a648150']=1.0; P['keys'][0]=0x9000
        elif sc<0.45: P['x']['a6484d8']=rng.choice([0.6,0.8,0.99,0.5]); P['x']['a648150']=1.0; P['dt']=rng.choice([4.0,4.5,5.0,1.5])
        elif sc<0.7: P['x']['a6484d8']=rng.choice([0.0,0.0,0.4,0.01]); P['x']['a648150']=rng.choice([-1.0,-1.0,0.0]); P['dt']=rng.choice([0.016,2.0,P['dt']])
        elif sc<0.85: P['x']['a6484d8']=1.0; P['x']['a648150']=1.0; P['keys'][0]=0; P['keys'][1]=0x100400
    if P.get('k5') and P['keys'][0]&0x9000: P['keys'][0]=0
    return P
def mkinit(P):
    def init(e):
        for k in('k','a','c','t'): st[k]=0
        st['P']=P
        for i in range(10):
            a=ENT+i*0x260; en=P['ent'][i]
            e.wr(a+4,INST+i*0x40,4,False); e.wr(a+8,ACT+i*0x80,4,False)
            wrf(e,a+0x204,en['t204']); wrf(e,a+0x208,en['t208']); wrf(e,a+0x20c,en['smooth']); wrf(e,a+0x3c,en['scale']); e.wr(a+0x218,en['w218'],4,False)
            for k in range(3): wrf(e,a+0xc+4*k,en['pos'][k]); wrf(e,a+0x18+4*k,en['rot'][k]); e.wr(a+0x1f8+4*k,(i*131+k*7)&M32,4,False)
            e.wr(a+0x254,0x1234,2,False)
            wrf(e,ACT+i*0x80+0x14,en['ay'])
            for k in (0x10,0x18): wrf(e,ACT+i*0x80+k,P['route'][(i+k)%60])
        e.wr(0x6482fc,ENT,4,False); e.wr(0x6484dc,0x30,2,False)
        e.wr(0x6481f4,P['xw'],2,False); e.wr(0x648600,P['mask600'],4,False)
        e.wr(0x6486b0,P['state'],1,False); e.wr(0x648164,P['player'],1,False); e.wr(0x6481d8,P['sel'],1,False)
        for k,v in enumerate(P['cmap']): e.wr(0x5f1a68+k,v,1,False)
        for k,v in enumerate(P['labels']): e.wr(0x5f1a70+k,v,1,False)
        for k,v in enumerate(P['kinds']): e.wr(0x5f1a58+k,v,1,False)
        for k in range(9): wrf(e,0x5f1a78+4*k,P['t78'][k]); wrf(e,0x5f1a98+4*k,P['t98'][k]); wrf(e,0x5f1ab4+4*k,P['ab'][k])
        wrf(e,0x6481c0,P['pos']); wrf(e,0x6482ec,P['tgt']); wrf(e,0x6481d4,P['posvel']); wrf(e,0x6481ec,P['tgtvel'])
        wrf(e,0x64830c,P['dt']); wrf(e,0x6485d8,P['clock'])
        for k,v in P['x'].items(): wrf(e,int(k[1:],16),v)
        for k,v in P['bytes'].items(): e.wr(int(k[1:],16),v,1,False)
        e.wr(0x648164,P['player'],1,False)
        for k in range(6): wrf(e,0x6486a0+4*(k%3) if k<3 else 0x6484b8+4*(k-3),P['pose'][k])
        for k in range(5): wrf(e,0x6484e8+4*k,k*0.25); 
        for k in range(12): wrf(e,0x648320+4*k,k*0.5-2)
        for k in range(12): wrf(e,0x6483a0+4*k,k*0.3)
        wrf(e,0x648200,1.5); wrf(e,0x648204,2.5); wrf(e,0x648208,3.5)
        for k in range(8):   # routes at 0x648500 + i*0x24: +0xc is a pointer to an offset vector
            r=0x648500+k*0x24
            e.wr(r+0xc,VEC+k*0x10,4,False)
            for j in range(3): wrf(e,VEC+k*0x10+4*j,P['route'][(k*3+j)%60]*0.1)
            for j in range(3): e.wr(r+4*j,0x3f000000+k*0x1000+j,4,False)
        e.wr(0x648608,0,4,False)
        for k in range(20): e.wr(0x5f1c60+k,P['f60'][k],1,False)
        e.wr(0x648494,0x7e9800,4,False); e.wr(0x648158,0x7e9900,4,False); e.wr(0x6484e0,P['xrun']*0x7e9a00,4,False)
        e.wr(0x648490,0x1717,4,False); e.wr(0x648408,0x2828,4,False); e.wr(0x648128,0x3939,4,False)
        for a in (0x648430,): e.wr(a,0,4,False)
        for k in range(12): wrf(e,0x648590+4*k,0.0)
        e.wr(0x64859c,VEC+0x100,4,False); e.wr(0x6485c0,VEC+0x120,4,False)
        for j in range(6): wrf(e,VEC+0x100+4*j,0.25*(j+1)); wrf(e,VEC+0x120+4*j,-0.5*j)
        # node chain for Model_FindNode: node+0x10 -> blk, blk+8 -> objlist
        e.wr(NODE+0x10,NODE+0x100,4,False); e.wr(NODE+0x108,NODE+0x200,4,False)
        for a in (0x6485f0,0x6484a0,0x6486b8,0x5f1a48,0x5f1b00,0x5f1b10,0x6484bc,0x6484c0): wrf(e,a,1.25)
    return init
def keys(e,a):
    P=st['P']; v=P['keys'][st['k']%40]; st['k']+=1; return v
def active(e,a): P=st['P']; v=P['active'][st['a']%20]; st['a']+=1; return v
def upd(e,a):
    P=st['P']; v=P['cam'][st['c']%20]; st['c']+=1
    for k in range(3): wrf(e,a[0]+4*k,0.1*(st['c']+k)); wrf(e,a[1]+4*k,-0.2*(st['c']+k))
    return v
def smooth(e,a):
    x=bf(a[0]); 
    if x!=x: return float('nan')
    x=min(max(x,0.0),1.0); return f32(x*x*(3-2*x))
def tstr(e,a):
    i=e.arg(0)&0xff; p=TXT+0x20*(i&0x3f)
    for k,ch in enumerate(b'text%d'%i+b'\0'): e.wr(p+k,ch,1,False)
    return p
def wr3(e,a,vals):
    for k,v in enumerate(vals): wrf(e,a+4*k,v)
def spline(e,a):   # (keys,out,t)
    t=bf(a[2]); wr3(e,a[1],[f32(t*3.0+1),f32(t*-2.0+k) if False else f32(t*-2.0+5),f32((a[0]&0xff)*0.01+t)]); return 0
def lookat(e,a):
    wr3(e,a[2],[f32(1.5+(a[0]&0xf)),f32(2.5),f32(3.5)]); wr3(e,a[3],[f32(10.0+(a[0]&0xf)),f32(-20.0),f32(30.0)]); return 0
def lookatex(e,a):
    t=bf(a[6]); wr3(e,a[2],[f32(t*5),f32(t*6),f32(t*7)]); wr3(e,a[3],[f32(t*8),f32(t*st['P']['angy']),f32(t*10)]); return 0
def lerp(e,a):
    t=bf(a[3]); 
    for k in range(3):
        x=e.rd(a[1]+4*k,4); y=e.rd(a[2]+4*k,4); wrf(e,a[0]+4*k,f32(bf(x)+(bf(y)-bf(x))*t))
    return 0
def vnorm(e,a):
    p=a[0]; v=[bf(e.rd(p+4*k,4)) for k in range(3)]
    l=math.sqrt(sum(x*x for x in v)) if all(x==x and abs(x)!=math.inf for x in v) else float('nan')
    for k in range(3): wrf(e,p+4*k,f32(v[k]/l) if l else 0.0)
    return l if l==l else float('nan')
def mtx(op):
    def f(e,a):
        m=a[0]
        # thiscall (m,args): a[0]=ecx; mutate 12 floats deterministically
        argsf=[bf(x) for x in a[1:]]
        for k in range(12):
            v=bf(e.rd(m+4*k,4))
            if op=='id': v=1.0 if k in(0,4,8) else 0.0
            elif op=='tr':
                if k>=9: v=v+argsf[k-9]
            else:
                v=v+ (argsf[0] if argsf else 0.0)*0.001*(k+1)*{'x':1,'y':2,'z':3,'r':5}[op]
            wrf(e,m+4*k,f32(v))
        return 0
    return f
def tp(e,a):
    wr3(e,a[2],[f32(bf(e.rd(a[1]+4*k,4))*0.9+k) for k in range(3)]); return 0
def inv(e,a):
    for k in range(12): e.wr(a[0]+4*k,e.rd(a[1]+4*(11-k),4),4)
    return 0
def fabsf(e):
    v=struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
    e.log.append(('fabs',fbd(v))); e.st.append(abs(v)); return 0
def sinf(e):
    v=struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
    r=math.sin(v) if math.isfinite(v) else float('nan'); e.log.append(('sin',fbd(v))); e.st.append(r); return 0
def asinf(e,a):
    x=bf(a[0]); return f32(math.asin(max(-1.0,min(1.0,x)))) if x==x else float('nan')
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
STRARGS['FontFade_SetText']=[1]; STRARGS['Model_FindNode']=[1]
DEREF['Vec3_Lerp']=[(1,3),(2,3)]; DEREF['hal_VecNormalize']=[(0,3)]; DEREF['hal_MtxTransformPoint']=[(1,3)]; DEREF['hal_MtxInverse']=[(1,12)]
DEREF['Camera_SplineLookAt']=[(1,3)]
over={'Input_GetMenuKeys':keys,'Fade_IsActive':active,'Hangar_UpdateCamera':upd,'Math_SmoothStep':smooth,'TextRes_GetString':tstr,'hal_SplineEval':spline,
      'Camera_SplineLookAt':lookat,'Camera_SplineLookAtEx':lookatex,'Vec3_Lerp':lerp,'hal_VecNormalize':vnorm,'hal_MtxIdentity':mtx('id'),'hal_MtxRotateX':mtx('x'),
      'hal_MtxRotateY':mtx('y'),'hal_MtxRotateZ':mtx('z'),'hal_MtxSetRotY':mtx('r'),'hal_MtxAddTranslation':mtx('tr'),'hal_MtxTransformPoint':tp,'hal_MtxInverse':inv,
      'Math_Asin':asinf,'Model_FindNode':NODE}
def norm(x):   # the original leaves stale upper bytes in the u8 argument; the callee masks with 0xff
    return (x[0],(x[1][0]&0xff,)) if x[0]=='Input_GetMenuKeys' else x
def run(iters,seed):
    bad=0; lim=0
    for it in range(iters):
        P=mkstate(it,seed); init=mkinit(P); res={}
        for side,entry in (('o',0x443b88),('m',SYMS['Hangar_Draw'])):
            w,l,e=runside(side,entry,[P['idx']],init,over,300000,{0x59dcf0:af,0x59e160:fabsf,0x59e334:sinf},None)
            res[side]=(w,l)
        wo,lo=res['o']; wm,lm=res['m']
        lo=[norm(x) for x in lo]; lm=[norm(x) for x in lm]
        if any(x[0]=='LIMIT' for x in lo+lm): print('LIMIT at',it); lim+=1; continue
        if wo!=wm or lo!=lm:
            bad+=1
            if bad<=3:
                print('MISMATCH',it,'state',P['state'])
                for k in sorted(set(wo)|set(wm)):
                    if wo.get(k)!=wm.get(k): print('  mem %#x orig=%s mine=%s'%(k,wo.get(k),wm.get(k)))
                for i,(x,y) in enumerate(zip(lo,lm)):
                    if x!=y: print('  log',i,x,y); break
                if len(lo)!=len(lm): print('  loglen',len(lo),len(lm))
            if os.environ.get('STOP'): break
    print('Hangar_Draw iterations',iters,'mismatches',bad,'limit',lim)
    return bad+lim
if __name__=='__main__':
    cov.start(0x443b88,0x26a0)
    b=run(int(os.environ.get('ITERS','300')),int(os.environ.get('SEED','0')))
    cov.report(80)
    sys.exit(1 if b else 0)
