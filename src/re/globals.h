#pragma once
// The original's variables that several files use, in the order of their addresses. Each has its name here only; a variable that
// one file uses is named in that file. A structure's type comes from the header that the using file includes.

typedef uint8_t u8;
typedef int8_t s8;
typedef uint16_t u16;
typedef int16_t s16;
typedef uint32_t u32;
typedef int32_t s32;
typedef float f32;

#define k_percent                RE_GLOBAL(0x005BF2C0, f32)   // 100.0
#define g_mulDiv255Table         RE_ARRAY(0x005C27F0, u8)   // [alpha * 256 + v] = v * alpha / 255
#define g_degToRadHalf           RE_GLOBAL(0x005E2E68, f32)
#define g_LastPilotLine          RE_GLOBAL(0x005E9380, s32)   // Craft_SayOnce/SayWarning: last line spoken
#define HANGAR_ENTRY_KIND        RE_ARRAY(0x005F1A58, u8)   // per entry: craft (0..8), see the emitter switch
#define g_HangarCraftMap         RE_ARRAY(0x005F1A68, u8)   // selected index -> craft
#define g_HangarCraftLabel       RE_ARRAY(0x005F1A70, u8)   // selected index -> craft
#define g_ShipScaleX             RE_ARRAY(0x005F24E8, f32)   // [9]
#define g_ShipScaleY             RE_ARRAY(0x005F2510, f32)   // [9]
#define g_CtrlJoystickEnabled    RE_GLOBAL(0x005F7FC8, u8)
#define g_CtrlMouseEnabled       RE_GLOBAL(0x005F7FCC, u8)
#define g_LevelDefaultCraft      RE_ARRAY(0x005F8498, u32)   // [19] craft a level normally uses
#define g_OptLodLevel            RE_GLOBAL(0x005F8870, s32)
#define g_OptIdfEnabled          RE_GLOBAL(0x005F8874, u8)   // byte store in the original (-i)
#define g_OptFrontendIntro       RE_GLOBAL(0x005F8878, u8)   // low byte of an s32 option
#define g_OptCrapLow             RE_GLOBAL(0x005F887C, u8)   // byte store in the original (-c)
#define g_OptOpkgType            RE_GLOBAL(0x005F8880, s32)
#define g_OptSoundLevel          RE_GLOBAL(0x005F8884, s32)
#define g_OptSoundFreq           RE_GLOBAL(0x005F8888, s32)
#define g_RadarNearDist          RE_GLOBAL(0x005F9A30, f32)   // radar range of Radar_CountNear: starts as 0.25, SongMgr_Reset sets 0.7266
#define g_WorldViewDist          RE_GLOBAL(0x00602710, f32)   // view distance in tiles (14.5 at start)
#define g_SettingsClean          RE_GLOBAL(0x00602CCC, u8)   // cleared by every write that is not a roster command
#define g_OptAudio               RE_ARRAY(0x006034D8, u32)   // 3 volumes used without a pilot (stride 4)
#define g_OptVideo               RE_ARRAY(0x006034F0, u32)   // category 3 defaults
#define g_OptGeneral             RE_ARRAY(0x00603508, u32)   // category 5 defaults, [5]
#define g_ShellResult            RE_GLOBAL(0x00605464, u16)   // FettMain_FruteLoop result
#define g_ExplainEnabled         RE_GLOBAL(0x00608D8C, s32)
#define g_mapNodeLabelColor      RE_GLOBAL(0x0061307C, s32)   // colours of a new map node, 0xffBBGGRR: the last ones set in the properties dialog
#define g_mapNodeNodeColor       RE_GLOBAL(0x00613080, s32)
#define g_mapNodeLineColor       RE_GLOBAL(0x00613084, s32)
#define g_clamiTypeSize          RE_ARRAY(0x00633B10, u8)   // [16]
#define g_textForeignWidthCopy   RE_GLOBAL(0x0063A3B4, s32)
#define g_textForeignHeightCopy  RE_GLOBAL(0x0063A3B8, s32)
#define g_salInterpTabQ15        RE_ARRAY(0x00641574, s16)   // [64][4]: the 4 taps of each phase, Q15
#define g_MedalTier              RE_GLOBAL(0x00647620, u8)
#define g_FrontendState          RE_GLOBAL(0x00647CE4, u16)   // main_frontend.c
#define g_HangarMenuPlayer       RE_GLOBAL(0x006482F0, u8)   // player whose keys work in the hangar; the bridge asks for the secondary weapon with it
#define g_BridgeDt               RE_GLOBAL(0x0064906C, f32)
#define g_ShipIconPos            RE_ARRAY(0x00649100, s16)   // [9][2] icon x,y in 640x480 screen pixels
#define g_BridgeGlowValue        RE_GLOBAL(0x0064926C, f32)
#define g_CameraTracking         RE_GLOBAL(0x0064AEA8, u8)   // tow cable cutscene view active
#define g_DemoSavedControlScheme RE_GLOBAL(0x0064AED0, u8)
#define g_SelectedJoystick       RE_GLOBAL(0x0064AED4, u8)
#define g_ReducedFx              RE_GLOBAL(0x0064AF0C, u8)   // reduced-effects flag (halves sizes, skips some flashes)
#define g_sfxNextImpactTime      RE_GLOBAL(0x0064BCE0, f32)   // mission time from which Sfx_SpawnSurfaceImpact works again
#define g_WorldDistNear          RE_GLOBAL(0x00650744, f32)   // World_UpdateLod (world_pc.c)
#define g_WorldDistFar           RE_GLOBAL(0x00650748, f32)   // World_SetDetail b
#define g_WorldLodLowY           RE_GLOBAL(0x0065074C, f32)
#define g_WorldLodHighY          RE_GLOBAL(0x006507F0, f32)
#define g_ViewScale              RE_GLOBAL(0x006507F4, f32)   // view distance factor (World_SetVar6507f4)
#define g_WorldFogDist2          RE_GLOBAL(0x006528E4, f32)
#define g_ShellQuitState         RE_GLOBAL(0x00653004, u8)   // 1 title, 3 quit confirmed
#define g_InsaneMemUsed          RE_GLOBAL(0x00658824, s32)
#define g_fettDebugBoxShown      RE_GLOBAL(0x00658DA4, s32)
#define g_fettEditorMenu         RE_GLOBAL(0x00658DF0, s32)   // the menu bar of the editor is wanted (cleared here)
#define g_fettEditor             RE_GLOBAL(0x00658DF4, s32)   // 1 when the loaded view has no objects (editor mode)
#define g_fettQuit               RE_GLOBAL(0x00658DF8, s32)
#define g_fettNoObjUpdate        RE_GLOBAL(0x00658DFC, s32)   // set by ctl_MouseSet(0)
#define g_fettCursorFlag         RE_GLOBAL(0x00658E00, s32)   // ctl_MouseDeselectOn/Off
#define g_fettSkipObjects        RE_GLOBAL(0x00658E04, s32)   // one-shot: next frame skips the object walk
#define g_fettUpdRect            RE_GLOBAL(0x00658E0C, InsaneRect)   // rectangle to draw again in the next frame (gra_RefreshRect)
#define g_fettFrameCounter       RE_GLOBAL(0x00658E1C, s32)
#define g_fettFrameTicks         RE_GLOBAL(0x00658E20, s32)   // animation clock, 1/100000 s
#define g_fettTickRemainder      RE_GLOBAL(0x00658E24, s32)
#define g_fettLastPit            RE_GLOBAL(0x00658E28, u32)   // PIT counter at the last tick of the shell
#define g_fettMouseX             RE_GLOBAL(0x00658E2C, s32)
#define g_fettMouseY             RE_GLOBAL(0x00658E30, s32)
#define g_fettMouseWheel         RE_GLOBAL(0x00658E34, s32)
#define g_fettMouseButtons       RE_GLOBAL(0x00658E38, s32)
#define g_fettMousePrevButtons   RE_GLOBAL(0x00658E3C, s32)
#define g_fettKey                RE_GLOBAL(0x00658E40, s32)
#define g_fettScanCode           RE_GLOBAL(0x00658E44, s32)
#define g_fettJoy                RE_ARRAY(0x00658E48, s32)   // x, y, z, xRot, yRot, zRot, pov, buttons
#define g_fettDiskNumber         RE_GLOBAL(0x00658E68, s32)
#define g_pendingFlags           RE_GLOBAL(0x00658E74, u32)
#define g_objListSelected        RE_GLOBAL(0x00659908, s32)   // the list of objects shows the selected ones (1) or the others (0)
#define g_fettObjectCount        RE_GLOBAL(0x00659984, s32)
#define g_fettClassCount         RE_GLOBAL(0x00659988, s32)
#define g_fettReadingObjects     RE_GLOBAL(0x00659994, s32)   // 1 while a view's object list is being read
#define g_fettInputBusy          RE_GLOBAL(0x0065999C, s32)   // nonzero once HandleInput has run for the current view
#define g_linkDebugFlags         RE_GLOBAL(0x00669A10, u32)   // swe_link_debug: bits 30/31 print the local links
#define g_linkHitHandle          RE_GLOBAL(0x00669A18, s32)   // FettLink_HitTest: handle of the link under the cursor, 0 none
#define g_linkHitChanged         RE_GLOBAL(0x00669A1C, s32)   // ... and 1 when it is not the one of the test before
#define g_dbgShow                RE_GLOBAL(0x00669ADC, s32)   // the "Debug Data" window is wanted
#define g_navMapCount            RE_GLOBAL(0x0066C330, s32)
#define g_mapNodeCount           RE_GLOBAL(0x0066C564, s32)
#define g_mapNodeJustify         RE_GLOBAL(0x0066C6A0, s32)   // map node properties dialog, also used for a new node: 1 is option 2, 2 is option 1
#define g_mapNodeLabelX          RE_GLOBAL(0x0066C6A4, s32)   // ... FettMapNode.labelX
#define g_mapNodeLabelY          RE_GLOBAL(0x0066C6A8, s32)   // ... FettMapNode.labelY
#define g_animPlayX              RE_GLOBAL(0x006A6AC0, s32)   // place on the screen of the animation that anm_AnimPlay plays
#define g_animPlayY              RE_GLOBAL(0x006A6AC4, s32)
#define g_cursorValid            RE_GLOBAL(0x006AE69C, s32)
#define g_fontCount              RE_GLOBAL(0x006AE6A0, s32)
#define g_viewScriptA            RE_GLOBAL(0x006AE6A8, s32)
#define g_viewScriptB            RE_GLOBAL(0x006AE6AC, s32)
#define g_viewScriptC            RE_GLOBAL(0x006AE6B0, s32)
#define g_subViewCount           RE_GLOBAL(0x006AE6B4, s32)
#define g_subScriptA             RE_ARRAY(0x006AE6B8, s32)
#define g_subScriptB             RE_ARRAY(0x006AE6E0, s32)
#define g_subScriptC             RE_ARRAY(0x006AE708, s32)
#define g_fontsRect              RE_ARRAY(0x006AE738, s32)   // x, y, w, h of the fonts window (remembered)
#define g_baseDir                RE_ARRAY(0x006AE748, char)
#define g_baseName               RE_ARRAY(0x006AE810, char)
#define g_trailDir               RE_ARRAY(0x006AE850, char)
#define g_trailName              RE_ARRAY(0x006AE918, char)
#define g_popupCount             RE_GLOBAL(0x006AE958, s32)
#define g_viewDir                RE_ARRAY(0x006AEC38, char)
#define g_viewName               RE_ARRAY(0x006AED00, char)
#define g_cursorDir              RE_ARRAY(0x006AEE48, char)
#define g_cursorName             RE_ARRAY(0x006AEF10, char)
#define g_fontDirs               RE_ARRAY(0x006AEF50, char)   // 0xc8 bytes per slot
#define g_fontNames              RE_ARRAY(0x006AF720, char)   // 0x40 bytes per slot
#define g_fontPaths              RE_ARRAY(0x006AF9A0, char)   // 0x108 bytes per slot
#define g_indexDir               RE_ARRAY(0x006B03F0, char)
#define g_indexName              RE_ARRAY(0x006B04B8, char)
#define g_clamiCompileMax        RE_GLOBAL(0x006B4968, s32)
#define g_clamiCompiling         RE_GLOBAL(0x006B4974, s32)
#define g_clamiFunctionCount     RE_GLOBAL(0x006B4978, s32)
#define g_clamiConstantCount     RE_GLOBAL(0x006B497C, s32)
#define g_dlgChosen              RE_GLOBAL(0x006CFC90, s32)   // index set by Dlg_ChooserProc
#define g_pendingDestroy         RE_GLOBAL(0x006D01CC, s32)
#define g_halTimeRender          RE_GLOBAL(0x006D01F0, f32)
#define g_halTimeFrame           RE_GLOBAL(0x006D01F4, f32)
#define g_halTimeTotal           RE_GLOBAL(0x006D01F8, f32)
#define g_halSwFrame             RE_ARRAY(0x006D0204, u32)
#define g_halSwTotal             RE_ARRAY(0x006D020C, u32)
#define g_halClearPending        RE_GLOBAL(0x006D0220, u8)
#define g_d3dFmtI8               RE_GLOBAL(0x006D052C, s32)   // format indices into g_d3dTexFormats, picked by d3dtex_Init
#define g_d3dFmtIA4              RE_GLOBAL(0x006D0530, s32)
#define g_d3dFmtCI8              RE_GLOBAL(0x006D0534, s32)
#define g_d3dFmtCI4Alpha         RE_GLOBAL(0x006D0538, s32)
#define g_d3dFmtRGBA32           RE_GLOBAL(0x006D053C, s32)
#define g_d3dFmtRGBA16           RE_GLOBAL(0x006D0540, s32)
#define g_d3dFmtIA8              RE_GLOBAL(0x006D0544, s32)
#define g_d3dFmtCI8Alpha         RE_GLOBAL(0x006D0548, s32)
#define g_d3dFmtCI4              RE_GLOBAL(0x006D054C, s32)
#define g_d3dFmtI4               RE_GLOBAL(0x006D0550, s32)
#define g_d3dFmtRGBA32Alpha      RE_GLOBAL(0x006D0554, s32)
#define g_d3dFmtRGBA16AlphaPlane RE_GLOBAL(0x006D0558, s32)
#define g_halBlitInvertAlpha     RE_GLOBAL(0x006D26FC, u8)
#define g_KeyCharQueue           RE_ARRAY(0x006DEBD8, GsysKeyChar)   // 64 entries
#define g_KeyCharCount           RE_GLOBAL(0x006DEDE0, u8)
#define g_KeyCharQueueEnabled    RE_GLOBAL(0x006DEDE8, u8)
#define g_SoundInitialized       RE_GLOBAL(0x006DF510, u8)
#define g_MsgSerial              RE_GLOBAL(0x006DFBA0, u16)
#define g_LastThreadId           RE_GLOBAL(0x006DFBA4, u32)
#define g_ErrorToLog             RE_GLOBAL(0x006E03D0, u32)
#define g_DataDir                RE_ARRAY(0x006E0408, char)   // directory of the game's data, 264 bytes
#define g_FileSysInitialized     RE_GLOBAL(0x006E0D90, u8)
#define g_vidCurrentId           RE_GLOBAL(0x006E14AC, u32)
#define g_voiceAllocDisabled     RE_GLOBAL(0x006E1924, u8)
#define g_sndActive              RE_GLOBAL(0x006E1940, u8)
#define g_seqNextId              RE_GLOBAL(0x006E1944, u32)
#define g_dsPaused               RE_GLOBAL(0x006E1964, u8)
#define g_dsFrameBytes           RE_GLOBAL(0x006E1968, u32)
#define g_hwFramesMixed          RE_GLOBAL(0x006E1974, u32)
#define g_hwMixReady             RE_GLOBAL(0x006E19A0, u8)
#define g_salFpuReverbOn         RE_GLOBAL(0x006E1B91, u8)   // bit 0: aux bus and reverb in use (never set)
#define g_ShellLeave             RE_GLOBAL(0x00703529, u8)   // leave the front end loop
#define g_ShellQuitToggle        RE_GLOBAL(0x0070352A, u8)
#define g_ShellExit              RE_GLOBAL(0x00703564, u8)
#define g_Settings               RE_GLOBAL(0x007035E0, ProfileSettings)
#define g_VsyncSetting           RE_GLOBAL(0x00703604, u32)   // g_Settings.vsync
#define g_PasscodeTexts          RE_ARRAY(0x00703624, char)   // 35 slots of 11 bytes (ProfileSettings.passcodeText)
#define g_PlayerCount            RE_GLOBAL(0x00703968, s32)
#define g_CurrentPlayer          RE_GLOBAL(0x0070396C, s8)
#define g_Roster                 RE_ARRAY(0x00703970, RosterEntry)
#define g_VideoModeCount         RE_GLOBAL(0x00703DBC, u32)
#define g_WaterSampleLevel       RE_GLOBAL(0x00703DC0, s32)   // tile flag 0x10: water at samples >= this [I]
#define g_WorldVar703dc4         RE_GLOBAL(0x00703DC4, f32)   // 5.0 [I]
#define g_WaterAmpY              RE_GLOBAL(0x00703DC8, f32)   // height of the water waves in world units [I]
#define g_WorldFogBase           RE_GLOBAL(0x00703F44, f32)   // fog start as a fraction of the far plane
#define g_WorldFogColor          RE_ARRAY(0x00703F88, u8)   // rgb
#define g_WorldLightObj          RE_ARRAY(0x00704000, f32)   // [3] rgb 0..1: the map's object light
#define g_FixedCamPos            RE_GLOBAL(0x00704060, HalVec3)   // position of the cutscene camera: the viewer while LOOP_FIXED_CAMERA is set
#define g_ScriptValue            RE_GLOBAL(0x0070406C, f32)   // Script_SetVar70406c (TIE_Fighter copies it into shots)
#define g_FireballTex            RE_ARRAY(0x007040C0, u16)   // "ionexp_IMGS": 6 frames (fireball kind 0)
#define g_ExplosionTex           RE_ARRAY(0x00704120, u16)   // "explo2_IMGS": explosion frames 0..19
#define g_FireballTex2           RE_ARRAY(0x00704190, u16)   // "ionex2_IMGS": 8 frames (fireball kind 1)
#define g_TrooperAnimIds         RE_ARRAY(0x007041B0, u16)   // texture animations of the walking soldiers (0xffff = none)
#define g_ScriptBytes            RE_ARRAY(0x007041C0, u8)   // level script bytes; [0..5] enable the turret types (Turret_Handler update)
#define g_subtitleWindow         RE_GLOBAL(0x007041CC, u16)
#define g_MusicDucked            RE_GLOBAL(0x007041CE, u8)
#define g_InFrontend             RE_GLOBAL(0x007041CF, u8)   // set in the frontend (g_InFrontend)
#define g_MissionSeconds         RE_GLOBAL(0x007041D0, u32)   // length of the mission; first of the 0x10 bytes of mission statistics
#define g_PlayerShotCount        RE_GLOBAL(0x007041D4, s32)   // shots fired by player 0 (mission stats) [I]
#define g_PlayerHitCount         RE_GLOBAL(0x007041D8, s32)   // player 0 shots that hit (stats) [I]
#define g_AiMode1Count           RE_GLOBAL(0x007041DC, u16)   // Ai_CountMode1
#define g_ScriptByte7041de       RE_GLOBAL(0x007041DE, u8)
#define g_TechPickups            RE_GLOBAL(0x007041DF, u8)   // number of items collected (HUD / statistics)
#define g_FrontendActive         RE_GLOBAL(0x007041E0, u8)   // Frontend_Run is running
#define g_MouseState             RE_GLOBAL(0x007041F0, GsysMouseState)
#define l3d_HideType32           RE_GLOBAL(0x00704200, u8)   // set by the frontend for cutscene kind 1 [I]
#define g_GameInfo               RE_GLOBAL(0x00704220, GameInfo)
#define g_PlayerCtrlFlags        RE_ARRAY(0x0070423C, u32)   // GameInfo.cheatFlags, one per player
#define g_HighScoreRank          RE_GLOBAL(0x00704254, u8)   // 1 + index of the current pilot's entry after an insert
#define g_NabooKey               RE_GLOBAL(0x00704258, u32)   // key of the Naboo starfighter (koelsch): the code typed after cheat 4 in 1.0, 0 since
#define world_node_id            RE_GLOBAL(0x00704260, u16)   // object of the world (World_Handler), 0xffff = none
#define g_CurrentLevelId         RE_GLOBAL(0x00704264, u32)   // 10 has no terrain
#define g_MissionTime            RE_GLOBAL(0x00704268, f32)   // seconds since the mission start
#define g_MedalCutscene          RE_GLOBAL(0x0070426C, u8)   // frontend: medal ceremony
#define g_InputDevices           RE_GLOBAL(0x00704280, GsysInputDevices)
#define g_JoystickStates         RE_ARRAY(0x007048C0, GsysJoystickState)
#define g_Lives                  RE_ARRAY(0x00704940, s8)
#define g_ProfileRank            RE_GLOBAL(0x00704941, u8)   // rank of the current pilot
#define g_ProfileSecondary       RE_GLOBAL(0x00704942, u8)   // GameInfo: secondary weapon type
#define g_ProfileSecAmmo         RE_GLOBAL(0x00704943, u8)
#define g_MissionResult          RE_GLOBAL(0x00704944, u8)
#define g_GoalsDone              RE_GLOBAL(0x00704945, u8)   // goal bits: completed (menu "$", green)
#define g_GoalsHidden            RE_GLOBAL(0x00704946, u8)   // goal bits: not listed, not read out
#define g_HudNumGoals            RE_GLOBAL(0x00704947, u8)   // set goal slots of the level
#define g_SavedCheatFlags        RE_GLOBAL(0x00704948, u32)   // session cheat bits
#define g_LevelMedalTable        RE_ARRAY(0x0070494C, u8)   // per level: 0 or medal grade (material = grade + 1)
#define g_HighestLevel           RE_GLOBAL(0x0070495F, u8)
#define g_FrontendFlag60         RE_GLOBAL(0x00704960, u8)
#define g_ContinueMode           RE_GLOBAL(0x00704961, u8)   // 1 = continue the current game
#define g_GameOverShown          RE_GLOBAL(0x00704962, u8)
#define g_FrontendFlag65         RE_GLOBAL(0x00704965, u8)
#define g_KeyboardState          RE_GLOBAL(0x00704980, GsysKeyboardState)
#define g_ShadowMaterials        RE_ARRAY(0x00704CA0, s16)   // material per shadow type (0..15), -1 = not loaded
#define next_free_obj             RE_GLOBAL(0x00704CD0, s32)  // top of the free object slot stack; child particles need > 3 free slots
#define g_OptAllFx               RE_GLOBAL(0x00704CD4, u8)
#define g_OptOpkgGiven           RE_GLOBAL(0x00704CD5, u8)
#define g_MissionTime2           RE_GLOBAL(0x00704CDC, f32)
#define g_LevelTimers            RE_ARRAY(0x00704D00, f32)
#define g_LoopFlags              RE_GLOBAL(0x00704D24, u32)   // bit 4: paused, objects get no messages but MSG_DESTROY
#define g_LoopMode               RE_GLOBAL(0x00704D28, u32)   // LoopMode (main/game.h)
#define g_PauseKeepMenu          RE_GLOBAL(0x00704D2C, u8)
#define g_CurPlayer              RE_GLOBAL(0x00704D34, u8)
#define g_LoopEvents             RE_GLOBAL(0x00704D38, u32)   // bit 7 is the "walker finished dying" event the level script waits for
#define g_RenderFrameCount       RE_GLOBAL(0x00704FE4, u32)   // g_RenderFrameCount
#define g_GameFlags704fe8        RE_GLOBAL(0x00704FE8, u32)
#define g_FirstAttempt           RE_GLOBAL(0x00704FEC, u8)
#define g_PlayerDying            RE_GLOBAL(0x00704FED, u8)
#define g_GameThreadId           RE_GLOBAL(0x00704FF0, u32)
#define g_HudFlags               RE_GLOBAL(0x0070512C, u32)
#define g_LevelResGroup          RE_GLOBAL(0x007051F0, s32)   // archive group id used for sound/*, *_TXT
#define g_PauseActive            RE_GLOBAL(0x007051F5, u8)
#define g_PauseRequested         RE_GLOBAL(0x007051F6, u8)
#define g_GameCounters           RE_ARRAY(0x0070525C, s32)   // mission counters [1..0x80], index 0 unused
#define g_ScriptFlags            RE_ARRAY(0x0070547F, u8)   // mission flags [1..0x80]
#define g_Difficulty             RE_GLOBAL(0x00705508, u32)   // same text as craft/craft_fn.h
#define g_MissionOver            RE_GLOBAL(0x007064A0, u8)   // [I] set at the end of a mission: hits ignored
#define g_HeightCache            RE_ARRAY(0x007064A4, u8)   // passed to World_GetHeight*
#define g_CtrlRumble             RE_ARRAY(0x007068C0, f32)   // [device][6]: rumble timers (0,1) + 4 outputs
#define g_CtrlLatches            RE_ARRAY(0x00706C68, u16)   // [3] joystick, mouse, keyboard: actions masked until released
#define g_ObjListIds             RE_ARRAY(0x007071A0, u16)   // object list ids (OBJLIST_*), see main/game.h
#define g_SphereFreeCount        RE_GLOBAL(0x007079E0, u16)   // s32 in the globals; used as u16
#define g_SphereSlotStack        RE_ARRAY(0x00707A00, u8)
#define g_ListenerPos            RE_GLOBAL(0x00707A80, HalVec3)   // camera position (Audio_UpdateListener)
#define g_ListenerHeading        RE_GLOBAL(0x00707AA0, HalVec3)   // third column of the camera matrix
#define g_ListenerUp             RE_GLOBAL(0x00707AB0, HalVec3)   // negated second column of the camera matrix
#define g_VideoBlitDepth         RE_GLOBAL(0x007085D8, s32)
#define g_guiFontW               RE_GLOBAL(0x0072B524, s32)   // cached metrics of that font
#define g_guiFontH               RE_GLOBAL(0x0072B528, s32)
#define g_clipCount              RE_GLOBAL(0x0072B53C, s32)   // rows in the clipboard of the text editor (g_clipRows, 256 bytes each)
#define g_hmapGridN              RE_GLOBAL(0x0072B574, u16)   // grid side (vertices per row), set by hmap_BuildGrid
#define g_d3dTexFormats          RE_ARRAY(0x0072DCE0, D3DTexFormat)   // 16 entries
#define g_halDebugChars          RE_ARRAY(0x0073A7A0, HalDebugChar)   // [0x800]
#define g_halDebugCharCount      RE_GLOBAL(0x0073D7A0, s16)
#define g_halDebugEnable         RE_GLOBAL(0x0073D7A4, u8)
#define g_halDebugCursorX        RE_GLOBAL(0x0073D7A6, u16)
#define g_halDebugCursorY        RE_GLOBAL(0x0073D7A8, u16)
#define g_halObjectsDrawn        RE_GLOBAL(0x0073D7B0, u32)   // stat: objects submitted this frame
#define g_halTriCount            RE_GLOBAL(0x0073D7B4, u32)   // triangles submitted (stats)
#define g_halPatchCount          RE_GLOBAL(0x0073D7B8, u32)   // heightmap patches emitted (stat)
#define g_halViewIndex           RE_GLOBAL(0x0073D7BC, u32)
#define hal_uncache_num          RE_GLOBAL(0x0073D7C0, u32)
#define g_halViewRecords         RE_ARRAY(0x0073DC00, HalViewRecord)
#define g_halBitmapCount         RE_GLOBAL(0x0073DD00, u32)
#define g_halSortTabB            RE_ARRAY(0x00742D60, u8)   // [0x400] stamp per translucent bucket
#define g_halFogStart            RE_GLOBAL(0x00743164, f32)   // (fogDist-near)/(far-near) of the current object/view
#define g_halClipX0              RE_GLOBAL(0x00743170, s16)
#define hal_solidlist_num        RE_GLOBAL(0x00743174, u32)
#define g_halClipX1              RE_GLOBAL(0x00743178, s16)
#define g_halClipY0              RE_GLOBAL(0x0074317A, s16)
#define g_halSortTabA            RE_ARRAY(0x00747188, u8)   // [0x1002] stamp per opaque bucket
#define g_halClipY1              RE_GLOBAL(0x0074818C, s16)
#define g_halBitmapNodeCnt       RE_GLOBAL(0x007905D8, u32)
#define g_halWidth               RE_GLOBAL(0x007907E0, s16)
#define g_halHeight              RE_GLOBAL(0x007907E2, s16)
#define g_halBorderTop           RE_GLOBAL(0x007907E4, s16)
#define g_halModeHeight          RE_GLOBAL(0x007907E6, s16)
#define g_halAspect              RE_GLOBAL(0x007907E8, f32)
#define g_halDefaultRenderMode   RE_GLOBAL(0x007907F0, u32)   // written as a dword (original quirk)
#define g_halFrameStamp          RE_GLOBAL(0x00790814, u32)
#define g_halFrameParity         RE_GLOBAL(0x00790818, u8)
#define g_halFogEnable           RE_GLOBAL(0x00790819, u8)
#define g_halAlphaTest           RE_GLOBAL(0x0079081A, u8)   // the driver has an alpha test: colour-keyed textures need not go to the translucent pass
#define g_halClearEnable         RE_GLOBAL(0x0079081B, u8)   // set by hal_SetBorderFlagA
#define g_halClearDepth          RE_GLOBAL(0x0079081C, u8)
#define g_halClearColour         RE_GLOBAL(0x0079081D, u8)
#define g_halBorderR             RE_GLOBAL(0x0079081E, u8)
#define g_halBorderG             RE_GLOBAL(0x0079081F, u8)
#define g_halBorderB             RE_GLOBAL(0x00790820, u8)
#define g_halInsetLeft           RE_GLOBAL(0x00790822, u16)
#define g_halInsetTop            RE_GLOBAL(0x00790824, u16)
#define g_halInsetRight          RE_GLOBAL(0x00790826, u16)
#define g_halInsetBottom         RE_GLOBAL(0x00790828, u16)
#define g_halInsetR              RE_GLOBAL(0x0079082A, u8)
#define g_halInsetG              RE_GLOBAL(0x0079082B, u8)
#define g_halInsetB              RE_GLOBAL(0x0079082C, u8)
#define g_halInsetOn             RE_GLOBAL(0x0079082E, u8)   // the inset frame is drawn (hal_SetClearRect); copied to g_halClearPending each frame
#define g_halDriverType          RE_GLOBAL(0x00790830, u8)   // 0 Glide, 1/2 D3D, 0xff none yet
#define g_halModeChanged         RE_GLOBAL(0x00790831, u8)
#define g_LogWindowId            RE_GLOBAL(0x0079662C, u16)
#define g_OsMinorVersion         RE_GLOBAL(0x00796630, u32)
#define g_OsMajorVersion         RE_GLOBAL(0x00796634, u32)
#define g_OsBuild                RE_GLOBAL(0x00796638, u32)
#define g_NumProcessors          RE_GLOBAL(0x00796644, u32)
#define g_OsType                 RE_GLOBAL(0x0079664C, u8)   // 0 Win95, 1 Win98, 2 NT
#define g_CpuType                RE_GLOBAL(0x0079664D, u8)   // 0 386, 1 486, 2 Pentium, 0xff unknown
#define g_CpuMHz                 RE_GLOBAL(0x0079664E, u16)
#define g_AppActive              RE_GLOBAL(0x00796650, u8)
#define g_LogWindowEnabled       RE_GLOBAL(0x00796651, u8)
#define g_LogFileEnabled         RE_GLOBAL(0x00796652, u8)
#define hal_translist_num        RE_GLOBAL(0x00796654, u32)
#define g_halSortStamp           RE_GLOBAL(0x00797E60, u8)
#define hal_vtx_num              RE_GLOBAL(0x00797E68, u32)   // vertices used this frame
#define g_halMaterials           RE_ARRAY(0x0079AE80, HalMaterial)   // [0x800]
#define g_FFDisabled             RE_GLOBAL(0x007ACFA8, u8)   // gsys/cifr.c: force feedback off (the options, or no stick)
#define g_salInterpTabF          RE_ARRAY(0x007BF220, f32)   // [64][4]: the same * 2^-15
#define g_salSurroundToggle      RE_GLOBAL(0x007C1738, u8)
#define g_salAuxRingIdx          RE_GLOBAL(0x007C1739, u8)
#define g_groupStackDepth        RE_GLOBAL(0x007C3BC0, s16)
#define g_synthMaxSFXVoices      RE_GLOBAL(0x007CCBC8, u8)
#define g_hwChunkFrames          RE_GLOBAL(0x007CCBCC, u32)
#define g_dataNumSDirs           RE_GLOBAL(0x007CD7E0, s32)
#define g_dataNumLayers          RE_GLOBAL(0x007CD7E4, s32)
#define g_synthStudioVolume      RE_ARRAY(0x007CEC00, u8)
#define g_dataNumCurves          RE_GLOBAL(0x007D0E40, s32)
#define g_sndMonoOutput          RE_GLOBAL(0x007D1660, u8)
#define g_dataNumKeymaps         RE_GLOBAL(0x007D1740, s32)
#define g_synthFlags             RE_ARRAY(0x007D1F60, u8)
#define g_dataNumMacros          RE_GLOBAL(0x007D8380, s32)
#define g_hwInfo                 RE_GLOBAL(0x007DE700, HW_OUTPUT_INFO)
#define g_synthOutputRate        RE_GLOBAL(0x007DE90C, u32)
#define g_synthMaxMusicVoices    RE_GLOBAL(0x007DE910, u8)
