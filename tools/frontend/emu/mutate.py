#!/usr/bin/env python3
"""Mutation driver for the emulator tests.
usage: python3 mutate.py SRC.c TEST.py MUTATIONS.py [ITERS] [SEED]
MUTATIONS.py defines START (text in SRC after which edits apply) and MUTS = [(description, old, new), ...] (old must occur after START).
For each mutation: write the mutated source, build with tools/check.sh --name frontend, run the test with STOP=1.
caught = the test reported mismatches > 0 (a build error, crash or timeout is reported as such and is NOT counted as caught).
The source is restored at the end (also on error)."""
import sys,os,re,subprocess,shutil
src,test,mutf=sys.argv[1:4]; iters=sys.argv[4] if len(sys.argv)>4 else '300'; seed=sys.argv[5] if len(sys.argv)>5 else '0'
REPO=os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../..'))
g={}; exec(open(mutf).read(),g)
path=os.path.join(REPO,src); orig=open(path).read(); bak=path+'.mutbak'
shutil.copy(path,bak)
res=[]
try:
    for desc,old,new in g['MUTS']:
        i=orig.index(g['START']); j=orig.find(old,i)
        if j<0: res.append((desc,'OLD TEXT NOT FOUND')); continue
        open(path,'w').write(orig[:j]+new+orig[j+len(old):])
        b=subprocess.run(['tools/check.sh','--name','frontend',src],cwd=REPO,capture_output=True,text=True)
        mm=re.search(r'build RE_FIXES=off: (\d+) errors',b.stdout)
        if not mm or int(mm.group(1))>0: res.append((desc,'BUILD ERROR')); continue
        try:
            t=subprocess.run(['python3',test],cwd=REPO+'/tools/frontend/emu',capture_output=True,text=True,timeout=1800,env=dict(os.environ,STOP='1',ITERS=iters,SEED=seed))
        except subprocess.TimeoutExpired: res.append((desc,'TIMEOUT')); continue
        m=re.search(r'mismatches (\d+)',t.stdout)
        if t.returncode not in(0,1) or not m: res.append((desc,'CRASH/NO RESULT: '+(t.stderr or t.stdout)[-200:].replace('\n',' '))); continue
        lm=re.search(r'limit (\d+)',t.stdout)
        if int(m.group(1))==0 and lm and int(lm.group(1))>0: res.append((desc,'LIMIT (step limit hit, not counted as caught)')); continue
        res.append((desc,'CAUGHT' if int(m.group(1))>0 else 'SURVIVED'))
        print(res[-1],flush=True)
finally:
    shutil.copy(bak,path); os.remove(bak)
    subprocess.run(['tools/check.sh','--name','frontend',src],cwd=REPO,capture_output=True)   # rebuild the real source
print('--- summary')
for d,r in res: print('%-9s %s'%(r,d))
print('caught %d of %d'%(sum(1 for d,r in res if r=='CAUGHT'),len(res)))
