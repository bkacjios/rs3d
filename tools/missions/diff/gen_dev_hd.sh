#!/bin/bash
# specs for the Devastator_Handler test (t_dev_hd): the helpers it calls run as our C in both runs, everything else is stubbed
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4b8fa2 0x4b8b6c 0x4ba75e 0x4bae1b 0x4bac53 0x4bbca5 0x4bad35 0x4bb603 0x4bbb40 0x4ba736 0x4bb82d 0x4bb9dc 0x4bb7e2 0x4bdf56 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp|SfxObj_InitDetachParams)' \
  --ours Devastator_UpdateGroundTargets,Devastator_SplitDebris,Devastator_UpdateState,Devastator_UpdateSpin,Devastator_SpawnEffects_C,Devastator_UpdateVacuumPull,Devastator_UpdateDebrisFall,Devastator_UpdateTilt,Devastator_PlaySfx_23,Devastator_SpawnEffects_A,Devastator_SpawnEffects_B,Devastator_PlaySfx_75_77 \
  --kinds msg_SendToList=hhM:i --kinds AiSys_Create=pipFp:i --kinds SfxObj_Detach=Dps:i --kinds SfxObj_GetWorldMatrix=pp:i --kinds Obj_Create=FXhb:i --kinds Attach_CreateRelative=hY:i --kinds Sfx_SpawnExplosionFlash=iVVUffff:v --kinds TexAnim_Add=sbbfh:i \
  --thunks thunks_dev_hd.inc > specs_dev_hd.inc && echo '{0x0059e470, "crt_sprintf", '"'c'"', 0, 0, "ssi", '"'i'"', '"'O'"', (void*)dev_sprintf}, {0,"Assert",0,0,0,"",0,0,0},' >> specs_dev_hd.inc
cat specs_dev_hd.inc | cut -c1-150
cat thunks_dev_h.inc thunks_dev_hd.inc | grep -v "Devastator_" | sort -u > thunks_dev_hd.tmp && mv thunks_dev_hd.tmp thunks_dev_hd.inc
cat thunks_dev_h.inc thunks_dev_hd.inc thunks_dev_ht.inc 2>/dev/null | sort -u > thunks_dev_hd.tmp && mv thunks_dev_hd.tmp thunks_dev_hd.inc   # (all three tests compile the whole file: union of the callee thunks)
