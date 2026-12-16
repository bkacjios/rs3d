#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4aaaa0 0x4abdd2 0x4abf58 0x4abe94 0x4ac3eb 0x4abe16 0x4abcc2 0x4abcea 0x4ac2e3 0x4ac388 0x4abb89 0x4abd12 0x4aaa7e \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc)' \
  --ours Trooper_SelectTarget,Trooper_UpdateMove,Trooper_UpdateFollowLeader,Trooper_SwapModel,Trooper_UpdateFollowGun,Trooper_PlaySfx_4e,Trooper_PlaySfx_c,Trooper_SignedAngleXZ,Trooper_SignedAnglePitch,Trooper_OnAiReset,Trooper_GunCallback \
  --kinds Speech_Stub=i:v --kinds AiSys_Create=pipFp:i --kinds TexAnim_SetSpeed=hf:v --kinds TexAnim_GetFrame=h:i --kinds Shadow_Create=ffi:p --thunks thunks_trooper.inc > specs_trooper.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_trooper.inc
