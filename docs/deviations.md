# Deviations from the original

Classes: A = code left out or restructured although it can be written; B = safer behaviour than the original;
C = the original uses uninitialised stack or register content; D = deliberate fix asked for by the owner.
Flag column: `-` = the original is the only behaviour now; `RE_FIXES` = default build is the original, `-DRE_FIXES=ON`
builds our safer variant; `RE_GOG` = the same for the two GOG/Steam patches (README, "Build options"). `RE_V10` is not a
deviation but another version of the original: `docs/versions.md`.

## Restored to the original behaviour

| file | function (address) | what | class | flag |
|---|---|---|---|---|
| src/Libs/insane/source/timer/timer.c | Timer_DispatchDeferred (553101) | real setjmp(g_timerJmpBuf) / longjmp, longjmp into the never-saved g_timerJmpBuf2; mingw `setjmp` is msvcrt `_setjmp3(buf,0)`, as the original | A | RE_FIXES = simple version without jumps |
| src/main/object.c | Model_LoadPackage (46fa6c) | dead "compile" path (local always 0) written out | A | - |
| src/world/world_water.c | World_InitTexAnims (4d99bc) | one function, dead body behind `goto` | A | - |
| src/main/camera_util.c | Camera_UpdateOrbit (45eea3) | target copy, target point transform (call kept) | A | - |
| src/gsys/gsys_memory.c | gsys_GetMemoryModel (584570), gsys_Nop (587660) | now hooked (padding follows) | A | - |
| src/Fett/source/O_scroll.c O_graphic.c O_radio.c O_text.c O_map.c fett_draw.c | Draw slots Scroll/Graphic/Radio/Text/NavMap/Field/Anim | clip rectangle only computed with a clip; stays uninitialised without (the only caller, FettObject_DrawOne, passes a dirty rectangle, never NULL) | B | - |
| src/Fett/source/fett_dialogs.c | FettGui_SetLocationDialog (508c74) | works on the last tested object when none is selected (uninitialised pointer for an empty list) | B | RE_FIXES = returns for no object |
| src/Fett/source/O_map.c | FettMapNode_Refresh (4f6251) | `other` unset for an empty list (cannot happen, obj is in the list) | C | RE_FIXES = NULL check |
| src/frontend/title.c | Intro_Run (45b1f2) | `obj` never assigned, used when switch 0x704253 is on | C | RE_FIXES = skipped while NULL |
| src/Libs/insane/source/clami/Code.c | Script_Compile (510534) | `result` unset when no thread slot | C | RE_FIXES = 0 |
| | Script_CallFunction (510367) | uses thread -1 when CreateThread fails | B | RE_FIXES = return 0 |
| | Script_ReadCode (50e0b5) | word buffer uninitialised for a blank first line | C | RE_FIXES = empty |
| src/Libs/insane/source/clami/Symbol.c | Symtab_GetValue (512a8a) | uninitialised return for proc/data/bad types | C | RE_FIXES = 0 |
| src/Libs/insane/source/clami/Exec.c | Clami_EvalOperator (51927d) | result of operators without a case uninitialised | C | RE_FIXES = 0 |
| src/frontend/cheats.c | Cheat_FindCode (4294eb), Cheat_Apply (4291e0) | the checksum of the car's passcode is that of `KOELSCH___`, which the passcode box cannot give: it fills up with `-` | B | RE_FIXES = the checksum of `KOELSCH---` |
| src/Objects/Destroyable.c | Destroyable_Handler (49b430) | dead `0 &&` cap of 12 pieces on levels 3,6,9,0xd | A | - |
| src/Objects/ATAT.c | Atat_SpawnEffects_A (48fdc1) | dead level switch behind `if (1)` | A | - |
| src/Objects/ATPT.c | Atpt_Handler (4906cf) | same dead level switch | A | - |
| src/main/score.c | Hud_Handler (47a6b5) | `if (1)` with dead else (r_logo) | A | - |
| src/Libs/insane/source/FILE/stdfile.c | StdFile_Length (51d40b) | stray 4th argument to the end seek | A | - |
| src/dx_glue/d3d.c | d3d_LockFrameBuffer (57c3b0) | pointer moved down by borderTop rows while the shell draws 480 rows: writes up to 70 rows past the surface when the shell restarts on the level select (heap damage, crash after a won mission) | A | RE_FIXES or RE_GOG = no offset (the GOG/Steam patch) |
| src/pc/cd_verify.c | CD_VerifyDisc (4ec466) | asks for the original CD when the registry turns the check on | A | RE_GOG = check skipped (the GOG/Steam patch) |
| | CD_VerifyDisc (4ec466) | `path[80]` is too small for a long "Source Dir" plus `Rogue\Data\` (GOG's default folder needs 82 bytes): the end overwrites the caller's saved registers | B | RE_FIXES = 128 bytes |
| src/pc/lec_modules.c | KbdMod_TranslateKey (4e8edb) | high byte of the ToAscii result uninitialised: typed characters can be lost | C | RE_FIXES = 0 |
| src/main/main.c | ParseCommandLine_GetAppDescriptor (46bd9f) | SoundCard buffer not cleared before the registry read | C | RE_FIXES = cleared |
| src/pc/game_settings.c | Game_GetSetting (4dca88) category 9/2 | `ok` unset for some entries: the original reads a saved frame pointer byte there, in practice not 0 | C | 1 in both builds; same result as the original for its only caller (tests/frontend_emu/t_reset.py) |
| src/craft/xwing.c | Secondary_Fire type 9 (HomingMsg), Hud_ReticlePoints | message tail / `eye` unset | C | RE_FIXES = zero / NULL |
| src/frontend/select_level.c select_craft.c cutscene.c, src/craft/craft_fx.c | Bridge_LoadCraftIcons, Hangar_LoadShadows, Cutscene_UpdateMissiles, Glow_LoadTexture | HalMaterial / CsMissile locals with only a few fields set (the HalMaterial callee, reset 1, overwrites flags, scales and unk_0c/unk_10; the rest is copied and name goes through a strlen <= 16 assert, so the default build sets only `name[0] = 0` where the original leaves it unset; CsMissile state 4 never reads the unset fields) | C | RE_FIXES = zeroed |

| src/frontend/title.c | ControlDiagram_Create (453d67), SetLabels (4542ea), Draw (454746) | dead bodies behind the early jump written out after `goto`; the loop start values, the record allocation (Create) and the two alpha bytes (Draw) were dropped by MSVC and stay unset | A | - |
| src/Libs/insane/source/FILE/directory.c, src/Libs/zlib/gzio_file.c, src/Libs/insane/source/image/readjpeg.c | 520df7..5210a1, 521148..52118e, 5211d0, 536d90..537455 | missed functions now hooked; no behaviour difference known (sprintf, strlen... run as our CRT, libjpeg/gzio stay in the EXE except with RE_STANDALONE) | - | - |
| src/Objects/StormTrooper.c | Trooper_UpdateFollowLeader (4abe94), Trooper_Handler (4aaaa0) | dead else branches behind `if (1)` (UpdateFollowGun call; timed once-per-second update through +0x68) | A | - |
| src/main/sfx_obj.c | Sfx_Init (482082) | dead level switch for the glow cache size behind `if (1)` | A | - |
| src/Objects/ATST.c | Atst_Handler (492bc0) | hit on the wreck: size `state == 2 ? 0.15 : 0.4` and the dead smoke-puff branch (Sfx_BacktrackPos) | A | - |
| src/Fett/source/fett_input.c | FettObject_HandleInput (4ede73) | dead `drag` local (-1) and the second ResizeDrag it guards | A | - |

## Unset values checked for reachability (default build leaves them unset, RE_FIXES gives a value)

| value | where | reachable? | evidence |
|---|---|---|---|
| `eye` | xwing.c Hud_ReticlePoints | only if viewport 0 is inactive while the cockpit camera (mode 3) is drawn: not in play | an unset pointer would be dereferenced next, the original crashes too |
| `obj` | title.c Intro_Run | only with byte 0x704253 (GameInfo.unk_33) set; the original dereferences stack garbage there | crashes in the original too |
| `sel` | fett_dialogs.c SetLocationDialog | empty Fett object list (editor tool) | crashes in the original too |
| `other` | O_map.c FettMapNode_Refresh | no: obj itself is in the list it scans | by construction |
| `P` (O_map.c:631) | NavMap_Draw | no: compiler false positive, P[n-1] is written before it is read | by construction |
| `result` | Code.c Script_Compile | only when the thread table is full | t_script, 228 runs, 0 failed |
| `r` | Exec.c Clami_EvalOperator | only for operator ids the parser never produces | t_script |
| `value` | Symbol.c Symtab_GetValue (442) | only for variable types above 13 (the original also jumps through its table there) | listing |
| `value` | Symbol.c Clami_StepExpression (1469) | when n->skip != 0 (skipped code); the stored operand is never used while skipping | t_script pokes every stale word (31804 verified in the earlier run) |
| `nearest` | towcable.c TowCable_CheckWrap | only if all four legs are 1000 or more away; then `best > radius` returns before it is used | by construction |
| HomingMsg tail | xwing.c Secondary_Fire type 9 | the receiver (Missile_Modify, kind 0 on projectile type 0xe) reads only `kind` | read in wpn_missile.c |
| `card` | main.c SoundCard | registry value missing: original compares garbage with "FALSE" | never equal in practice |
| `ok` | game_settings.c | fixed by the coordinator (2087ad0), proven with t_reset.py |  |

Not changed, no deviation: Glow_Free (4153ae) already frees both engRest words as the original does; Shell_CopyDisplayConfig
(4da1db) is hooked in src/pc/pc_shell_fett.c (the by-value struct is an ordinary cdecl parameter); Tally_Run already keeps
the dead spin-direction else branch.

## D: deliberate fix

src/main/camera.c (Camera speed controller and look-back blend): the frame-rate fix is the default; `-DRE_ORIGINAL_CAMERA`
(CMAKE_C_FLAGS) selects the complete original in both places (lines ~51 and ~268, `#ifdef RE_ORIGINAL_CAMERA`). Not part of RE_FIXES.

