from eqv import *
import struct
def fb(x): return struct.unpack('<I',struct.pack('<f',x))[0]
M=0x647d28; STR=0x7e1000
DEREF['sndAddEmitter']=[(1,3),(2,3)]
DEREF['sndAddEmitterEx']=[(1,3),(2,3)]
DEREF['sndAddListener']=[(1,3),(2,3),(3,3),(4,3)]
def gen(rng,it):
    idx=rng.randrange(0,4)
    cnt=rng.randrange(1,5)
    letters=[rng.choice('axsvytfkbq') for _ in range(4)]
    zero_at=rng.choice([None,None,1,2,0])
    mm=[rng.uniform(-2,2) for _ in range(12)]
    pos=[[rng.uniform(-30,30) for _ in range(3)] for _ in range(4)]
    def init(e):
        e.wr(0x5f149c+idx,cnt,1,False)
        for k in range(4):
            if zero_at==k: e.wr(0x5f14a0+idx*16+4*k,0,4,False)
            else:
                e.wr(STR+k*16,ord(letters[k]),1,False); e.wr(STR+k*16+1,0x41,1,False); e.wr(STR+k*16+2,0,1,False)
                e.wr(0x5f14a0+idx*16+4*k,STR+k*16,4,False)
        for k,v in enumerate(mm): wrf(e,M+4*k,v)
        for i in range(4):
            for k in range(3): wrf(e,0x647dc8+i*0x90+0x50+4*k,pos[i][k])
            e.wr(0x647dc8+i*0x90+0x4c,0x33,1,False)
        e.wr(0x704ff0,0x1234,4,False)
    return [idx],init,None
over={'Scroller_SetMatrix':lambda e,a:M,'Audio_GetSongData':lambda e,a:0x7e9000,'sndSeqPlay':lambda e,a:0x55}
check(0x4403d6,'Scroller_UpdateSound',gen,iters=int(os.environ.get('ITERS','250')),over=over,retcmp=False)
