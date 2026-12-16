#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x49d9a0 0x49efde 0x49f2c8 0x49f2f0 0x49f318 0x49f345 0x49f4a4 0x49f557 0x49f97a 0x49fea5 0x49fed5 0x4a02f4 0x4a0399 0x4a03fc 0x4a0452 0x4a0588 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol)' \
  --ours Turret_OnAiReset,Turret_PlaySfx_26,Turret_PlaySfx_2a,Turret_StopLoopSfx,Turret_AimGun_A,Turret_AimGun_B,Turret_AimGun_C,Turret_AimGun_D,Turret_SelectTarget,Turret_UpdateMove,Turret_SignedAngleXZ,Turret_SignedAnglePitch,Turret_StartLoopSfx_27,Turret_SwapModel,Turret_UpdateTimers \
  --kinds Speech_Stub=i:v --kinds AiSys_Create=pipFp:i --kinds Shadow_Create=ffh:p --kinds Sfx_FreeGlows=pp:v --thunks thunks_turret.inc > specs_turret.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_turret.inc
