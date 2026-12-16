# Title_Run 0x44aea0: the title / main menu / pilot slot state machine. ~115 callees stubbed. Both sides run the same random number of frames
# (the hal_EndFrame stub stops them) or until the function returns; the call logs and all writes below 0x800000 are compared.
from eqv import *
import eqv, cov, struct, math, random as R
eqv.MASKSTACK=True
MENU=0x6492e8; NAMEBUF=0x7e3000; MENUCOPY=0x7e3100; STAR=0x7e3200; NODE=0x7e3300; TT=0x7e3400; PASS=0x7e5000; HST=0x7e5100
BD=0x7e6000; SQ=0x7e7100; SONG=0x7e7200; DL=0x7e7300; LAY=0x7e8000; FL=0x7e9000; TXT=0x7ea000
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
def bf(x): return struct.unpack('<f',struct.pack('<I',x&M32))[0]
def f32(x):
    try: return bf(fb(x))
    except OverflowError: return math.copysign(math.inf,x)
st={}
KV=[0x9000,0x4000,0x500500,0x100400,0x400100,0xa00a00,0x200800,0x800200,0xc00300,0xd000,0x9000|0x4000,0x40000,0x300c00,0xf00,0x8000,0x1000]
def mkstate(it,seed):
    rng=R.Random(seed*100003+it); P=dict(rng=rng,seed=rng.randrange(1<<30))
    P['a']=rng.choice([0,0,0,1,2,3]); P['b']=rng.choice([0,0,0,0,1,2,3,4,5,6,8,9,0x10,0x12,0xb,0x18,0x14,0x1c,0x04,0x0c,0xff,0x11,0x13])
    P['frames']=rng.choice([20,30,40,50,70,90]); nf=P['frames']+5
    def dtv():
        r=rng.random()
        if r<0.02: return float('nan')
        if r<0.35: return rng.choice([0.016,0.0166,0.03,0.05])
        if r<0.55: return rng.choice([0.1,0.2,0.3,0.5])
        if r<0.8: return rng.choice([0.7,1.0,1.5,2.0])
        return rng.uniform(0,3)
    dm=rng.random()
    P['dts']=[(dtv() if dm<0.6 else rng.choice([0.5,1.0,2.0,3.0,0.3])) for _ in range(nf)]
    km=rng.random()
    if km<0.3: P['keys']=[rng.choice([0,0,0,0]+KV) for _ in range(nf)]
    elif km<0.6: P['keys']=[(rng.choice(KV) if rng.random()<0.5 else 0) for _ in range(nf)]
    elif km<0.85: P['keys']=[(rng.choice(KV[:10]) if rng.random()<0.7 else 0) for _ in range(nf)]
    else: P['keys']=[rng.randrange(0,1<<24) if rng.random()<0.3 else 0 for _ in range(nf)]
    P['pfade']=rng.choice([0,0,0.1,0.3,0.7]); P['pstar']=rng.choice([0,0.05,0.2,0.5,0.9,1.0]); P['pexit']=rng.choice([0,0,0.02])
    P['slot']=rng.choice([0,0,0,1,2]); P['ttf']=rng.choice([0.0,0.0,0.0,1.0,0.5])
    P['pvis']=rng.choice([0,0.5,1.0]); P['pclr']=rng.choice([0,1.0,1.0]); P['pidle']=rng.choice([0,0.5,1.0])
    P['pconf']=rng.choice([0.3,0.7,0.9]); P['pv']=rng.choice([0,0.3,0.6,1.0])
    P['f']=lambda: rng.choice([0.0,0.0,1.0,0.5,0.25,rng.random(),rng.random()*2,float('nan') if rng.random()<0.02 else 0.3])
    P['ptype']=rng.random(); P['pmask']=rng.choice([0xffff,0xffff,0xffff,rng.randrange(1<<16)])
    # special: force the exit paths
    P['quitframe']=rng.choice([-1,-1,-1,8,15])
    P['tbl']=rng.random()
    return P
