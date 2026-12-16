#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4906cf 0x491fdd 0x492005 0x492155 0x49217d 0x49280c 0x4928b1 0x4922bb 0x492914 0x49230a 0x4921a5 0x49202d 0x4929a9 0x491e4f 0x4923b1 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol)' \
  --ours Atpt_PlaySfx_21,Atpt_PlaySfx_2a,Atpt_PlaySfx_62,Atpt_PlaySfx_63,Atpt_SignedAngleXZ,Atpt_SignedAnglePitch,Atpt_SelectTarget,Atpt_UpdateTimers,Atpt_UpdateFollowLeader,Atpt_AimGun,Atpt_AdvanceAnim,Atpt_SwitchAnim,Atpt_OnAiReset,Atpt_UpdateMove \
  --kinds Speech_Stub=i:v --kinds AiSys_Create=pipFp:i --kinds Shadow_Create=ffh:p --kinds Sfx_FreeGlows=pp:v --thunks thunks_atpt.inc > specs_atpt.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_atpt.inc
