# Tiny x86-32 interpreter (capstone) to compare an original function with our compiled replacement.
import struct, pefile, capstone, math, re
from capstone.x86 import *
M32=0xffffffff
class Halt(Exception): pass
_IMG={}
class Emu:
    def __init__(s, images, stubs, strict=True):
        s.pages={}; s.regs=dict.fromkeys(['eax','ebx','ecx','edx','esi','edi','ebp','esp'],0)
        s.zf=s.sf=s.cf=s.of=s.pf=0; s.fsw=0; s.st=[]; s.log=[]; s.stubs=stubs; s.writes={}
        s.md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); s.md.detail=True
        s.imports={}
        key=tuple(p for p,b in images)
        if key not in _IMG:
            s.pages={}; s.imports={}
            for path,base in images: s.load(path)
            _IMG[key]=(s.pages,s.imports,{})
        s.base,s.imports,s.cache=_IMG[key]
        s.pages=dict(s.base); s.own=set()
    def load(s,path):
        pe=pefile.PE(path); base=pe.OPTIONAL_HEADER.ImageBase
        for sec in pe.sections:
            d=sec.get_data(); va=base+sec.VirtualAddress
            d=d+b'\0'*(max(sec.Misc_VirtualSize,len(d))-len(d))
            for i in range(0,len(d),4096):
                pg=(va+i)>>12
                s.pages[pg]=bytearray(d[i:i+4096].ljust(4096,b'\0'))
        if hasattr(pe,'DIRECTORY_ENTRY_IMPORT'):
            for e in pe.DIRECTORY_ENTRY_IMPORT:
                for im in e.imports:
                    if im.name: s.imports[im.address]=im.name.decode()
    def rb(s,a): 
        p=s.pages.get(a>>12); return p[a&4095] if p else 0
    def wb(s,a,v,track=True):
        pg=a>>12
        if pg not in s.own:
            s.pages[pg]=bytearray(s.pages.get(pg) or 4096); s.own.add(pg)
        s.pages[pg][a&4095]=v&255
        if track: s.writes[a]=v&255
    def rd(s,a,n): return int.from_bytes(bytes(s.rb(a+i) for i in range(n)),'little')
    def wr(s,a,v,n,track=True):
        for i in range(n): s.wb(a+i,(v>>(8*i))&255,track)
    def cstr(s,a):
        o=b''
        while s.rb(a): o+=bytes([s.rb(a)]); a+=1
        return o
    # registers
    R={'al':('eax',0,8),'cl':('ecx',0,8),'dl':('edx',0,8),'bl':('ebx',0,8),'ah':('eax',8,8),'ch':('ecx',8,8),'dh':('edx',8,8),'bh':('ebx',8,8),
       'ax':('eax',0,16),'cx':('ecx',0,16),'dx':('edx',0,16),'bx':('ebx',0,16),'si':('esi',0,16),'di':('edi',0,16),'bp':('ebp',0,16),'sp':('esp',0,16)}
    def getreg(s,n):
        if n in s.regs: return s.regs[n]
        r,sh,w=s.R[n]; return (s.regs[r]>>sh)&((1<<w)-1)
    def setreg(s,n,v):
        if n in s.regs: s.regs[n]=v&M32; return
        r,sh,w=s.R[n]; m=((1<<w)-1)<<sh; s.regs[r]=(s.regs[r]&~m&M32)|((v<<sh)&m)
    def ea(s,op,ins):
        m=op.mem; a=m.disp
        if m.base: a+=s.getreg(ins.reg_name(m.base))
        if m.index: a+=s.getreg(ins.reg_name(m.index))*m.scale
        return a&M32
    def read(s,op,ins):
        if op.type==X86_OP_REG: return s.getreg(ins.reg_name(op.reg))
        if op.type==X86_OP_IMM: return op.imm&M32 if op.size==4 else op.imm&((1<<(8*op.size))-1)
        return s.rd(s.ea(op,ins),op.size)
    def write(s,op,ins,v):
        if op.type==X86_OP_REG: s.setreg(ins.reg_name(op.reg),v)
        else: s.wr(s.ea(op,ins),v,op.size)
    def push(s,v): s.regs['esp']=(s.regs['esp']-4)&M32; s.wr(s.regs['esp'],v,4,False)
    def pop(s): v=s.rd(s.regs['esp'],4); s.regs['esp']=(s.regs['esp']+4)&M32; return v
    def flags(s,r,w,cf=None,of=None):
        m=(1<<(8*w))-1; r&=m; s.zf=int(r==0); s.sf=(r>>(8*w-1))&1
        if cf is not None: s.cf=cf
        if of is not None: s.of=of
    def cond(s,mn):
        c=mn[1:]
        t={'e':s.zf,'z':s.zf,'ne':not s.zf,'nz':not s.zf,'a':not(s.cf or s.zf),'ae':not s.cf,'b':s.cf,'be':s.cf or s.zf,'nb':not s.cf,'nae':s.cf,'na':s.cf or s.zf,
           'g':(not s.zf) and s.sf==s.of,'ge':s.sf==s.of,'l':s.sf!=s.of,'le':s.zf or s.sf!=s.of,'s':s.sf,'ns':not s.sf,'nl':s.sf==s.of,'nle':(not s.zf) and s.sf==s.of,'ng':s.zf or s.sf!=s.of,'p':s.pf,'np':not s.pf,'nge':s.sf!=s.of}
        return bool(t[c])
    def run(s,entry,args,limit=200000):
        s.regs['esp']=0x7f000000; s.regs['ebp']=0
        for a in reversed(args): s.push(a&M32)
        s.push(0xdead0000)
        pc=entry; n=0
        while True:
            if pc==0xdead0000: return s.regs['eax']
            n+=1
            if n>1 and pc in s.stubs and pc!=entry:
                s.argoff=1; s.regs['eax']=s.stubs[pc](s)&M32; s.argoff=0; pc=s.pop(); continue
            if n>limit: raise Halt('limit')
            code=bytes(s.rb(pc+i) for i in range(16))
            if pc not in s.cache: s.cache[pc]=next(s.md.disasm(code,pc))
            ins=s.cache[pc]
            nxt=pc+ins.size; mn=ins.mnemonic; ops=ins.operands
            pc=s.step(ins,mn,ops,nxt)
    def step(s,ins,mn,ops,nxt):
        r=s.read; w=s.write
        def sz(o): return o.size
        if mn=='mov': w(ops[0],ins,r(ops[1],ins))
        elif mn in('movzx',): w(ops[0],ins,r(ops[1],ins))
        elif mn=='movsx':
            v=r(ops[1],ins); b=8*ops[1].size
            if v>>(b-1): v-= 1<<b
            w(ops[0],ins,v&M32)
        elif mn=='lea': w(ops[0],ins,s.ea(ops[1],ins))
        elif mn in('add','sub','cmp','and','or','xor','test','adc','sbb'):
            n=ops[0].size; m=(1<<(8*n))-1; a=r(ops[0],ins)&m; b=r(ops[1],ins)
            if ops[1].type==X86_OP_IMM and ops[1].size!=n: b=ops[1].imm&m
            b&=m
            if mn=='add': res=a+b; s.flags(res,n,int(res>m),int(((a^res)&(b^res))>>(8*n-1)&1))
            elif mn=='adc': res=a+b+s.cf; s.flags(res,n,int(res>m),0)
            elif mn in('sub','cmp'): res=a-b; s.flags(res,n,int(a<b),int(((a^b)&(a^res))>>(8*n-1)&1))
            elif mn=='sbb': res=a-b-s.cf; s.flags(res,n,int(a<b+s.cf),0)
            elif mn in('and','test'): res=a&b; s.flags(res,n,0,0)
            elif mn=='or': res=a|b; s.flags(res,n,0,0)
            else: res=a^b; s.flags(res,n,0,0)
            if mn not in('cmp','test'): w(ops[0],ins,res&m)
        elif mn in('inc','dec'):
            n=ops[0].size; m=(1<<(8*n))-1; a=r(ops[0],ins); res=a+(1 if mn=='inc' else -1); s.flags(res,n); w(ops[0],ins,res&m)
        elif mn=='neg':
            n=ops[0].size; m=(1<<(8*n))-1; a=r(ops[0],ins); res=(-a)&m; s.flags(res,n,int(a!=0),0); w(ops[0],ins,res)
        elif mn=='not': n=ops[0].size; w(ops[0],ins,(~r(ops[0],ins))&((1<<(8*n))-1))
        elif mn in('rol','ror'):
            n=8*ops[0].size; a=r(ops[0],ins); c=r(ops[1],ins)%n
            if mn=='ror': c=(n-c)%n
            w(ops[0],ins,((a<<c)|(a>>(n-c)))&((1<<n)-1) if c else a)
        elif mn in('shl','sal','shr','sar'):
            n=ops[0].size; m=(1<<(8*n))-1; a=r(ops[0],ins); c=(r(ops[1],ins) if len(ops)>1 else 1)&31
            if c:
                if mn in('shl','sal'): res=(a<<c)&m; s.cf=(a>>(8*n-c))&1
                elif mn=='shr': res=a>>c; s.cf=(a>>(c-1))&1
                else:
                    sa=a-(1<<(8*n)) if a>>(8*n-1) else a; res=(sa>>c)&m; s.cf=(sa>>(c-1))&1
                s.flags(res,n); w(ops[0],ins,res)
        elif mn=='imul':
            def sg(v,n): return v-(1<<(8*n)) if v>>(8*n-1) else v
            if len(ops)==1:
                a=sg(s.regs['eax'],4); b=sg(r(ops[0],ins),4); p=a*b
                s.regs['eax']=p&M32; s.regs['edx']=(p>>32)&M32; return nxt
            if len(ops)==2: a=sg(r(ops[0],ins),4); b=sg(r(ops[1],ins),4)
            else: a=sg(r(ops[1],ins),4); b=ops[2].imm
            w(ops[0],ins,(a*b)&M32)
        elif mn=='mul' and len(ops)==1:
            p=s.regs['eax']*(r(ops[0],ins)&M32); s.regs['eax']=p&M32; s.regs['edx']=(p>>32)&M32; s.cf=s.of=int(bool(p>>32)) if hasattr(s,'of') else int(bool(p>>32))
        elif mn in('idiv','div'):
            d=r(ops[0],ins)&M32; n=(s.regs['edx']<<32)|s.regs['eax']
            if mn=='idiv':
                if d>>31: d-=1<<32
                if n>>63: n-=1<<64
                q=int(n/d) if abs(n)<2**52 else (abs(n)//abs(d))*(1 if (n<0)==(d<0) else -1)
                rem=n-q*d
            else: q=n//d; rem=n%d
            s.regs['eax']=q&M32; s.regs['edx']=rem&M32
        elif mn=='cdq': s.regs['edx']=M32 if s.regs['eax']>>31 else 0
        elif mn=='cwde':
            v=s.regs['eax']&0xffff; s.regs['eax']=(v-0x10000 if v>>15 else v)&M32
        elif mn=='push': s.push(r(ops[0],ins) if ops[0].type!=X86_OP_IMM else ops[0].imm&M32)
        elif mn=='pop': w(ops[0],ins,s.pop())
        elif mn=='leave': s.regs['esp']=s.regs['ebp']; s.regs['ebp']=s.pop()
        elif mn in('nop','wait','fwait'): pass
        elif mn=='ret': return s.pop()
        elif mn=='jmp':
            if ops[0].type==X86_OP_IMM: return ops[0].imm
            if ops[0].type==X86_OP_MEM and s.ea(ops[0],ins) in s.imports: return s.do_import(s.imports[s.ea(ops[0],ins)],nxt,True)
            return r(ops[0],ins)
        elif mn=='call':
            if ops[0].type==X86_OP_IMM: tgt=ops[0].imm
            elif ops[0].type==X86_OP_MEM and s.ea(ops[0],ins) in s.imports: return s.do_import(s.imports[s.ea(ops[0],ins)],nxt,False)
            else: tgt=r(ops[0],ins)
            return s.do_call(tgt,nxt)
        elif mn.startswith('j'):
            if s.cond(mn): return ops[0].imm
        elif mn.startswith('set'): w(ops[0],ins,int(s.cond('j'+mn[3:])))
        elif mn.startswith('cmov'):
            if s.cond('j'+mn[4:]): w(ops[0],ins,r(ops[1],ins))
        elif mn=='bt': n=8*ops[0].size; s.cf=(r(ops[0],ins)>>(r(ops[1],ins)%n))&1
        elif mn=='xchg': a=r(ops[0],ins); b=r(ops[1],ins); w(ops[0],ins,b); w(ops[1],ins,a)
        elif mn=='sahf':
            ah=(s.regs['eax']>>8)&255; s.cf=ah&1; s.pf=(ah>>2)&1; s.zf=(ah>>6)&1; s.sf=(ah>>7)&1
        elif mn in('rep movsd','movsd') and not mn.startswith('f') and len(ops)==2 and ops[0].type==3 and mn=='rep movsd':
            n=s.regs['ecx']
            for _ in range(n):
                s.wr(s.regs['edi'],s.rd(s.regs['esi'],4),4)
                s.regs['edi']=(s.regs['edi']+4)&M32; s.regs['esi']=(s.regs['esi']+4)&M32
            s.regs['ecx']=0
        elif mn=='rep stosd':
            for _ in range(s.regs['ecx']):
                s.wr(s.regs['edi'],s.regs['eax'],4); s.regs['edi']=(s.regs['edi']+4)&M32
            s.regs['ecx']=0
        elif mn in('fnstsw','fstsw'): s.setreg('ax',s.fsw)
        elif mn.startswith('f') or mn=='fwait': s.x87(ins,mn,ops)
        else: raise Halt('unimpl '+mn+' '+ins.op_str+' @'+hex(ins.address))
        return nxt
    def do_call(s,tgt,nxt):
        name=s.stubs.get(tgt)
        if name is None:
            s.push(nxt); return tgt
        s.regs['eax']=name(s) & M32
        return nxt
    def do_import(s,name,nxt,is_jmp):
        f=s.stubs.get(name)
        if f is None: raise Halt('unknown import '+name)
        s.argoff=1 if is_jmp else 0
        s.regs['eax']=f(s)&M32
        s.argoff=0
        return s.pop() if is_jmp else nxt
    argoff=0
    def arg(s,i): return s.rd(s.regs['esp']+4*(i+s.argoff),4)
    def x87(s,ins,mn,ops):
        st=s.st
        def fl(op):
            if op.size==4: return struct.unpack('<f',struct.pack('<I',s.rd(s.ea(op,ins),4)))[0]
            return struct.unpack('<d',struct.pack('<Q',s.rd(s.ea(op,ins),8)))[0]
        def il(op):
            v=s.rd(s.ea(op,ins),op.size); b=8*op.size
            return float(v-(1<<b) if v>>(b-1) else v)
        def sti(op): 
            m=re.match(r'st\(?(\d)\)?',ins.reg_name(op.reg)); return int(m.group(1)) if m else 0
        mn={'fcompi':'fcomip','fucompi':'fucomip'}.get(mn,mn)
        isreg=[o.type==X86_OP_REG for o in ops]
        def arith(k,a,b): return {'add':a+b,'mul':a*b,'sub':a-b,'subr':b-a,'div':(a/b if b else math.inf),'divr':(b/a if a else math.inf)}[k]
        if mn=='fld':
            if isreg[0]: st.append(st[-1-sti(ops[0])])
            else: st.append(fl(ops[0]))
        elif mn=='fild': st.append(il(ops[0]))
        elif mn=='fldz': st.append(0.0)
        elif mn=='fld1': st.append(1.0)
        elif mn in('fstp','fst'):
            if isreg[0]:
                st[-1-sti(ops[0])]=st[-1]
            else:
                v=st[-1]
                if ops[0].size==4: s.wr(s.ea(ops[0],ins),struct.unpack('<I',struct.pack('<f',v))[0],4)
                else: s.wr(s.ea(ops[0],ins),struct.unpack('<Q',struct.pack('<d',v))[0],8)
            if mn=='fstp': st.pop()
        elif mn in('fistp','fist'):
            _x=st[-1]; _n=8*ops[0].size
            v=(1<<(_n-1)) if (_x!=_x or abs(_x)>=2.0**(_n-1)) else int(math.trunc(_x))   # x87 integer indefinite
            s.wr(s.ea(ops[0],ins),v&((1<<_n)-1),ops[0].size)
            if mn=='fistp': st.pop()
        elif mn in('fchs',): st[-1]=-st[-1]
        elif mn=='fabs': st[-1]=abs(st[-1])
        elif mn=='fxch':
            i=sti(ops[-1]) if ops else 1; st[-1],st[-1-i]=st[-1-i],st[-1]
        elif mn in('fldcw','fnstcw','fstcw','fwait','fnclex','wait'): pass
        elif mn.startswith('fcmov'):
            c=mn[5:]; t={'b':s.cf,'e':s.zf,'be':s.cf or s.zf,'u':s.pf,'nb':not s.cf,'ne':not s.zf,'nbe':not(s.cf or s.zf),'nu':not s.pf}[c]
            if t: st[-1-sti(ops[0])]=st[-1-sti(ops[1])]
        elif mn in('fcom','fcomp','fucom','fucomp','fucompp','fcompp','fcomi','fcomip','fucomi','fucomip','ftst'):
            if mn=='ftst': a=st[-1]; b=0.0
            elif mn.endswith('pp'): a=st[-1]; b=st[-2]
            elif isreg[0] and len(ops)>=1 and not (mn in('fcom','fcomp','fucom','fucomp') and False):
                if len(ops)==2: a=st[-1]; b=st[-1-sti(ops[1])]
                else: a=st[-1]; b=st[-1-sti(ops[0])]
            else: a=st[-1]; b=fl(ops[0])
            if mn.startswith('fcomi') or mn.startswith('fucomi'):
                un=math.isnan(a) or math.isnan(b); s.zf=int(un or a==b); s.pf=int(un); s.cf=int(un or a<b); s.of=s.sf=0
            else:
                un=math.isnan(a) or math.isnan(b); s.fsw=(0x4500 if un else (0x100 if a<b else (0x4000 if a==b else 0)))
            if mn.endswith('p') or mn.endswith('pp'): st.pop()
            if mn.endswith('pp'): st.pop()
        else:
            m=re.match(r'f(i?)(add|mul|sub|subr|div|divr)(p?)$',mn)
            if not m: raise Halt('x87 '+mn+' '+ins.op_str)
            isint,k,pop=m.groups()
            if not isreg[0] and not (len(ops)>1 and isreg[0]):
                b=il(ops[0]) if isint else fl(ops[0]); st[-1]=arith(k,st[-1],b)
            else:
                d=sti(ops[0]); b=st[-1-sti(ops[1])] if len(ops)>1 else st[-1]
                if len(ops)==1 and not pop: dst=0; a=st[-1]; b=st[-1-d]
                elif len(ops)==1: dst=d; a=st[-1-d]; b=st[-1]
                else: dst=d; a=st[-1-d]
                st[-1-dst]=arith(k,a,b)
                if pop: st.pop()
