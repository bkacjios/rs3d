#!/usr/bin/env python3
"""Equivalence check of a decompiled function against the original, by emulation (capstone).
usage in scripts: from eqv import *; check(orig_addr, 'Symbol', argsgen, init, iters)"""
import sys,re,glob,subprocess,random,struct,math,os
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from emu import *
REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../..'))
EXE=os.path.join(REPO,'../work/game/original.exe')
DLL=os.environ.get('EQV_DLL',os.path.expanduser('~/.cache/rs-check/frontend/build-off/rogue_re.dll'))  # built by tools/check.sh --name frontend
def split_args(a):
    a=a.strip()
    if a in('','void'): return []
    out=[];d=0;cur=''
    for ch in a:
        if ch=='(':d+=1
        if ch==')':d-=1
        if ch==',' and d==0: out.append(cur);cur=''
        else: cur+=ch
    out.append(cur); return out
STRARGS={}   # name -> [argidx]: log the C string the argument points to (our string literals live at other addresses than the EXE's)
MASKSTACK=False   # tests set eqv.MASKSTACK=True: pointer args into the stack (frame sizes differ between the original and our code) are logged as 'STK'
DEREF={}   # name -> [(argidx, ndwords)]: log pointed-to dwords instead of the pointer
CALLEES={}   # addr -> dict(name,nargs,conv,retf)
def load_callees():
    for f in glob.glob(REPO+'/annotations/*/functions.tsv'):
        for l in open(f):
            if l[0]=='#': continue
            p=l.rstrip('\n').split('\t')
            if len(p)<3: continue
            try: a=int(p[0],16)
            except: continue
            m=re.match(r'(.*?)\b(\w+)\s*\((.*)\)\s*$',p[2])
            if not m: continue
            pre=m.group(1); args=split_args(m.group(3))
            conv='cdecl'
            for c in('fastcall','thiscall','stdcall'):
                if '__'+c in pre or ('['+'__'+c+']') in (p[3] if len(p)>3 else ''): conv=c
            retf=bool(re.match(r'\s*(f32|float|double)\s',pre))
            CALLEES[a]=dict(name=m.group(2),nargs=len(args),conv=conv,retf=retf,argt=args)
load_callees()
# FIXCONV: float-arg thiscall functions annotated as fastcall
for _a in (0x568790,0x568870,0x5686b0,0x568740,0x568820,0x568900):
    if _a in CALLEES: CALLEES[_a]['conv']='thiscall'; CALLEES[_a]['nargs']=2
SYMS={}
def load_syms():
    out=subprocess.check_output(['nm','-n',DLL]).decode().split('\n')
    SYMS.clear()
    for l in out:
        p=l.split()
        if len(p)==3 and p[1] in 'Tt':
            m=re.match(r'^[_@]*([A-Za-z0-9_.]+?)(@\d+)?$',p[2])
            SYMS[m.group(1) if m else p[2]]=int(p[0],16)
load_syms()
class Ctx:
    def __init__(s): s.over={}; s.seq={}
def mkstub(info,over):
    name=info['name']; n=info['nargs']; conv=info['conv']
    def f(e):
        if conv=='cdecl' or conv=='stdcall': args=[e.arg(i) for i in range(n)]
        elif conv=='thiscall': args=[e.regs['ecx']]+[e.arg(i) for i in range(n-1)]
        else: args=[e.regs['ecx'],e.regs['edx']][:n]+[e.arg(i) for i in range(max(0,n-2))]
        def msk(a,t):
            t=t.strip()
            if re.match(r'(const\s+)?(u8|s8|char|bool)\s*\w*$',t): return a&0xff
            if re.match(r'(u16|s16)\s*\w*$',t): return a&0xffff
            return a&M32
        ts=info['argt']
        la=[msk(a,ts[i]) if i<len(ts) else a&M32 for i,a in enumerate(args)]
        for _i,_n in DEREF.get(name,()):
            la[_i]=(args[_i]&0xff) if _n<0 else tuple(e.rd((args[_i]&M32)+4*k,4) for k in range(_n))
        if MASKSTACK: la=[('STK' if isinstance(x,int) and 0x7efe0000<=x<=0x7f000000 else x) for x in la]
        for _i in STRARGS.get(name,()): la[_i]=e.cstr(args[_i]&M32)
        e.log.append((name,tuple(la)))
        if name in over:
            r=over[name]; r=r(e,args) if callable(r) else r
        else: r=0
        if info['retf']:
            e.st.append(float(r) if not isinstance(r,float) else r); r=0
        if conv in('stdcall',): e.regs['esp']=(e.regs['esp']+4*n)&M32
        elif conv=='thiscall': e.regs['esp']=(e.regs['esp']+4*(n-1))&M32
        elif conv=='fastcall': e.regs['esp']=(e.regs['esp']+4*max(0,n-2))&M32
        return r
    return f
def stubs_for(side,over,extra=None):
    st={}
    for a,i in CALLEES.items(): st[a]=mkstub(i,over)
    if side=='m':
        for a,i in CALLEES.items():
            if i['name'] in SYMS: st[SYMS[i['name']]]=mkstub(i,over)
    if extra: st.update(extra)
    return st
