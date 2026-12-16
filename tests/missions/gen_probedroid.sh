#!/bin/bash
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4a2fd0 0x4a4214 0x4a423c 0x4a4264 0x4a428c 0x4a4679 0x4a46a1 0x4a41e3 0x4a42b4 0x4a4394 0x4a44f8 0x4a46d3 0x4a4707 0x4a4886 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc)' \
  --ours ProbeDroid_PlaySfx_2a,ProbeDroid_PlaySfx_24,ProbeDroid_PlaySfx_73,ProbeDroid_PlaySfx_4f,ProbeDroid_PlaySfx_1d,ProbeDroid_SelectTarget,ProbeDroid_StartLoopSfx_1e,ProbeDroid_PlaySfx_1c,ProbeDroid_OnAiReset,ProbeDroid_FollowLeader,ProbeDroid_UpdateGun,ProbeDroid_PickWanderTarget,ProbeDroid_UpdateMove \
  --kinds AiSys_Create=pipFp:i --kinds Sfx_SpawnSmokeEmitter=phffff:i --kinds Sfx_SpawnFireEmitter=phffff:i --kinds RadarDish_UpdateSpin=pf:v --kinds Shadow_Create=ffi:p --kinds Sfx_FreeGlows=pp:v --thunks thunks_probedroid.inc > specs_probedroid.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_probedroid.inc
