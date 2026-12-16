#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4ae850 0x4afca0 0x4afce4 0x4afd28 0x4afd50 0x4afd78 0x4afda0 0x4afdc8 0x4afdf0 0x4afe18 0x4aff2d 0x4b036c 0x4b0520 0x4b0747 0x4b031c 0x4b0344 0x4b071f \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol)' \
  --ours Tie_StartLoopSfx_7,Tie_StartLoopSfx_51,Tie_PlaySfx_21_A,Tie_PlaySfx_73_A,Tie_PlaySfx_21_B,Tie_PlaySfx_73_B,Tie_PlaySfx_2a_A,Tie_PlaySfx_2a_B,Tie_OnAiReset,Tie_AimGun,Tie_UpdateDying,Tie_UpdateGuns,Tie_SpawnEffects,Tie_PlaySfx_b,Tie_PlaySfx_31,Tie_PlaySfx_30 \
  --kinds Speech_Stub=i:v --kinds AiSys_Create=pipFp:i --kinds Shadow_Create=ffh:p --kinds msg_SendToList=hhQ:i --kinds Sfx_FreeGlows=pp:v --thunks thunks_tie.inc > specs_tie.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_tie.inc
