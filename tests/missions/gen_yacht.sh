#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4c19d0 0x4c2927 0x4c2afd 0x4c2b25 0x4c2b4d 0x4c2b75 0x4c2b9d 0x4c2bd8 --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc)' \
  --ours Yacht_PlaySfx_23,Yacht_PlaySfx_35,Yacht_PlaySfx_44,Yacht_PlaySfx_4f,Yacht_StartLoopSfx_36,Yacht_UpdateBob \
  --kinds Sfx_FreeGlows=pp:v --kinds Speech_Stub=i:v --kinds AiSys_Create=pipFp:i --thunks thunks_yacht.inc > specs_yacht.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_yacht.inc
