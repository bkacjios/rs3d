#!/bin/bash
# specs for the direct helper test (t_atat_h): every helper stays original code, nothing is patched in.
cd "$(dirname "$0")"
H="0x48ee89 0x48f043 0x48f06b 0x48f093 0x48f0bb 0x48f0e3 0x48f110 0x48f230 0x48f258 0x48f280 0x48f39b 0x48f41e 0x48f8ec 0x48f991 0x48f9f4 0x48fa3e 0x48fb88 0x48fbb0 0x48fc2b 0x48fca1 0x48fdc1 0x4903d0 0x4903f8"
python3 gen_stubs.py $H \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp)' \
  --kinds msg_SendToList=hhG:i --kinds AiSys_Create=pipFp:i --kinds Ai_SetupGun=pffffFifff --kinds Ai_FireWeapon=pipCiff:i --kinds AiMove_GunAimSpeed=ppip:i --kinds SfxObj_Detach=pps:v --kinds SfxObj_InitDetachParams=p:v | grep -v '"Atat_' > specs_atat_h.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_atat_h.inc
python3 gen_stubs.py 0x48d0b2 $H \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp)' --thunks thunks_atat_h.inc > /dev/null 2>&1
grep -v 'Atat_' thunks_atat_h.inc > thunks_atat_h.tmp && mv thunks_atat_h.tmp thunks_atat_h.inc
