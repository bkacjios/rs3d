from eqv import *
import struct
S=0x7e6000; SL=0x7e5000
NAMES=[b'pl_crafts/xwing',b'pl_crafts/vwing',b'imp_stuff/atat',b'imp_stuff/tiefighter',b'l_xwing',b'xwing',b'IMP_STUFF/ATST',b'reb_stuff/r_train',
       b'gnrc_stuff/cloudcar',b'frontend/end_medal/end_medal',b'imp_stuff/wrld_dvstr',b'l_pl_crafts/awing',b'zzz',b'a/tr_engine',b'x/tr_defense']
def cs(e,a):
    o=b''
    while e.rd(a,1): o+=bytes([e.rd(a,1)]); a+=1
    return o
def gen(rng,it):
    n=rng.randrange(1,5)
    recs=[]
    for i in range(n):
        nm=rng.choice(NAMES); 
        recs.append(dict(name=nm,flag=rng.choice([0x80,0x80,0x80,0]),cut=rng.choice([len(nm),len(nm),3,0x30])))
    lvl=rng.choice([0x13,5]); pg=rng.choice([0,0,1,2]); prog=rng.choice([0,2]); g240=rng.choice([0,1])
    anim=[rng.choice([0,0x7e8000]) for _ in range(32)]
    def init(e):
        e.wr(0x647630,SL,4,False); e.wr(S+0x4a,n,2,False); e.wr(0x704248,prog,4,False); e.wr(0x704240,g240,4,False)
        for i,r in enumerate(recs):
            b=S+0x13d8+i*0x4c
            for k,ch in enumerate(r['name']+b'\0'): e.wr(b+k,ch,1,False)
            e.wr(S+0x13f7+i*0x4c,r['flag'],1,False)
            e.wr(SL+i*0x13c+1,r['cut'],1,False)
        for i in range(32): e.wr(0x646838+4*i,anim[i],4,False)
        for i in range(8):
            ib=0x7e4000+i*0x100; e.wr(ib,0x7e3000,4,False)
        e.wr(0x7e3010,0x7e3100,4,False); e.wr(0x7e3110,0x7e3200,4,False); e.wr(0x7e320c,0xffff,4,False)
        e.wr(0x7e4000+0x64,0xffff,4,False)
    return [S,lvl,pg],init,None
cnt=[0]
import os
def mk(label):
    def f(e,a):
        cnt[0]+=1; e.log.append((label,cs(e,a[0]))); return 0x7e4000+(cnt[0]%8)*0x100
    return f
def lp(e,a): e.log.append(('lp',cs(e,a[0]))); return 0
def dl(e,a): return 0x7e8000+(cnt[0]%3)
def bd(e,a):
    return 0 if cs(e,a[0])[:2]==cs(e,a[1])[:2] and len(cs(e,a[0]))>=2 else 1
over={'Cutscene_BytesDiffer':bd,'Model_CreateInst':mk('mci'),'Model_CloneSingleInst':mk('mcs'),'Model_LoadPackage':lp,'Glow_Create':lambda e,a:0x7e8100,
      'ShadowObj_Create' if False else 'Shadow_Create':lambda e,a:(e.log.append(('sh',a[0],a[1],a[2]&0xffff)),0x7e8200)[1],'Data_LoadResourceEx':lambda e,a:0x7e8300,'asys_Create':lambda e,a:5,'asys_EnableTrack':lambda e,a:6}
DEREF['Model_CreateInst']=[(0,0)]; DEREF['Model_CloneSingleInst']=[(0,0)]; DEREF['Model_LoadPackage']=[(0,0)]
import eqv
_o=eqv.runside
def rs(*a,**k):
    cnt[0]=0; return _o(*a,**k)
eqv.runside=rs
CALLEES[0x583f20]['conv']='thiscall'; CALLEES[0x48785b]['argt'][2]='u16 type'
import emu as _em
_oldstep=_em.Emu.step
def _st(self,ins,mn,ops,nxt):
    if 0x42b3ad<=ins.address<=0x42b420 and os.environ.get('DBG'):
        bp=self.regs['ebp']; print(hex(ins.address),ins.mnemonic,ins.op_str,'j',self.rd(bp-0x818,2),'ecx',hex(self.regs['ecx']&0xff),'ch',[chr(self.rd(bp-0x40+q,1)) for q in range(5)])
    return _oldstep(self,ins,mn,ops,nxt)
import os
if os.environ.get('DBG'): _em.Emu.step=_st
check(0x42b1c2,'Cutscene_CreateCrafts',gen,iters=600,over=over,retcmp=False,limit=300000,ignore=('Cutscene_BytesDiffer',))
