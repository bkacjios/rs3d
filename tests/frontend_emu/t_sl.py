from eqv import *
import struct
S=0x64a880
def gen(rng,it):
    mk=rng.randrange(8); cur=rng.randrange(-1,3)&0xff; nm=[rng.choice([b'ABC\0',b'AB\0\0',b'ABCD\0']) for _ in range(3)]; lv=[rng.randrange(0,40) for _ in range(3)]
    def init(e):
        e.wr(0x6493e0,0x7e1111,4,False); e.wr(0x64aac0,0x7e7000,4,False)
        for i in range(3):
            p=0x7e2000+i*0x100
            for k,ch in enumerate(nm[i]): e.wr(p+k,ch,1,False)
            e.wr(p+0x15,i+5,1,False); e.wr(p+0x16,lv[i],1,False)
            e.wr(S+i*0x48,0x7e3000+i*0x10,4,False)
    return [],init,None
over={'Save_NoOp1':lambda e,a:over_mk[0],'Save_NoOp2':lambda e,a:over_cur[0],'Save_GetSlot':lambda e,a:0x7e2000+(a[0]&0xff)*0x100,'Save_UnpackMedals':lambda e,a:0,'Title_FormatMedals':lambda e,a:0,'SaveSlots_Update':lambda e,a:0}
over_mk=[0]; over_cur=[0]
DEREF['SaveSlots_Select']=[(1,4)]
DEREF['Title_FormatMedals']=[(0,0)]
DEREF['Save_UnpackMedals']=[(1,0)]
import random
for mk_ in range(8):
  for cur in (0,1,2,255):
    over_mk[0]=mk_; over_cur[0]=cur
    check(0x44f0c8,'SaveSlots_Load',gen,iters=3,over=over,retcmp=False,ignore=('SaveSlots_Select','Title_FormatMedals','Save_UnpackMedals'))
print('done')