def mkmenu(e,P,rng,screen,calls):
    r=R.Random(P['seed']*7919+screen*131+calls)
    def w8(o,v): e.wr(MENU+o,v&0xff,1,False)
    def w16(o,v): e.wr(MENU+o,v&0xffff,2,False)
    def w32(o,v): e.wr(MENU+o,v&M32,4,False)
    cnt=r.randrange(1,9)
    w32(0,TXT); w8(4,r.choice([0,0,1,2,7,0xb,3,8,screen&0xf])); w8(5,r.choice([0,1,1,2,4,5,7,8,9,0xa])); w32(8,NAMEBUF)
    kinds=[1,1,1,2,3,5,5,6,7,8,9,0xb,0xc,0xe,0xf,0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1a,0x1b,4,0xa,0xd,0,0x1c,0x30]
    ok=0
    for i in range(8):
        k=r.choice(kinds) if i<cnt else 0
        if i==0 and r.random()<0.5: k=r.choice([1,1,2,3,0xc,5,0x12,9,0x19,0x15,0x18])
        w8(0x28+i,k)
        v=r.choice([0,1,4,5,7,8,2,3,6,9,0xa,0xb,0xc,0xd,5,1,4])
        if k==5: v=r.choice([0,1,2,3,4,5,6,6,6,7,8,9,10,11,12,13,14,15,16,17,18,19])
        if k==0x18: v=r.randrange(0,5)
        w32(0x74+4*i,v)
        w16(0x30+4*i,r.randrange(-300,300)); w16(0x32+4*i,r.randrange(-200,200))
    sel=r.randrange(0,cnt)
    w8(0x94,sel); w8(0x95,cnt)
    w16(0x50,r.randrange(-100,100)); w16(0x52,r.randrange(-100,100)); w16(0x96,r.randrange(-100,100))
    m=P['pmask']
    # at least one navigable row
    nav=[i for i in range(cnt)]
    w16(0x98,m)
    # guarantee navigation terminates: row 0 plus the kind-1 value 1 row, with its mask bit set
    w8(0x28,r.choice([1,2,3])); w32(0x74,r.choice([1,4,5,7,0,8])); w16(0x98,m|1)
    if r.random()<0.7:
        w16(0x98,0xffff)
    w32(0x9c,0); w32(0xa0,0)
    for o in range(0xa4,0xf8,4): w32(o,r.randrange(0,5))
