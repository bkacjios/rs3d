from eqv import *
import struct
B=0x7e7000; D=0x7e6000
def gen(rng,it):
    ln=rng.choice([16,16,16,20,5]); 
    seq=[0xff,0xe0,ln>>8,ln&255]+list(b'JFIF\0')+[1,rng.choice([1,1,2]),rng.randrange(256),0,1,0,1,rng.choice([0,0,0,2]),rng.choice([0,0,0,3])]
    seq+= [rng.randrange(256) for _ in range(30)]
    if rng.random()<0.4: seq[rng.randrange(0,9)]^=rng.randrange(1,256)
    skew=rng.choice([0,0,1])
    def init(e):
        for k,b in enumerate(seq): e.wb(B+k,b)
        e.wr(D+0x34,B,4,False); e.wr(D+0x30,B+skew,4,False)
    return [D],init,None
check(0x436caa,'JpegDec_FindJfif',gen,iters=400,retmask=0xff)
