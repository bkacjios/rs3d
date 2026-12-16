#!/bin/bash
# specs for the direct helper test (t_shuttle_h): every helper stays original code, nothing is patched in.
# The specs come from the helpers only; the thunks (link symbols) also cover the handler that the C file contains.
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4a9295 0x4a955e 0x4a971f 0x4a990e 0x4a9a7a 0x4a9ad7 0x4a9b34 0x4a9bb7 0x4a9bef 0x4a9c27 0x4a9d3f 0x4aa13e \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol)' \
  --kinds Speech_Stub=i:v --kinds msg_SendToList=hhQ:i --kinds AiSys_Create=pipFp:i --kinds Sfx_FreeGlows=pp:v --kinds Ai_SetupGun=pffffFifff --kinds Ai_FireWeapon=pipCiff:i --kinds AiMove_GunAimSpeed=ppip:i > specs_shuttle_h.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_shuttle_h.inc
python3 gen_stubs.py 0x4a7a20 0x4a9295 0x4a955e 0x4a971f 0x4a990e 0x4a9a7a 0x4a9ad7 0x4a9b34 0x4a9bb7 0x4a9bef 0x4a9c27 0x4a9d3f 0x4aa13e \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol)' --thunks thunks_shuttle_h.inc > /dev/null 2>&1
grep -v 'Shuttle_' thunks_shuttle_h.inc > thunks_shuttle_h.tmp && mv thunks_shuttle_h.tmp thunks_shuttle_h.inc
