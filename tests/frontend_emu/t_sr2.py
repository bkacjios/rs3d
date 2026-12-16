from eqv import *
import struct,random
CNT=[0]
def gen(rng,it):
    dts=[rng.choice([0.05,0.5,5.0,20.0,40.0,90.0]) for _ in range(16)]
    n=rng.randrange(3,14)
    ch=rng.randrange(0,4); mode=rng.randrange(0,2); keys=[rng.choice([0,0x1000,0x9000]) for _ in range(16)]
    st={'i':0,'f':0,'k':0}
    def init(e):
        st['i']=0; st['f']=0; st['k']=0
        e.wr(0x647d5c,0x7e2000,4,False); e.wr(0x647d8c,0x7e3000,4,False)
        e.wr(0x647d88+0x24,0x3f800000,4,False); e.wr(0x647d88+0x28,0x40000000,4,False); e.wr(0x647d88+0x2c,0x3f800000,4,False)
        for k in range(6): wrf(e,0x647d88+0xc+4*k,float(k)*0.7)
        for i in range(4):
            b=0x647dc8+i*0x90
            e.wr(b,0x7e4000+i*0x100,4,False); e.wr(0x7e4000+i*0x100,0x7e5000+i*0x100,4,False)
            wrf(e,0x7e5000+i*0x100+0x44,1.5); wrf(e,b+4,rng.choice([0.0,0.5,0.95,1.2,-0.5]))
            wrf(e,b+0x50,1.0+i)
        e.wr(0x647d24,0x7e1000,4,False); e.wr(0x647d20,0x7e1100,4,False); e.wr(0x648030,5,4,False)
        e.wr(0x7e4000+0x28,0,4,False)
    def dtf(e,a):
        v=dts[st['i']%16]; st['i']+=1; return v
    def fu(e,a):
        st['f']+=1; return 1 if st['f']>=n else 0
    def ik(e,a):
        v=keys[st['k']%16]; st['k']+=1; return v
    ov={'Frontend_GetFrameDelta':dtf,'Fade_Update':fu,'Input_GetMenuKeys':ik,'Scroller_BuildLetters':100.0,
        'Math_SmoothStep':lambda e,a:struct.unpack('<f',struct.pack('<I',a[0]))[0],'Backdrop_Load':0x7e6000,
        'Backdrop_GetLayer':0x7e6100,'Fade_IsActive':lambda e,a:st['f']&1}
    return [mode,ch],init,ov
import eqv
DEREF['Scroller_BuildLetters']=[(1,0)]
DEREF['Backdrop_Load']=[(0,2)]
DEREF['Model_LoadPackage']=[(0,3)]
DEREF['Glow_LoadTexture']=[(0,3)]
DEREF['Camera_SplineLookAtEx']=[(0,0),(1,0),(2,0),(3,0)]
DEREF['Glow_Draw']=[(0,0),(1,3)]
ign=('Scroller_InitView','Scroller_LoadPlayerCraft','Scroller_FreeFlyBy','Scroller_SetMatrix','Scroller_FreeObjects','Scroller_Free','Scroller_UncacheObjects','Scroller_HwCallLocked','Backdrop_GetLayer')
# per-iteration overrides: wrap check
import random as R
tot=0;bad=0
for it in range(12):
    rng=R.Random(it)
    a,init,ov=gen(rng,it)
    ro=runside('o',0x43ec30,a,init,ov,limit=400000); 
    init2=gen(R.Random(it),it)[1]
    rm=runside('m',SYMS['Scroller_Run'],a,init2,gen(R.Random(it),it)[2],limit=400000)
    nzf=lambda x:(x[0],(x[1][0]&0xff,x[1][1]&0xff)+tuple(x[1][2:]))+tuple(x[2:]) if x[0]=='hal_SetFog' else x
    nz0=lambda x:(x[0],(x[1][0]&0xff,)+tuple(x[1][1:]))+tuple(x[2:]) if x[0] in ('Input_GetMenuKeys','Scroller_BuildLetters') and x[1] else ((x[0],(0,)+tuple(x[1][1:]))+tuple(x[2:]) if x[0].startswith('hal_Mtx') and x[1] and x[1][0]>0x7e000000 else x)
    nz=lambda x:nzf(nz0(x))
    lo=[nz(x) for x in ro[1] if x[0] not in ign]; lm=[nz(x) for x in rm[1] if x[0] not in ign]
    tot+=1
    ro=(dict((k,v) for k,v in ro[0].items() if not (0x6480c8<=k<0x6480cc or 0x7e300c<=k<0x7e3014 or 0x7e200c<=k<0x7e2014)),ro[1]); rm=(dict((k,v) for k,v in rm[0].items() if not (0x6480c8<=k<0x6480cc or 0x7e300c<=k<0x7e3014 or 0x7e200c<=k<0x7e2014)),rm[1])
    if lo!=lm or ro[0]!=rm[0]:
        bad+=1
        for k,(x,y) in enumerate(zip(lo,lm)):
            if x!=y: print('it',it,'call',k,x,'|',y); break
        else: print('it',it,'len',len(lo),len(lm))
        d=[(hex(k),ro[0].get(k),rm[0].get(k)) for k in set(ro[0])|set(rm[0]) if ro[0].get(k)!=rm[0].get(k)][:6]
        print('  memdiff',d)
print(tot,bad)
