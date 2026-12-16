"""Block coverage of an original function in the emulator tests (no change to emu.py: it wraps Emu.step).
usage: import cov; cov.start(0x4413d5,0x1c1c,extra_leaders=[...]) before the runs; cov.report() after."""
import capstone, pefile, sys
from capstone.x86 import *
import emu as _emu
_S={}
def start(addr,size,extra_leaders=()):
    _S.update(addr=addr,size=size,hit=set(),extra=set(extra_leaders))
    orig=_emu.Emu.step
    def step(s,ins,mn,ops,nxt):
        if addr<=ins.address<addr+size: _S['hit'].add(ins.address)
        return orig(s,ins,mn,ops,nxt)
    _emu.Emu.step=step
def report(show=40):
    a=_S['addr']; n=_S['size']
    pe=pefile.PE(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','..','work','game','original.exe')); base=pe.OPTIONAL_HEADER.ImageBase
    code=pe.get_data(a-base,n)
    md=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32); md.detail=True
    ins=[]
    off=0
    while off<n:
        got=False
        for i in md.disasm(code[off:],a+off):
            ins.append(i); off=i.address+i.size-a; got=True
            if i.mnemonic=='int3' or off>=n: break
        if not got: break
        if off<n and ins and ins[-1].mnemonic!='int3': break
    addrs=[i.address for i in ins]
    lead={a}|set(_S['extra'])
    for k,i in enumerate(ins):
        if i.mnemonic.startswith('j') or i.mnemonic=='loop':
            if i.operands and i.operands[0].type==X86_OP_IMM and a<=i.operands[0].imm<a+n: lead.add(i.operands[0].imm)
            if k+1<len(ins): lead.add(ins[k+1].address)
        if i.mnemonic in('ret',) and k+1<len(ins): lead.add(ins[k+1].address)
    # blocks: from leader to next leader; code after the last ret that is data (jump tables) is ignored
    code_end=max(i.address for i in ins if i.mnemonic=='ret')+1
    ls=sorted(l for l in lead if l<code_end and l in set(addrs))
    blocks=[]
    for k,l in enumerate(ls):
        e=ls[k+1] if k+1<len(ls) else code_end
        blocks.append((l,e))
    hit=_S['hit']
    miss=[(l,e) for l,e in blocks if not any(l<=h<e for h in hit)]
    print('coverage: %d of %d blocks executed (%d of %d instructions)'%(len(blocks)-len(miss),len(blocks),len(hit),len([i for i in ins if i.address<code_end])))
    for l,e in miss[:show]:
        first=[i for i in ins if i.address==l][0]
        print('  never reached: %#x-%#x  (%s %s)'%(l,e,first.mnemonic,first.op_str))
    if len(miss)>show: print('  ... %d more'%(len(miss)-show))
    return miss
