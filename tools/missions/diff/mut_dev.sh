#!/bin/bash
# Mutation batch for the Devastator helpers / handlers (round 11): mut_dev.sh [runs]. One line per mutation; see mut.sh.
cd "$(dirname "$0")"
R=${1:-3000}
m() { echo "[$1] $3  ==>  $4"; HSEL=$1 ./mut.sh t_dev_h Objects/WorldDevastator.c "$2" "$3" "$4" $R 2>&1 | tail -n +2 | head -2 | sed 's/^/    /'; }
m UpdateVacuumPull 'Devastator_UpdateVacuumPull(void' 'dot > VarAt(f32, vars, 0xdc)' 'dot >= VarAt(f32, vars, 0xdc)'
m UpdateVacuumPull 'Devastator_UpdateVacuumPull(void' '!(dist >= VarAt(f32, vars, 0xe0))' 'dist < VarAt(f32, vars, 0xe0) - 0.001f'
m UpdateTilt 'Devastator_UpdateTilt(void' '!(cosAngle >= 0.9996f)' '!(cosAngle >= 0.9990f)'
m UpdateTilt 'Devastator_UpdateTilt(void' '> 1e-05f' '> 1e-03f'
m UpdateTilt 'Devastator_UpdateTilt(void' '!(3.0f * dt >= angle)' '!(2.0f * dt >= angle)'
m UpdateTilt 'Devastator_UpdateTilt(void' 'if (!(VarAt(f32, vars, 0x44) >= VarAt(f32, vars, 0x48)))' 'if (VarAt(f32, vars, 0x44) > VarAt(f32, vars, 0x48))'
m UpdateDebrisFall 'Devastator_UpdateDebrisFall(void' 'if (!(ground > VarAt(f32, vars, 4)))' 'if (ground < VarAt(f32, vars, 4))'
m UpdateDebrisFall 'Devastator_UpdateDebrisFall(void' 'i < VarAt(s16, vars, 0x1b4)' 'i < VarAt(s16, vars, 0x1b4) - 1'
m UpdateDebrisFall 'Devastator_UpdateDebrisFall(void' '0x1b6 + i * 2) != 0xffff' '0x1b6 + i * 2) != 0'
m SpawnEffects_C 'Devastator_SpawnEffects_C(void' 'name[4] == '"'"'3'"'"' ||' 'name[4] == '"'"'2'"'"' ||'
m SpawnEffects_C 'Devastator_SpawnEffects_C(void' 'VarAt(f32, vars, 0x2b8) > 0.0f' 'VarAt(f32, vars, 0x2b8) >= 0.0f'
m SpawnEffects_A 'Devastator_SpawnEffects_A(void' 'i < 3; i++' 'i < 2; i++'
m SpawnEffects_A 'Devastator_SpawnEffects_A(void' 'i = 1; i < 4' 'i = 0; i < 4'
m OnAiReset_B 'Devastator_OnAiReset_B(' 'VarAt(s16, vars, 0xa4) != 4' 'VarAt(s16, vars, 0xa4) != 3'
m OnAiReset_B 'Devastator_OnAiReset_B(' 'coneB > 50.0f' 'coneB > 60.0f'
m OnAiReset_B 'Devastator_OnAiReset_B(' 'rateA > 70.0f' 'rateA >= 70.0f'
m OnAiReset_B 'Devastator_OnAiReset_B(' 'case 1: cb = (void*)Devastator_AimGun_D' 'case 1: cb = (void*)Devastator_AimGun_C'
m AimGun_A 'Devastator_AimGun_A(' '== 1 &&' '!= 0 &&'
m AimGun_C 'Devastator_AimGun_C(' 'which != 2' 'which != 1'
m AimGun_D 'Devastator_AimGun_D(' 'which == 0' 'which == 1'
m AimGun_E 'Devastator_AimGun_E(' '< *(s32*)(a + 0xc4)' '<= *(s32*)(a + 0xc4)'
m AimGun_E 'Devastator_AimGun_E(' '* 0.25f >= target[1]' '* 0.25f > target[1]'
m AimGun_E 'Devastator_AimGun_E(' 'idx < 2 ?' 'idx < 1 ?'
m AimGun_E 'Devastator_AimGun_E(' 'if (*(s32*)(a + 0xac) != 0)' 'if (*(s32*)(a + 0xac) == 0)'
m UpdateMove 'Devastator_UpdateMove(void' '!(angle > 0.001f)' '!(angle > 0.01f)'
m UpdateMove 'Devastator_UpdateMove(void' 'VarAt(volatile f32, vars, 0x8c) > DevKind(vars)->yawHi' 'VarAt(volatile f32, vars, 0x8c) >= DevKind(vars)->yawHi'
m UpdateMove 'Devastator_UpdateMove(void' 'VarAt(volatile f32, vars, 0x90) > DevKind(vars)->pitchHi' 'VarAt(volatile f32, vars, 0x90) > DevKind(vars)->pitchLo'
m UpdateState 'Devastator_UpdateState(void' 'if (mask & 5) {' 'if (mask & 4) {'
m UpdateState 'Devastator_UpdateState(void' 'if ((VarAt(u8, vars, 0xd8) & 2) == 0)' 'if ((VarAt(u8, vars, 0xd8) & 2) != 0)'
m UpdateState 'Devastator_UpdateState(void' 'if (VarAt(u8, vars, 0xd9) != 0)' 'if (VarAt(u8, vars, 0xd9) == 0)'
m UpdateState 'Devastator_UpdateState(void' 'VarAt(volatile f32, vars, 0x6c) >= 1.0f' 'VarAt(volatile f32, vars, 0x6c) > 1.0f'
m UpdateState 'Devastator_UpdateState(void' 'Frame_Orthonormalize((ObjFrame*)vars);' ';'
m DebrisHandler 'Devastator_DebrisHandler(GameObj* obj, s16 msg, void* data)
{' '*(f32*)(particle + 0x1c) > 0.0f ||' '*(f32*)(particle + 0x1c) > 0.5f ||'
m DebrisHandler 'Devastator_DebrisHandler(GameObj* obj, s16 msg, void* data)
{' 'if (scale > 0.0f || scale < 0.0f)' 'if (scale > 0.0f)'
m VortexHandler 'Devastator_VortexHandler(GameObj* obj, s16 msg, void* data)
{' 'if (!(VarAt(volatile f32, vars, 0x3c) > 0.0f)) {
                if (!g_AudioDataStatic)' 'if (!(VarAt(volatile f32, vars, 0x3c) > 0.1f)) {
                if (!g_AudioDataStatic)'
m VortexHandler 'Devastator_VortexHandler(GameObj* obj, s16 msg, void* data)
{' 'if (VarAt(u8, vars, 0x98) == 1)' 'if (VarAt(u8, vars, 0x98) != 0)'
m VortexHandler 'Devastator_VortexHandler(GameObj* obj, s16 msg, void* data)
{' '== 0x10)' '>= 0x10)'
m VortexHandler 'Devastator_VortexHandler(GameObj* obj, s16 msg, void* data)
{' 'if (*(u32*)(hit + 8) != 0)' 'if (*(u32*)(hit + 8) == 0)'
m ShieldGenHandler 'Devastator_ShieldGenHandler(GameObj* obj, s16 msg, void* data)
{' 'Ai_GetHealth(VarAt(AiRec*, vars, 0x34)) < 0' 'Ai_GetHealth(VarAt(AiRec*, vars, 0x34)) <= 0'
m ShieldGenHandler 'Devastator_ShieldGenHandler(GameObj* obj, s16 msg, void* data)
{' '!(Ai_SubHealth(VarAt(AiRec*, vars, 0x34), *(u16*)(hit + 6)) > 0)' '!(Ai_SubHealth(VarAt(AiRec*, vars, 0x34), *(u16*)(hit + 6)) >= 0)'
m ShieldGenHandler 'Devastator_ShieldGenHandler(GameObj* obj, s16 msg, void* data)
{' 'VarAt(s16, vars, 0x7c) != 1' 'VarAt(s16, vars, 0x7c) == 0'
m ShieldGenHandler 'Devastator_ShieldGenHandler(GameObj* obj, s16 msg, void* data)
{' 'crt_rand() % 3 + 7' 'crt_rand() % 3 + 6'
m ShieldGenHandler 'Devastator_ShieldGenHandler(GameObj* obj, s16 msg, void* data)
{' 'if (VarAt(u8, vars, 0xc4) != 0)' 'if (VarAt(u8, vars, 0xc4) == 1)'
m ShieldGenHandler 'Devastator_ShieldGenHandler(GameObj* obj, s16 msg, void* data)
{' '*(u16*)(hit + 4) == 7' '*(u16*)(hit + 4) == 6'