def mkinit(P):
    def init(e):
        rng=R.Random(P['seed']+17)
        P['f']=lambda r=R.Random(P['seed']+18): r.choice([0.0,0.0,1.0,0.5,0.25,r.random(),r.random()*2,float('nan') if r.random()<0.02 else 0.3])
        st.clear(); st.update(P=P,rng=R.Random(P['seed']+99),frames=0,K=0,ki=0,di=0,bd=0,calls=0,idle=0,mc=0,sc=0)
        def wb(a,v): e.wr(a,v&0xff,1,False)
        def ww(a,v): e.wr(a,v&0xffff,2,False)
        def wd(a,v): e.wr(a,v&M32,4,False)
        def wf(a,v): wrf(e,a,v)
        # scratch objects
        for a in range(NAMEBUF,NAMEBUF+0x100,4): wd(a,0x2d2d2d2d)
        for a in range(MENUCOPY,MENUCOPY+0x100,4): wd(a,rng.randrange(1<<32))
        wd(STAR+0x14,NODE)
        for a in range(NODE,NODE+0x100,4): wd(a,0)
        for a in range(TT,TT+0x1500,4): wd(a,0)
        wf(TT+0x14bc,P['ttf']); wd(TT+0x14c4,rng.randrange(1,9))
        for i in range(0x40*20): wb(LAY+i,0)
        for k in range(0x40):
            l=LAY+k*0x40
            wd(l+0x14,rng.choice([0x12,0x13,0,2,0x20]));
            for j in range(4): wb(l+0x2c+j,rng.randrange(256))
        for k in range(0x10):
            l=FL+k*0x40
            wd(l+0x14,rng.choice([0x12,0x13,0])); 
            for j in range(4): wb(l+0x2c+j,rng.randrange(256))
        wb(PASS,rng.choice([0,1,2,2,2]))
        for k in range(0x40):
            for j,ch in enumerate(b'text%d'%k+b'\0'): wb(TXT+0x20*k+j,ch)
        # globals
        wd(0x704220,0); wb(0x704225,rng.randrange(0,4)); wb(0x704226,rng.randrange(0,5))
        for k in range(0x704230,0x704240,4): wd(k,rng.randrange(1<<32))
        wd(0x70423c,rng.randrange(1<<32)); wd(0x704240,rng.choice([0,0xffffffff,rng.randrange(1<<32),0x80,0x10]))
        wd(0x704244,rng.randrange(1<<32)); wd(0x704248,rng.choice([0,0x20,0x200000,rng.randrange(1<<32),0x80000,0x20|0x200000]))
        wb(0x704250,rng.choice([0,0x7f,0x80,rng.randrange(256)])); wb(0x704251,rng.choice([0,0x7f,0x80,rng.randrange(256)])); wb(0x704252,rng.choice([0,0,0x7f,0x80,rng.randrange(256)]))
        wb(0x649804,rng.randrange(0,5)); wb(0x64a470,rng.randrange(256))
        for a in (0x6493e0,0x6493ec,0x6493f0,0x649708,0x6497f8,0x64a87c,0x64a960,0x64a47c,0x64a474): wd(a,rng.choice([0x1000+a,0x7e6000+a%0x1000,0]) if a!=0x64a960 else rng.choice([0,0,SQ]))
        wd(0x64970c,0)
        for a in (0x649800,0x64a9c8,0x649c68,0x6497fc): wf(a,P['f']())
        for a in (0x64aac4,0x64aac8): wf(a,P['f']())
        for a in (0x64aacc,0x64aad0,0x64aad4,0x64aad8): wb(a,rng.choice([0,0,1]))
        wb(0x64a9cc,P['slot']); wb(0x649c6c,0)
        for i in range(3):
            s=0x64a880+i*0x48
            wd(s+0xc,rng.choice([0,0,1,0x7e6000])); wb(s+0x16,rng.choice([0,1,1])); wf(s+0x18,rng.choice([0.0,1.0,1.0,0.5,0.9999,float('nan') if rng.random()<0.05 else 0.7]))
            for j in range(0x10,0x16): wb(s+j,0)
        wb(0x649837,0); wb(0x649c64,rng.choice([0,1,1])); wb(0x649850,rng.choice([0,0,1])); wb(0x6493e8,rng.randrange(3)); wb(0x649c6c,rng.choice([0,1]))
        wd(0x649808,0)
    return init
