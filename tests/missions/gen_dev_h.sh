#!/bin/bash
# specs for the direct helper test (t_dev_h): every Devastator helper stays original code, nothing is patched in.
cd "$(dirname "$0")"
H="0x4bae1b 0x4bad35 0x4bbb40 0x4bb603 0x4bb82d 0x4bb9dc 0x4bbca5 0x4ba556 0x4bdf56 0x4be329 0x4be4dc 0x4be68f 0x4be7a7 0x4be8a4 0x4beb1d 0x4bf9a0 0x4bc353 0x4bf9f8 0x4bf142 0x4b8b6c 0x4ba75e $DEV_H"
python3 gen_stubs.py $H \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp)' \
  --kinds msg_SendToList=hhM:i --kinds Ai_SetupGun=piiiiFifff --kinds Ai_FireWeapon=pipViff:i --kinds Particle_CreateEmitter=K:i \
  --kinds AiMove_Lookahead=pYfio:i --kinds Ai_GetTargetFrame=pV:p --kinds Craft_SetKnockback=iV:v --kinds AiSys_Create=pipFp:i --kinds Obj_Create=FXhb:i --kinds Attach_CreateRelative=hY:i | grep -v '"Devastator_' > specs_dev_h.inc && echo '{0x0059e470, "crt_sprintf", '"'c'"', 0, 0, "ssi", '"'i'"', '"'O'"', (void*)dev_sprintf}, {0,"Assert",0,0,0,"",0,0,0},' >> specs_dev_h.inc
python3 gen_stubs.py $H \
  --real '^(hal_|Frame_|crt_fabs|crt_sin|crt_cos|Math_|gsys_malloc|__ftol|_strcmp)' --thunks thunks_dev_h.inc > /dev/null 2>&1
grep -v 'Devastator_' thunks_dev_h.inc > thunks_dev_h.tmp && mv thunks_dev_h.tmp thunks_dev_h.inc
# the existing hooks of the file (UpdateFollowLeader, ...) are compiled in too: their callees need thunks
grep -h 'Ai_TargetInPlayerRange\|AiGroup_\|Ai_TargetInRange' thunks_atat_h.inc >> thunks_dev_h.inc 2>/dev/null
sort -u thunks_dev_h.inc -o thunks_dev_h.inc
echo '__asm__(".weak Shield_FxHandler\nShield_FxHandler: movl $0x4a7327,%eax\n jmp *%eax\n");' >> thunks_dev_h.inc
sort -u thunks_dev_h.inc -o thunks_dev_h.inc
cat thunks_dev_hd.inc >> thunks_dev_h.inc; sort -u thunks_dev_h.inc -o thunks_dev_h.inc   # (Devastator_Handler is compiled in too)
cat thunks_dev_h.inc thunks_dev_hd.inc thunks_dev_ht.inc 2>/dev/null | sort -u > thunks_dev_h.tmp && mv thunks_dev_h.tmp thunks_dev_h.inc   # (all three tests compile the whole file: union of the callee thunks)
