from eqv import *
import struct, os
F=lambda x: struct.unpack('<I',struct.pack('<f',x))[0]
S=0x7e6000
cnt=[0]; N=[5]; rs_=[1]
def gen(rng,it):
    level=rng.choice([3,0x13,5,7]); typ=rng.choice([0,1,2,2]); flag=rng.choice([0,1,2])
    flags=rng.choice([0,0,0x20,0x400,1,0x421,0x20|1]); b253=rng.choice([0,1])
    tier=rng.choice([0,1,2,3]); end=rng.choice([20,100,600,1300]); f50=rng.choice([30.0,10.0,100.0]); f54=rng.choice([24.0,1.0,30.0])
    cams=[rng.choice([0,0,5]) for _ in range(6)]
    vols=[rng.randrange(256) for _ in range(3)]
    n=rng.choice([3,5,9,40]); seed=rng.randrange(1<<30)
    def init(e):
        e.wr(0x704240,flags,4,False); e.wr(0x704253,b253,1,False); e.wr(0x647620,tier,1,False)
        for k,a in enumerate((0x704250,0x704251,0x704252)): e.wr(a,vols[k],1,False)
        e.wr(S+0x44,end,4,False); wrf(e,S+0x50,f50); wrf(e,S+0x54,f54)
        for k in range(6): e.wr(S+0x1318+k*0x20,cams[k],4,False)
        e.wr(0x7e8000,seed,4,False); e.wr(0x7e8004,0,4,False)
        for k,a in enumerate((0x704250,)): pass
        N[0]=n
    return [level,typ&0xff,flag],init,None
def rnd(e):
    v=e.rd(0x7e8000,4); v=(v*214013+2531011)&0xffffffff; e.wr(0x7e8000,v,4,False); return (v>>16)&0x7fff
def fu(e,a):
    c=e.rd(0x7e8004,4); e.wr(0x7e8004,c+1,4,False); return 1 if c>=N[0] else 0
def gft(e,a): return [0.016,0.033,0.5,0.0][rnd(e)%4]
def gfp(e,a): return [1.0,0.5,1.0][rnd(e)%3]
def fa(e,a): return rnd(e)%2
def seen(e,a): return rnd(e)%2
def keys(e,a): return [0,1,0xd001,4][rnd(e)%4]
def pe(e,a): return rnd(e)%7
def sfa(e,a): return [1.0,0.8,1.5][rnd(e)%3]
def ci(e,a):
    r=0x7e7000+(rnd(e)%4)*0x10
    return r
def l3(e,a):
    return 0
over={'L3d_UpdateTriggersAt':l3,'Cutscene_IsPlayable':1,'Cutscene_LoadScript':S,'Cutscene_FadeUpdate':fu,'Cutscene_GetFrameTime':gft,'Cutscene_GetFadeProgress':gfp,
 'Cutscene_FadeIsActive':fa,'Settings_GetSeenBit':seen,'Input_GetMenuKeys':keys,'Cutscene_ProcessEvent':pe,'Cutscene_SetFovA':sfa,
 'Cutscene_CreateInstance':ci}
for n,l in {'Cutscene_InitDisplay':[(0,0)],'Cutscene_CreateInstance':[(0,0)],'Cutscene_UpdateTracks':[(0,0)],'Cutscene_UpdateMissiles':[(0,0)],
  'Cutscene_InitNodeMatrices':[(0,0)],'Cutscene_SendDrawMessages':[(0,0)],'Cutscene_RenderView':[(0,0)],'Cutscene_FadeUpdate':[(1,0)],
  'Cutscene_FadeBegin':[(1,0)],'msg_SendToList':[(2,1)]}.items(): DEREF[n]=l
CALLEES[0x42abe1]['argt'][2]='u8 cam'
CALLEES[0x43e4be]['argt'][0]='u8 player'
ex={}
check(0x429778,'Cutscene_Play',gen,iters=int(os.environ.get("IT","150")),over=over,extra_o=ex,extra_m=ex,retcmp=False,limit=400000)