def over_():
    P=st['P']; rng=st['rng']
    def nxt(): return rng.random()
    o={}
    def dt(e,a): v=P['dts'][st['di']%len(P['dts'])]; st['di']+=1; return v
    def poll(e,a): st['K']=P['keys'][st['ki']%len(P['keys'])]; st['ki']+=1; return 0
    o['Frontend_GetFrameDelta']=dt; o['Input_PollMenu']=poll
    o['Input_GetMenuKeys']=lambda e,a: st['K']; o['Input_ReadPlayer']=lambda e,a: st['K']
    def clr(e,a): st['K']&=~a[1]&M32; return 0
    o['Input_ClearMenuBits']=clr
    def endf(e,a):
        st['frames']+=1
        if st['frames']>=P['frames']: raise Halt('frames')
        return 0
    o['hal_EndFrame']=endf
    o['Fade_IsActive']=lambda e,a: 1 if nxt()<P['pfade'] else 0
    def fupd(e,a):
        if P['quitframe']>=0 and st['frames']>=P['quitframe']: return 1
        return 1 if nxt()<P['pfade']*0.7 else 0
    o['Fade_Update']=fupd
    def supd(e,a):
        if P['quitframe']>=0 and st['frames']>=P['quitframe']: return 1
        return 1 if nxt()<P['pstar'] else 0
    o['Star_Update']=supd
    o['Star_Alloc']=lambda e,a: STAR; o['TitleText_Create']=lambda e,a: TT; o['Passcode_Reset']=lambda e,a: PASS; o['HighScores_GetTable']=lambda e,a: HST
    def bd(e,a): st['bd']+=1; return BD+0x20*(st['bd']%0x30)
    for n in ('Backdrop_Alloc','Backdrop_CreateSub','Backdrop_CreateBlank','Backdrop_Load'): o[n]=bd
    def lay(e,a): return LAY+((((a[0]-BD)>>5)&0x3f) if BD<=a[0]<BD+0x600 else 63)*0x40
    o['Backdrop_GetLayer']=lay
    o['Font_GetLayer']=lambda e,a: FL+((a[1]&0xf))*0x40
    o['TextRes_GetString']=lambda e,a: TXT+0x20*(a[0]&0x3f)
    o['LayerPool_GetVisible']=lambda e,a: 1 if nxt()<P['pvis'] else 0
    o['LayerPool_BuildDrawList']=lambda e,a: DL+(a[0]&0xff)
    o['SpeechQueue_Create']=lambda e,a: SQ
    o['SpeechQueue_Update']=lambda e,a: 1 if nxt()<0.4 else 0
    o['Audio_GetSongData']=lambda e,a: SONG
    o['sndSeqPlay']=lambda e,a: 1+int(nxt()*9)
    def conf(e,a):
        r=nxt()
        if r<P['pconf']*0.6: return 0xffff
        return rng.choice([0,1,2,6,0xb,0xc,0xa,0x10,0x11,0xd,0xe,0xf,3,4,5,7,8,9,0xb,0xb])
    o['Title_StepConfirm']=conf
    o['TitleText_Update']=lambda e,a: rng.randrange(0,26)
    def mb(e,a):
        st['mc']+=1; mkmenu(e,P,rng,a[0]&0xff,st['mc']); return MENU
    o['Menu_Build']=mb
    o['Menu_Setup']=lambda e,a: MENUCOPY
    def logo(e,a):
        if nxt()<0.3: e.wr(0x64970c,NODE+0x80,4,False)
        return 0
    o['Title_UpdateLogoFade']=logo
    def cb(e,a): e.wb(a[0],0); return 1
    o['Frontend_ClearByte']=cb
    def sl(e,a): e.wr(0x64a9cc,rng.choice([0,1,2]),1,False); return 0
    o['SaveSlots_Load']=sl
    o['SaveSlots_UpdateScroll']=lambda e,a: (e.wr(0x64a9cc,rng.choice([0,1,2,2]),1,False) if nxt()<0.3 else None) or 0
    def idle(e,a): st['idle']+=1; return 1 if st['idle']%3==0 else 0
    o['sndIsIdle']=idle
    def smooth(e,a):
        x=bf(a[0])
        if x!=x: return float('nan')
        x=min(max(x,0.0),1.0); return f32(x*x*(3-2*x))
    o['Math_SmoothStep']=smooth
    o['ControlDiagram_SetLabels']=lambda e,a: a[1]&0xff
    return o
def rand_(e): return st['rng'].randrange(0,32768)
def fmod_(e):
    x=struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]; y=struct.unpack('<d',e.rd(e.regs['esp']+4*e.argoff+8,8).to_bytes(8,'little'))[0]
    e.log.append(('fmod',struct.unpack('<Q',struct.pack('<d',x))[0],struct.unpack('<Q',struct.pack('<d',y))[0]))
    try: r=math.fmod(x,y)
    except ValueError: r=float('nan')
    e.st.append(r); return 0
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
STRARGS['Backdrop_CreateBlank']=[0]; STRARGS['Backdrop_Load']=[0]; STRARGS['Backdrop_Reload']=[1]; STRARGS['Backdrop_ReloadMasked']=[1]; STRARGS['TextRes_LoadGame']=[0]; STRARGS['SaveSlots_Select']=[1]
DEREF['Font_SetLayerColour']=[(2,1)]
NORM={'Input_GetMenuKeys':{0},'Input_ReadPlayer':{0},'Input_ClearMenuBits':{0},'Menu_SetItemStates':{1},'ControlDiagram_SetLabels':{1},'Menu_Build':{1,2},'TitleText_Update':{2},'Passcode_Screen':{2}}
ANY={'Menu_Build':{2}}   # the upper bytes of this u32 are stale stack/register garbage in the original; mine passes the byte
def norm(x):
    if x[0] in ANY and isinstance(x[1],tuple):
        x=(x[0],tuple('?' if i in ANY[x[0]] else v for i,v in enumerate(x[1])))+tuple(x[2:])
    if x[0] in NORM and isinstance(x[1],tuple):
        return (x[0],tuple(('?' if v=='STK' else (v&0xff)) if i in NORM[x[0]] and (isinstance(v,int) or v=='STK') else v for i,v in enumerate(x[1])))+tuple(x[2:])
    return x
