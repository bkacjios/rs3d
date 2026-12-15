# Front end (frontend, src/frontend/)

The front end is the N64-derived menu layer: hangar, title, level select, tally, credits, intro,
ending, plus the font/layer renderer and the profile (save/high score/settings) store. Everything
is plain cdecl with stack arguments (the original build is unoptimised MSVC with ebp frames);
Ghidra's thiscall/fastcall guesses on these functions are wrong.

## Screen state machine

`Frontend_Run` (0043c230) loops on `g_FrontendState` (00647ce4):

| state | screen |
|---|---|
| 0 | hangar / craft select |
| 1 | shell (level select) |
| 2 | title via `FettMain_FruteLoop(10,10)` |
| 3, 0xc, 0xd | `Title_Run` variants |
| 4 | `Tally_Run` (mission results) |
| 5, 6, 8 | debug menu (`Frontend_DebugMenu`) |
| 7 | scroller |
| 9 | `Credits_Run` |
| 10 | `Intro_Run` |
| 0xb | `Ending_Run` |
| 0xe, 0xf | leave the front end and start a mission |

`Frontend_NextState(result, lastState, index)` (0043d1bd) maps a finished state to the next one,
with cheatFlags bits 0x1000, 0x4000 and 0x8000 redirecting 2->3, 5->8 and 7->9.

Menu input: `Input_PollMenu` builds `g_MenuKeys[4]` (newly pressed) and `g_MenuKeysPrev[4]` (held)
from keyboard, joystick and mouse. Bits: 0x1 space, 0x4000 cancel, 0x8000 confirm, 0x100000 and
0x200000 down/up, 0x400000 right, 0x800000 left. The mouse acts as a d-pad: a movement over 30
counts steps once, then waits 500 ms before repeating. `GameInfo.inputLocked` (0x704246) zeroes it.

## Passcodes and cheats (cheats.c)

A typed 10-character code is hashed with CRC32 (reflected polynomial 0xedb88320, start value
0xfac5fac5, no final xor) and looked up in `g_CheatCodeCrc` (005eb300, 35 entries). The table index
is the bit set in the 64-bit progress word at 0x704248 (`GameInfo.progressFlags` plus the following
word). Rules in `Cheat_Apply`:

- mode 0 sets the bit, mode 1 clears it, other modes only query.
- indices 7..18 are mutually exclusive: enabling one clears the other eleven.
- index 4 always reports "unknown" to the caller (the bit is still set).
- only the indices in the savable list (19, 20, 30, 33, 34) are written to the saved settings.
- return: 0 unknown, 1 now enabled, 2 now disabled.

## Medals (medals.c)

`medal_info` (loaded by `Medal_LoadRequirements`) holds 19 levels x 3 medals x 12 bytes: f32 time
limit, u16 min score, u8 min percent destroyed, u8 min lives, u8 min other. A medal is earned when
`Medal_CheckRequirements` returns 0x1f: bit 0 time within limit, 1 score, 2 percent destroyed
(destroyed * 100 / total, max 100), 3 lives, 4 other. `Medal_Earned` tries gold (3) down to bronze
(1); level 0x10 uses the result byte of the stats instead. Rank (`Medals_ComputeRank`) sums 1/2/4
for bronze/silver/gold over the 19 missions and divides by 4 (max 15). `Medals_UpdateCheatUnlocks`
sets cheatFlags 0x200000/0x400000/0x800000 for every one of missions 1-16 at bronze/silver/gold
and 0x40000/0x80000/0x100000 for missions 17-19.

## Profile store (load_save.c)

In-memory stand-in for the N64 controller pak: 11 save slots of `ProfileProgress` (0x44 bytes at
0x647804, medals packed 2 bits per mission), 10 high score records of 0x1a bytes (0x647af2, ordered
by `HighScores_Rank`: bronze + 2 silver + 4 gold, doubled, plus one for the current pilot), and a
0x414 byte settings block at 0x6477f0. The PC shell persists them through `Game_SetSetting` and
`HighScores_Save`. `Settings_Store`/`Settings_Load` copy between GameInfo and the block.

## Fonts and layers (fonts.c, layer_util.c)

12 `Font` objects (`g_Fonts`, 005ef920), each with up to 20 `FontLayer`s (a layer is one text
string with its own colour, alpha and origin). A `LayerPool` z-orders layers from several fonts;
`Font_AddLayersToPool` registers a font's layers. Text can cross-fade (`FontFade`, front/back layer)
or typewrite with a glow (`FontGlow`). Backdrops are tiled JPEGs decoded by the game's own baseline
JPEG decoder (`JpegDec_*`, not IJG).
