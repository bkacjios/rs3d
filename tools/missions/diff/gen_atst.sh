#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x492bc0 0x4944ca 0x4944f2 0x494667 0x49468f 0x494d61 0x494e06 0x4952af 0x494804 0x4952d7 0x494854 0x4946b7 0x494e69 0x49451f 0x49536c 0x494365 0x4948fb 0x494eb3 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol)' \
  --ours Atst_PlaySfx_21_A,Atst_StopLoopSfx,Atst_PlaySfx_5,Atst_PlaySfx_6,Atst_SignedAngleXZ,Atst_SignedAnglePitch,Atst_PlaySfx_21_B,Atst_SelectTarget,Atst_UpdateTimers,Atst_UpdateFollowLeader,Atst_AimGun,Atst_StartLoopSfx_49,Atst_AdvanceAnim,Atst_SwitchAnim,Atst_OnAiReset,Atst_UpdateMove,Atst_SwapModel \
  --kinds Speech_Stub=i:v --kinds AiSys_Create=pipFp:i --kinds Shadow_Create=ffh:p --kinds Sfx_FreeGlows=pp:v --thunks thunks_atst.inc > specs_atst.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_atst.inc