def runside2(side,entry,args,init,over,limit,extra):
    ex=crt_extra(side); stb=stubs_for(side,over,extra)
    for k,v in ex.items():
        if isinstance(k,int): stb[k]=v
    stb.update({k:v for k,v in ex.items() if isinstance(k,str)})
    e=Emu([(EXE,0)]+([(DLL,0)] if side=='m' else []),stb)
    init(e)
    try: e.run(entry,args,limit=limit)
    except Halt as h:
        if str(h)=='limit': e.log.append(('LIMIT',))
        elif str(h)!='frames': raise
    w={a:e.rb(a) for a in e.writes if 0x5e8000<=a<0x800000}
    return w,e.log,e
def run(iters,seed):
    bad=0; lim=0
    for it in range(iters):
        P=mkstate(it,seed); init=mkinit(P); res={}
        for side,entry in (('o',0x44aea0),('m',SYMS['Title_Run'])):
            init_=init
            # the stubs get the per-run state through st (set by init); build `over` after init
            def full_init(e,init_=init_): init_(e)
            ov={}
            class Lazy(dict):
                def __missing__(s,k): raise KeyError(k)
            # over must exist before stubs_for: create it with a fresh st first
            init_tmp=Emu  # (unused)
            st.clear(); st.update(P=P,rng=R.Random(P['seed']+99),frames=0,K=0,ki=0,di=0,bd=0,calls=0,idle=0,mc=0,sc=0)
            ov=over_()
            extra={0x59dcb0:rand_,0x59e3d0:fmod_,0x59dcf0:af}
            if side=='m': extra[SYMS['Shadow_Create']]=mkstub(CALLEES[0x428e4f],ov)
            w,l,e=runside2(side,entry,[P['a'],P['b']],init,ov,2500000,extra)
            res[side]=(w,l,e)
        wo,lo,eo=res['o']; wm,lm,em=res['m']
        # compare final values of every byte either side wrote (a write of the value that was already there is not a difference)
        wo={k:eo.rb(k) for k in set(wo)|set(wm)}; wm={k:em.rb(k) for k in wo}
        lo=[norm(x) for x in lo]; lm=[norm(x) for x in lm]
        if any(x[0]=='LIMIT' for x in lo+lm): print('LIMIT at',it,'b',hex(P['b'])); lim+=1; continue
        if wo!=wm or lo!=lm:
            bad+=1
            if bad<=3:
                print('MISMATCH',it,'b',hex(P['b']))
                for k in sorted(set(wo)|set(wm)):
                    if wo.get(k)!=wm.get(k): print('  mem %#x orig=%s mine=%s'%(k,wo.get(k),wm.get(k)))
                for i,(x,y) in enumerate(zip(lo,lm)):
                    if x!=y: print('  log',i,x,y); print('  prev',lo[max(0,i-6):i]); print('  orig next',lo[i:i+4]); print('  mine next',lm[i:i+4]); break
                if len(lo)!=len(lm): print('  loglen',len(lo),len(lm))
            if os.environ.get('STOP'): break
        if os.environ.get('V'): print(it,'calls',len(lo),'frames',P['frames'])
    print('Title_Run iterations',iters,'mismatches',bad,'limit',lim)
    return bad+lim
if __name__=='__main__':
    if os.environ.get('COV'): cov.start(0x44aea0,0x3c01)
    b=run(int(os.environ.get('ITERS','300')),int(os.environ.get('SEED','0')))
    if os.environ.get('COV'): cov.report(120)
    sys.exit(1 if b else 0)
