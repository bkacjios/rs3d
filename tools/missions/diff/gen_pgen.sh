#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4a10e0 0x4a2b81 0x4a2c13 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp|SfxObj_InitDetachParams|_fmod)' \
  --ours PowerGen_OnAiReset,PowerGen_SpawnEffects \
  --kinds msg_SendToList=hhp:i --kinds AiSys_Create=pipFp:i --kinds Sfx_SpawnExplosionFlash=iVVUffff:v --kinds SfxObj_Detach=Dps:i --kinds Sfx_FreeGlows=pp:v --thunks thunks_pgen.inc > specs_pgen.inc && echo '{0x0059e470, "crt_sprintf", '"'c'"', 0, 0, "ssi", '"'i'"', '"'O'"', (void*)pg_sprintf}, {0x0059e3d0, "crt_fmod", '"'c'"', 0, 0, "dd", '"'d'"', '"'O'"', (void*)fmod}, {0,"Assert",0,0,0,"",0,0,0},' >> specs_pgen.inc