def crt_extra(side):
    ex={}
    def strlen(e): return len(e.cstr(e.arg(0)))
    def memset(e):
        for i in range(e.arg(2)): e.wb(e.arg(0)+i,e.arg(1))
        return e.arg(0)
    def memcpy(e):
        for i in range(e.arg(2)): e.wb(e.arg(0)+i,e.rb(e.arg(1)+i))
        return e.arg(0)
    ex['strlen']=strlen; ex['memset']=memset; ex['memcpy']=memcpy
    def ftol(e):
        v=e.st.pop()
        # 0059e130 stores 64 bits (fistp qword) and returns the low half: NaN and |v| >= 2^63 give 0, values beyond 32 bits wrap.
        # `(s32)x` compiles to a 32-bit fistp (0x80000000 for those): use (s32)(long long)x in C where that can happen.
        if v!=v or abs(v)>=2.0**63: return 0
        return int(math.trunc(v))&0xffffffff
    def fsin(e):
        import struct as _s; _v=_s.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
        if os.environ.get('DBG'): print(side,'sin',_v,e.st[-3:])
        e.st.append(math.sin(_v)); return 0
    def fcos(e):
        import struct as _s; _v=_s.unpack('<d',e.rd(e.regs['esp']+4*e.argoff,8).to_bytes(8,'little'))[0]
        if os.environ.get('DBG'): print(side,'cos',repr(_v))
        e.st.append(math.cos(_v)); return 0
    def sprintf_(e):
        import re as _re
        def cs(a):
            o=b''
            while e.rd(a,1): o+=bytes([e.rd(a,1)]); a+=1
            return o
        dst=e.arg(0); fmt=cs(e.arg(1)); ai=[2]
        def sub(m):
            v=e.arg(ai[0]); ai[0]+=1
            if m.group(0)[-1:]==b's': return cs(v)
            if v&0x80000000: v-=1<<32
            return (b'%'+m.group(0)[1:-1]+b'd')%v
        out=_re.sub(rb'%[0-9]*[ds]',sub,fmt)
        for k,ch in enumerate(out+b'\0'): e.wr(dst+k,ch,1,False)
        return len(out)
    def cstr(e,a):
        o=b''
        while e.rd(a,1): o+=bytes([e.rd(a,1)]); a+=1
        return o
    def strcmp_(e):
        x=cstr(e,e.arg(0)); y=cstr(e,e.arg(1)); return (x>y)-(x<y)
    def strcpy_(e):
        d=e.arg(0)
        for k,ch in enumerate(cstr(e,e.arg(1))+b'\0'): e.wr(d+k,ch,1,False)
        return d
    ex[0x59e570]=strcmp_; ex[0x59ec10]=strcpy_
    ex[0x59e470]=sprintf_
    ex[0x59e094]=fcos; ex[0x59e334]=fsin; ex[0x59e130]=ftol; ex[0x59ed00]=strlen; ex[0x59e410]=memset
    return ex
def runside(side,entry,args,init,over,limit=20000,extra=None,fastregs=None):
    ex=crt_extra(side)
    st=stubs_for(side,over,extra)
    for k,v in ex.items():
        if isinstance(k,int): st[k]=v
    imps={k:v for k,v in ex.items() if isinstance(k,str)}
    st.update(imps)
    e=Emu([(EXE,0)] + ([(DLL,0)] if side=='m' else []),st)
    if init: init(e)
    if fastregs:
        for k,v in fastregs.items(): e.regs[k]=v
    try: e.run(entry,args,limit=limit)
    except Halt as h:
        if str(h)!='limit': raise
        e.log.append(('LIMIT',))
    w={a:e.rb(a) for a in e.writes if 0x5e8000<=a<0x800000}
    return w,e.log,e
def check(oaddr,sym,gen,iters=200,over=None,limit=20000,extra_o=None,extra_m=None,seed=1,quiet=False,retcmp=True,ignore=(),retmask=0xffffffff):
    """gen(rng) -> (args, init(e), fastregs or None)"""
    over=over or {}; rng=random.Random(seed+int(os.environ.get('SEED','0'))); bad=0
    for it in range(iters):
        args,init,fr=gen(rng,it)[:3]
        wo,lo,eo=runside('o',oaddr,args,init,over,limit,extra_o,fr)
        wm,lm,em=runside('m',SYMS[sym],args,init,over,limit,extra_m,fr)
        lo=[x for x in lo if x[0] not in ignore]; lm=[x for x in lm if x[0] not in ignore]
        ro=eo.regs['eax']; rm=em.regs['eax']
        if wo!=wm or lo!=lm or (retcmp and (ro&retmask)!=(rm&retmask)):
            bad+=1
            if bad<=3 and not quiet:
                print('MISMATCH it',it,'args',args,'ret',hex(ro),hex(rm))
                for k in sorted(set(wo)|set(wm)):
                    if wo.get(k)!=wm.get(k): print('  mem %#x orig=%s mine=%s'%(k,wo.get(k),wm.get(k)))
                for i,(x,y) in enumerate(zip(lo,lm)):
                    if x!=y: print('  log',i,x,y); break
                if len(lo)!=len(lm): print('  loglen',len(lo),len(lm), lo[-2:], lm[-2:])
    print(sym,'iterations',iters,'mismatches',bad)
    return bad
def wrf(e,a,v): e.wr(a,struct.unpack('<I',struct.pack('<f',v))[0],4,False)
