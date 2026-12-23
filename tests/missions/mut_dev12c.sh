#!/bin/bash
# round 12 mutations of Devastator_TurretHandler (t_dev_ht). usage: mut_dev12c.sh [runs]
cd "$(dirname "$0")"; R=${1:-3000}; S=Objects/WorldDevastator.c; F='s32 __cdecl Devastator_TurretHandler(GameObj* obj, s16 msg, void* data)
{'
m() { ./mut.sh t_dev_ht $S "$F" "$1" "$2" $R 2>&1 | tail -2; }
m '0.033333335f' '0.03f'
m 'List_Insert(g_ObjListIds[10]' 'List_Insert(g_ObjListIds[11]'
m '0x9c) * DevKind(vars)->unk2c' '0x9c) * DevKind(vars)->yawLo'
m '((f32*)&hullM)[10] = 0.0f;' '((f32*)&hullM)[10] = 1.0f;'
m '(VarAt(f32, vars, 0x88) / 2.0f)) + VarAt(f32, vars, 0);' '(VarAt(f32, vars, 0x88) / 3.0f)) + VarAt(f32, vars, 0);'
m 'case 4:   // yaw node, pitch node, third node pitched with the second' 'case 3:   // yaw node, pitch node, third node pitched with the second'
m 'VarAt(u16, vars, 0xb4) = 3;' 'VarAt(u16, vars, 0xb4) = 4;'
