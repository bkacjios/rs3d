#!/bin/bash
# round 12 mutations of Devastator_Handler (t_dev_hd). usage: mut_dev12b.sh [runs]
cd "$(dirname "$0")"; R=${1:-3000}; S=Objects/WorldDevastator.c; F='s32 __cdecl Devastator_Handler('
m() { ./mut.sh t_dev_hd $S "$F" "$1" "$2" $R 2>&1 | tail -2; }
m '0.7f, 0, 0x2a' '0.6f, 0, 0x2a'
m '0xf9) | (u8)(1 << which)' '0xf9) | (u8)(2 << which)'
m 'k < 0x28' 'k < 0x27'
m '[2] = ((u32*)scale)[0]' '[2] = ((u32*)scale)[1]'
m '0xd - (*(s32*)(a + 0xb4) != 1)' '0xc - (*(s32*)(a + 0xb4) != 1)'
m '(HalVec3*)(vars + 0x24), 0x78)' '(HalVec3*)(vars + 0x24), 0x79)'
m 'Actor_ApplyFlags(*(s32*)(a + 0xc8)' 'Actor_ApplyFlags(*(s32*)(a + 0xcc)'
m '> 0x14' '> 0x15'
m 'name[1] == '"'_'" 'name[1] == '"'-'"
m 'VarAt(u16, vars, 0x104 + which * 2) = VarAt(u16, vars, 0xfc + which * 2);' 'VarAt(u16, vars, 0x104 + which * 2) = 0xffff;'
