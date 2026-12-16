from eqv import *
import struct
T=0x7e1000; R=0x7e2000; HEAP0=0x7e4000
st={}
def fl(v): return struct.unpack('<f',struct.pack('<I',v&M32))[0]
def gen(rng,it):
    words=[]
    for _ in range(rng.randrange(1,30)):
        w=''.join(rng.choice('ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefgh,.!') for _ in range(rng.randrange(1,7)))
        words.append(w)
    s=''
    for w in words:
        s+=w
        r=rng.random()
        s+=' ' if r<0.8 else ('\n' if r<0.9 else rng.choice(['*','{','}',' * ','{ ','} ']))
    if it%5==0: s='*'+s
    if it%7==0: s='{'+s
    if it%11==0: s='}'+s
    if it%13==0: s=' '+s
    if rng.random()<0.5: s=s.rstrip()
    wmode=rng.choice([0,1,2])
    row=rng.randrange(0,256)
    def init(e):
        st['heap']=HEAP0; st['wmode']=wmode
        for k,ch in enumerate(s.encode()+b'\0'): e.wr(T+k,ch,1,False)
        for k in range(0x60): e.wr(R+k,0x77,1,False)
    return [row,R],init,None
def malloc(e,a):
    p=st['heap']; st['heap']+=(a[0]+0xf)&~0xf; st['heap']+=0x10; return p
def cw(e,a):
    ch=a[1]&0xff
    if st['wmode']==0: return 20+ch%40
    if st['wmode']==1: return 0xfff0 if ch%17==0 else 30+(ch*7)%60
    return 64
def mat(e,a): return 0xffff if (a[1]&0xff)%5==0 else 0x100+(a[1]&0xff)
def solid(e,a): return 0x200+(a[1]&0xff)
def initrow(e,a):
    q=a[6]; x0=fl(a[2]); y0=fl(a[3]); sx=fl(a[4])
    for k,(vx,vy) in enumerate([(0,0),(1,0),(0,1),(1,1)]):
        for j,v in enumerate((x0+vx*sx*0.5,y0+vy*sx*0.5,float(a[7]))): wrf(e,q+12*k+4*j,v)
    return 0
def copy(e,a):
    for k in range(a[2]): e.wb(a[0]+k,e.rb(a[1]+k))
    return 0
def tr(e,a): return T
def af(e): e.log.append(('Assert',e.cstr(e.arg(0)),e.cstr(e.arg(1)),e.arg(2))); return 0
DEREF['Scroller_InitRow']=[(6,0)]
DEREF['hal_MemCopy']=[(1,0)]
over={'gsys_malloc':malloc,'Font_GetCharWidth':cw,'Font_GetAlphaMaterial':mat,'Font_GetSolidMaterial':solid,'Scroller_InitRow':initrow,'hal_MemCopy':copy,'TextRes_GetString':tr}
bad=0; N=int(os.environ.get('ITERS','300')); rng=random.Random(5); lens=[]
for it in range(N):
    args,init,_=gen(rng,it)
    r={}
    for side,entry in (('o',0x43f965),('m',SYMS['Scroller_BuildLetters'])):
        w,l,e=runside(side,entry,args,init,over,200000,{0x59dcf0:af},None)
        r[side]=(w,l,e.st[-1] if e.st else None)
    lens.append(len(r['o'][1]))
    if r['o']!=r['m']:
        bad+=1
        if bad<=3:
            print('MISMATCH',it,r['o'][2],r['m'][2])
            wo,wm=r['o'][0],r['m'][0]
            for k in sorted(set(wo)|set(wm)):
                if wo.get(k)!=wm.get(k): print('  mem %#x %s %s'%(k,wo.get(k),wm.get(k))); break
            for i,(x,y) in enumerate(zip(r['o'][1],r['m'][1])):
                if x!=y: print('  log',i,x,y); break
            print('  loglen',len(r['o'][1]),len(r['m'][1]))
print('Scroller_BuildLetters iterations',N,'mismatches',bad,'avg log',sum(lens)//max(1,len(lens)))
