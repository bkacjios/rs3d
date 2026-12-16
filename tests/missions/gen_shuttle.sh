#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4a7a20 0x4a9295 0x4a955e 0x4a971f 0x4a990e 0x4a9a7a 0x4a9ad7 0x4a9b34 0x4a9bb7 0x4a9bef 0x4a9c27 0x4a9d3f 0x4aa13e \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol)' \
  --ours Shuttle_OnAiReset,Shuttle_AimGun_A,Shuttle_AimGun_B,Shuttle_AimGun_C,Shuttle_PlaySfx_22,Shuttle_PlaySfx_4f,Shuttle_StartLoopSfx_39,Shuttle_PlaySfx_50_A,Shuttle_PlaySfx_50_B,Shuttle_UpdateTimers,Shuttle_SpawnEffects,Shuttle_UpdateDying \
  --kinds Speech_Stub=i:v --kinds msg_SendToList=hhQ:i --kinds AiSys_Create=pipFp:i --kinds Sfx_FreeGlows=pp:v --thunks thunks_shuttle.inc > specs_shuttle.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_shuttle.inc
