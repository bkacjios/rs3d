#!/bin/bash
# specs for the Devastator_TurretHandler test (t_dev_ht): UpdateTimers / UpdateMove / UpdateFollowLeader (and what they call) run as our C in both runs
cd "$(dirname "$0")"
python3 gen_stubs.py 0x4bc67c 0x4bf088 0x4beb1d 0x4befdb 0x4beed3 0x4bef78 \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp)' \
  --ours Devastator_UpdateTimers,Devastator_UpdateMove,Devastator_UpdateFollowLeader,Devastator_SignedAngleXZ,Devastator_SignedAnglePitch \
  --kinds msg_SendToList=hhM:i --kinds AiSys_Create=pipFp:i \
  --thunks thunks_dev_ht.inc > specs_dev_ht.inc && echo '{0,"Assert",0,0,0,"",0,0,0},' >> specs_dev_ht.inc
cat thunks_dev_h.inc thunks_dev_ht.inc | grep -v "Devastator_" | sort -u > thunks_dev_ht.tmp && mv thunks_dev_ht.tmp thunks_dev_ht.inc
cat thunks_dev_hd.inc >> thunks_dev_ht.inc; sort -u thunks_dev_ht.inc -o thunks_dev_ht.inc   # (the handler is compiled in too)
cat thunks_dev_h.inc thunks_dev_hd.inc thunks_dev_ht.inc 2>/dev/null | sort -u > thunks_dev_ht.tmp && mv thunks_dev_ht.tmp thunks_dev_ht.inc   # (all three tests compile the whole file: union of the callee thunks)
