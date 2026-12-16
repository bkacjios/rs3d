from eqv import *
import struct
def gen(rng,it):
    a=rng.choice([0,1,5,0x10,18]); b=rng.choice([0,0,1,2,3])
    st=[rng.randrange(0,400) for _ in range(3)]; sc=rng.randrange(0,5000); li=rng.randrange(0,5); ot=rng.randrange(0,9)
    med=[rng.choice([0,1,2,3]) for _ in range(19)]; lv=rng.randrange(-1,5); old=rng.randrange(0,9)
    def init(e):
        for i,v in enumerate(st): e.wr(0x7e2000+4*i,v,4,False)
        e.wr(0x7e200c,sc,2,False); e.wr(0x7e200e,li,1,False); e.wr(0x7e200f,ot,1,False)
        for i,v in enumerate(med): e.wr(0x70494c+i,v,1,False)
        e.wr(0x704940,lv&0xff,1,False); e.wr(0x704941,old,1,False); e.wr(0x704224,2,1,False)
        e.wr(0x704226,0,1,False)
        for n in range(256):
            for k,ch in enumerate(((b'%d-%d;' if n in (0xc9,0xce) else b'%s;' if n in (0xc6,0xd7,0xd9,0xda) else b'%d;')+bytes([65+n%26])+b'\0')): e.wr(0x7e5000+n*0x20+k,ch,1,False)
        for k,ch in enumerate(b'MSG\0'): e.wr(0x7e4000+k,ch,1,False)
    return [0x7e2000,a,b],init,None
req=lambda e,a:0x7e3000
def init_req(): pass
over={'Medal_GetRequirement':req,'Medal_Earned':lambda e,a:a[0]&3,'Medal_CheckRequirements':lambda e,a:(a[1]&0x1f)^0x15,
 'Medal_GetPercentDestroyed':lambda e,a:77,'Medals_ComputeRank':lambda e,a:3,'Cheat_GetUnlockMessage':lambda e,a:(0x7e4000 if a[0]&1 else 0),
 'TextRes_GetString':lambda e,a:0x7e5000+(a[0]&0xff)*0x20,'Font_GetLayer':lambda e,a:0x7e6000+a[1]*0x30}
DEREF['Font_SetText']=[(1,12)]
DEREF['Font_SetTabStops']=[(1,2)]
check(0x4586be,'Tally_BuildText',gen,iters=60,over=over,retcmp=False)
