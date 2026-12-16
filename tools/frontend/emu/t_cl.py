from eqv import *
def gen(rng,it):
    prog=rng.randrange(0,1<<32) if it%2 else rng.choice([0,0x80,0x40000,0x1000|0x200])
    w=rng.choice([4,8,64]); h=rng.choice([3,8,32])
    def init(e):
        e.wr(0x704248,prog,4,False)
        for i in range(0x30): e.wr(0x7e2000+i,0,1,False)
        e.wr(0x7e2008,w,2,False); e.wr(0x7e200a,h,2,False); e.wr(0x7e200c,0x7e3000,4,False)
        for i in range(w*h*2): e.wr(0x7e3000+i,(i*7+it)&0xff,1,False)
        e.wr(0x7e2018,0x41200000,4,False); e.wr(0x7e201c,0x41a00000,4,False)
        e.wr(0x7e2014,0x10,4,False)
        e.wr(0x6493e0,0x7e1111,4,False)
    return [],init,None
def cb(e,a):
    p=a[0]; n=0
    while e.rd(p,1): p+=1
    return 0x7e4000+e.rd(p-1,1)*0x10+n
over={'Backdrop_GetLayer':lambda e,a:0x7e2000,'Backdrop_CreateBlank':cb,'gsys_malloc':lambda e,a:0x7e8000}
DEREF['Backdrop_CreateBlank']=[(0,1)]
check(0x44ed23,'Title_CreateLogo',gen,iters=40,limit=400000,over=over,retcmp=False)