## RE_ENHANCEMENTS: things the original never did

ON by default in the standalone EXE, OFF in the hook DLL.

| what | original | RE_ENHANCEMENTS |
|---|---|---|
| menu resolution (src/dx_glue/menu_scale.c) | all menus run in 640x480, the chosen resolution is for missions | the Direct3D backend scales the 640x480 menus to the chosen resolution; 3D scenes are drawn at full resolution, the 2D shell is stretched. A change in the options applies at once. Not with Glide |
| resolutions (src/pc/pc_profile.c) | 640x480, 800x600, 1024x768, 1280x1024 | the sizes the system reports for the monitor. The passcode `USEDAFORCE` adds 320x200, 320x240, 512x384 and 640x400 at the next visit of the video page; the original looks at it only when the game starts and needs a driver that has them. They are for missions, the menus stay at 640x480 |
| wide screens (src/hal/hal_init.c, hal_view.c, src/world) | the 4:3 picture is stretched | missions show more to the sides and the HUD keeps its shape in the 4:3 part in the middle; menus are 4:3 with black bars (stretched with `RE_WINDOWED=0`) |
| pause menu on wide screens (src/main/score.c, Hud_Draw) | the dark backdrop covers a 4:3 view: the sides of a wide one stay bright | it is widened with the view |
| mission select and hangar on wide screens (src/dx_glue/menu_scale.c, menuScale_Wide) | 4:3 | show more to the sides, as missions do; the black bars above and below stay |
| pause menu (src/main/score.c, Hud_Draw), subtitles (src/main/Subtitles.c) | the text has the same size in pixels at every resolution, so it shrinks as the resolution grows | above 480 lines the text is scaled with the screen, like the rest of the HUD |
| craft icons of the level select (src/frontend/select_level.c) | the Naboo Starfighter is never shown, though the hangar has it | it is shown where it can be used, with an icon of its own (`naboo_blueprint.h`) |
| when the resolution applies (src/pc/pc_shell_fett.c) | after leaving the video page; after the login when the game starts | as soon as it is picked; from the start, taken from the last pilot's file |
| sound delay (src/musyx/ds.c) | 340 ms, 680 ms on NT, where the mixer thread also never sleeps | 100 ms, mixed every 10 ms; after a stall it catches up in place of repeating old sound |
| losing the focus (src/dx_glue/windowed.c, src/gsys/gsys_input_di.c, src/musyx/ds.c) | the game and the sound pause | the game goes on, input reads as idle. It also does (keyboard and controllers too) while the mouse is outside the window, except in a mission, which captures it, and (Linux) borderless over the only screen |
| display (src/dx_glue/windowed.c) | exclusive full screen | borderless full screen or a window, switched with Alt+Enter or F11 (which can no longer be a key of the game). Alt+F4 closes the game (the original takes it for a game key). `RE_WINDOWED=1` starts in a window, `RE_WINDOWED=0` is the original mode (which still pauses). With `RE_MODERN_RENDERER` the video page has the choice, which is saved, and a third one, full screen: the monitor is set to the chosen resolution while the game has the focus, and the game is minimized without it. With Direct3D 11 and 12 this is exclusive full screen (`third_party/patches/bgfx-exclusive.patch`), with OpenGL and Vulkan a window over a monitor whose resolution is changed. With Direct3D 6 there is no third one. The window can be resized and maximized, and keeps its size whatever the resolution; with `RE_MODERN_RENDERER` the size is saved and the game is drawn in it, so that the chosen resolution is for the two full screens only |
| mouse (src/dx_glue/windowed.c, src/pc/lec_mouse_joy.c) | always captured; the menus' cursor adds up the movements | captured only in a mission that is not paused; the menus' cursor follows the system cursor. Not with `RE_WINDOWED=0` |
| window icon (src/gsys/gsys_boot.c, src/linux/window.c) | the system's standard icon | the EXE's own icon |
| bobbing of craft on a path, such as wingmen (src/ai/ai_movement.c, AiMove_PathSpline) | a fixed step per frame: faster at higher frame rates | the speed it has at 30 frames per second |
| other steps per frame (src/main/frame_step.h): throttle of the player's craft, jolt from a hit, smallest turn (0.1 degrees), altitude limits and following of the ground, fall and slide of the player's shot-down craft, cockpit sway (src/craft); laser bolts past their lifetime, missile speed and fall, growth of the hit flash (src/weapons); shot-down wingmen, probe droid spin, World Devastator vortex, removal of objects after 20 frames out of sight (src/Objects, src/world/l3d.c); shadow fades (src/main/shadows.c) | a fixed step per frame: faster at higher frame rates | the speed they have at 30 frames per second. Demos keep the original's steps |
| speed of the demos (src/main/GameLoop.c, windowed_WaitFrame) | a recorded step per frame: faster at higher frame rates | a frame takes at least its recorded time |
| joysticks on Windows with `RE_SDL` (src/gsys/gsys_input_di.c, gsys_InitJoysticks; src/sdl/input.c) | DirectInput's, which misses what is XInput only, such as the pads of Steam Input | SDL's, as on Linux; the keyboard and the mouse stay with DirectInput. No force feedback |
| default controls of a pad (src/pc/pad.c, src/sdl/input.c) | those of a flight stick, with pause on no button | a layout of their own for pads that look like an Xbox pad to DirectInput, as every pad SDL knows does with `RE_SDL` (table in README.md). With SDL each trigger pulled half way is also a button (11, 12), for the snowspeeder's air brakes. Other joysticks keep the original's. A pilot whose joystick controls are still the original's defaults, an earlier pad layout, or empty, gets them at the login; changed ones stay |
| pad in the menus (src/frontend/queue.c, src/Fett/source/fett_main.c, fett_editor.c, src/main/score.c) | stick only, up moves down in the 3D menus; no Start button | also the D-pad, up is up, and Start selects, or leaves the pause menu. A button of the pad, as a move of the stick, makes the 2D menus take the pad: A works at once. In the pause menu the D-pad also goes left and right (yes or no, volumes). Only for the same pads |
| quick taps in the 2D menus (src/Libs/insane/source/clami/Code.c, Script_EditInclude: rogue\scripts\kev_butn.s as it is included) | after a move of the stick or D-pad the next one waits 350 ms, even when it was let go in between: quick taps are lost | letting go ends the wait; holding still repeats every 350 ms |
| first move on a settings page (the same) | the cursor starts on the page's own tab, which is not in its list of buttons; the page's start graph, meant for that first move, is used only while nothing at all is hilited: the first move of the stick, D-pad or arrow keys goes from the list's first button (from AUDIO, right went to VIDEO) | until a button of the list has been hilited, the start graph gives the move (from AUDIO, right goes to KEYBOARD) |
| joystick page with a pad (src/pc/option_pages.c, EditJoystickPage) | "BUTTON 3", "X AXIS", "HAT UP" | the pad's own names, in capitals like those: A, B, X, Y, LB, RB, BACK, START, L CLICK, R CLICK, LT, RT, D-PAD UP ..., L X AXIS, LT/RT ... Only for the same pads |
| looking around and braking with an axis (src/main/controller.c, Ctrl_IsAxisActive) | a joystick's axis counts as used only to the right, down or as thrust: the camera springs back when looking left or up alone | in both directions |
| closing the window (src/pc/pc_shell_fett.c) | in the menus the process goes on, with music, until it is killed | the shell ends as with its exit button |
| master volume (src/pc/option_pages.c, src/musyx/ds.c) | music, effects and voice volume | also a master volume on the audio page, added to the text of `audio_P.slb` while it is loaded, and in the sound settings of the pause menu (src/main/score.c, Hud_AudioItems). Kept in `HKEY_CURRENT_USER\\Software\\Rogue Squadron RE`, for all pilots. The mixed sound is scaled by its square |

