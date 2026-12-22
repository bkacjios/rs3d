# Compares the compiled type of every function definition with every module's declaration (LLVM IR).
import subprocess,re,concurrent.futures as cf,shlex,os,collections
cmds=[l for l in subprocess.check_output(['ninja','-C','build-s30','-t','commands'],text=True).splitlines() if '/src/' in l and l.split()[-1].endswith('.c') and 'third_party/' not in l.split()[-1]]
def split(a):
    o=[];d=0;c=''
    for ch in a:
        if ch in '([{<': d+=1
        if ch in ')]}>': d-=1
        if ch==',' and d==0: o.append(c);c=''
        else: c+=ch
    if c.strip(): o.append(c)
    return o
def ty(s):
    s=s.strip()
    if s=='...': return s
    m=re.search(r'\b(void|float|double|ptr|i\d+)\b|(\[\d+ x [^\]]+\])|(%[\w.]+)',s)
    t=m[0] if m else s
    if 'byval' in s or 'sret' in s: return 'agg'
    return 'i' if t in('ptr','i1','i8','i16','i32') else t
def sig(l):
    m=re.search(r'@"?([\w.$]+)"?\(',l)
    if not m: return
    i=m.end();d=1
    while d and i<len(l): d+=l[i]=='(';d-=l[i]==')';i+=1
    pre=l[:m.start()].split()
    ret=ty(pre[-1]) if not pre[-1].endswith(']') else 'arr'
    return m[1],ret,[ty(x) for x in split(l[m.end():i-1])]
def run(l):
    a=shlex.split(l);src=a[-1];out=[];i=0
    while i<len(a):
        if a[i] in('-o','-MF','-MT'): i+=2;continue
        if a[i] in('-MD','-g'): i+=1;continue
        out.append(a[i]);i+=1
    r=subprocess.run(out+['-S','-emit-llvm','-O0','-w','-o','-'],capture_output=True,text=True,cwd='build-s30')
    D={};C=[];A={}
    for x in r.stdout.split('\n'):
        if x.startswith('define'):
            s=sig(x)
            if s: D[s[0]]=(s[1],s[2],' internal ' in x)
        elif x.startswith('declare'):
            s=sig(x)
            if s: C.append(s)
        elif ' = ' in x and ' alias ' in x:
            m=re.match(r'@"?([\w.]+)"? = .*alias .*@"?([\w.]+)"?',x)
            if m: A[m[1]]=m[2]
    return os.path.relpath(src),D,C,A
with cf.ThreadPoolExecutor(os.cpu_count()) as ex: R=list(ex.map(run,cmds))
defs={}
for s,D,C,A in R:
    for n,(r,p,internal) in D.items():
        if not internal: defs[n]=(s,n,r,p)
    for al,t in A.items():
        if t in D: defs[al]=(s,t,D[t][0],D[t][1])
n=0;by=collections.defaultdict(list)
for s,D,C,A in R:
    for name,r,p in C:
        if name not in defs: continue
        f,t,dr,dp=defs[name]
        w=[]
        if r!=dr and r!='void': w.append(f'ret {dr} read as {r}')
        if '...' not in p and '...' not in dp and p!=dp and not(p==[]and False):
            w.append(f'params {dp} called as {p}')
        if w: by[(f,t,'; '.join(w))].append(s)
for (f,t,w),ss in sorted(by.items(),key=lambda x:-len(x[1])): print(f'{t} [{f}] {w}  <- {len(ss)}: {", ".join(ss[:4])}')
print(len(defs),'definitions,',len(by),'mismatches')
