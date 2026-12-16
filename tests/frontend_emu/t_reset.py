"""Settings_ResetDefaults (original) with the original Game_GetSetting against the same with ours, for every combination
of joystick / force feedback / mouse present. Covers the unset local of category 9/2 (see Game_GetSetting)."""
import struct
from eqv import *
TAB=0x7e6000
def side(ours,joy,ff,mouse):
    def get(e): e.log.append(('get',)); return 0
    e=Emu([(EXE,0)]+([(DLL,0)] if ours else []),{})
    g=SYMS['Game_GetSetting'] if ours else 0x4dca88
    e.wr(0x708638,TAB,4,False); e.wr(TAB+0x18,g,4,False); e.wr(TAB+0x1c,0x4dcf42,4,False)
    e.wr(0x704280,mouse,1,False); e.wr(0x704384,joy,1,False); e.wr(0x70438a,ff,1,False)
    for i in range(0x400): e.wb(0x7035e0+i,0xee,False)
    for i in range(0x400): e.wb(0x7f000000-4-i,0xcc,False)
    e.run(0x4da5bb,[],limit=400000)
    return bytes(e.rb(0x7035e0+i) for i in range(0x400))
bad=0
for c in range(8):
    j,f,m=c&1,c>>1&1,c>>2
    a,b=side(0,j,f,m),side(1,j,f,m)
    bad+=a!=b
    print('joystick %d ff %d mouse %d: %s  options %s'%(j,f,m,'same' if a==b else 'DIFFERENT',struct.unpack('<12H',a[0x34c:0x364])))
print('Settings_ResetDefaults differences',bad)