With `RE_MODERN_RENDERER` as well:

| what | original | RE_MODERN_RENDERER |
|---|---|---|
| video page (src/bgfx_glue/modern_options.c) | resolution, brightness, gamma, V-Sync | also renderer (from the next start), display, antialiasing and texture filter (at once), with more room between the boxes. They are added to the text of `video_P.slb` while it is loaded, the file stays as it is. Kept in `HKEY_CURRENT_USER\\Software\\Rogue Squadron RE`, for all pilots |
| edges of see-through textures (src/bgfx_glue/modern_tex.c, HideKey) | smoothing mixes in the colour key, such as a red outline around the people in the hangar | transparent pixels have the colour of their visible neighbours |

## Still different (defined value kept, reason)

| file:line | function | difference | class | reason |
|---|---|---|---|---|
| src/Libs/insane/source/memory/memory.c:273 | Insane_Random (550a30) | seed is 0x550a30 + stack word in the original, 0x550a30 here | C | a stack word cannot be reproduced; hooked (the old "not hooked" comment is stale) |
| memory.c:183 | MemDebug_Realloc | usageWithout uninitialised for p == 0 (crashes next line) | C | unreachable |
| memory.c:362 | Rle_GetByte | b unset for states other than 0..2 | C | cannot happen |
| src/Libs/insane/source/FILE/Bundle.c:282 | Bundle_Open | trace prints uninitialised hash | C | log text only |
| src/Libs/insane/source/ANIMATE/Frame.c:110 | AnimFrame init | returns a non-zero pointer on failure, -1 here | C | callers only test non-zero |
| src/main/score.c:426 | Hud_Handler | hasCockpit unset with ckp_sy but no ckp_kr | C | kept as original (field not written) |
| src/Objects/WorldDevastator.c:551,583,760 | corner points / message words | stack garbage for masks outside 3..12 | C | unreachable; defined zeros |
| src/Fett/source/fett_draw.c:187 | FettAnim_Draw | r unset when the animation ended | C | kept 0: value only compared with 4 and < 0, which a garbage word could trigger; a stack word cannot be reproduced |
| src/frontend/load_save.c:446, src/frontend/select_craft.c:1169, cutscene.c:2247, title.c:1212, craft_fx.c:268, world_pc.c:71, sky.c:218, tile_cache.c:282, controller.c:601, towcable.c:205/343, t16.c:67, cockpit.c:1837/1890/2223, ai.c:745, wpn_missile.c:323, D_bloc16.c:813, lec_modules.c:291, fett_objects.c:409, hal_misc.c:492 | various | unset locals or struct tails, never read or unreachable | C | not changed this round; each is either never read, guarded by an earlier test, or only reachable with corrupt data |
| src/Libs/insane/source/ANIMATE/Pageres.c:235, Text.c:626, dlg_main.c:202, gsys_window.c:128, gsys_arena.c:228, gsys_thread.c:164 | | comments describe the original's behaviour, code reproduces it | - | no deviation |
| src/hal, src/glide_glue, src/dx_glue | hal_QuatSlerp, hal_SphereInView | summation order, comparison precision and arc cosine differed | - | restored (tests/renderer/t_hal.c: 20,000 cases, bit for bit); the other comments there describe original behaviour that the code reproduces |
| d3d_draw.c:525, glide_draw.c:326 | clippers | `t` unset for plane codes that never occur | C | unreachable |
| src/musyx | engine-0 mixer (salFpu_*) and its branches in hw.c | were left out | A | restored; salFpu_Exit (599189, a single `ret` followed by other code) cannot take a hook, our hwdExit calls ours |

## Libraries in the RE_STANDALONE build (src/re/libs.c)

The other builds run the library code in the EXE. Math, qsort/bsearch, zlib, libjpeg and the GIF decoder were compared bit
for bit (tests/insane/t_libs.c). Known differences of the rest:

| what | original (MSVC 5 debug CRT) | RE_STANDALONE |
|---|---|---|
| heap | fills 0xcd/0xdd, 0xfd guard bytes checked on free (message box) | same fills, guard bytes written but not checked |
| printf family | exponents have 3 digits, %n works | C library of the system; the game uses neither |
| math errors | errno and _matherr | errno not set; the game does not read it |
| atoi of more than 32 bits | wraps | saturates |
