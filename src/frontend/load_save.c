// frontend/load_save.c: the N64-style "controller pak" layer over the PC profile: 11 save slots
// (ProfileProgress), the high score table and a saved settings block, all in memory; the PC shell
// persists them (Game_SetSetting / HighScores_Save). Original source path
// D:\Scoundrel\Code\RoguePC\src\frontend\load_save.c.
#include "frontend/common.h"
#include "Libs/insane/source/clami/value.h"

#define g_Lives            RE_ARRAY(0x00704940, s8)
#define g_ProfileRank      RE_GLOBAL(0x00704941, u8)
#define g_ProfileSecondary RE_GLOBAL(0x00704942, u8)     // secondary weapon type
#define g_ProfileSecAmmo   RE_GLOBAL(0x00704943, u8)
#define g_HighestLevel     RE_GLOBAL(0x0070495F, u8)
#define g_ProfileOwnerId   RE_GLOBAL(0x00704964, u8)
#define g_SaveSlots        RE_ARRAY(0x00647804, ProfileProgress)     // [11]
#define g_SaveSlotUsedMask RE_GLOBAL(0x00647AF0, u8)
#define g_CurrentSaveSlot  RE_GLOBAL(0x00647AF1, u8)
#define g_HighScoreTable   RE_ARRAY(0x00647AF2, HighScoreRecord)     // [10]
#define HighScore_DefaultName(i) ((const char*)RE_IMAGE_PTR(RE_IMAGE(0x005F0CA0, u32)[i]))   // [10]
#define g_SeenBits         RE_ARRAY(0x00647BF7, u8)
#define g_PakDirty         RE_GLOBAL(0x005F0C98, u32)
#define g_PakState         RE_GLOBAL(0x00647C90, u32)
#define g_language         RE_GLOBAL(0x00704226, u8)
#define g_ProfileName      RE_ARRAY(0x00704227, char)                // GameInfo+7, 21 bytes
#define g_MissionFlags     RE_ARRAY(0x00704945, u8)                  // [3] cleared per mission
#define g_MissionScratch   RE_ARRAY(0x007041D0, u8)                  // [0x10] cleared per mission

// Saved settings block (0x414 bytes at 006477f0)
#define g_SavedFlags       RE_GLOBAL(0x006477F0, u32)    // GameInfo.flags
#define g_SavedCheatBits   RE_GLOBAL(0x006477F4, u32)    // cheatFlags & 0x116
#define g_SavedProgress    RE_ARRAY(0x006477F8, u32)     // [2] savable progress/passcode bits
#define g_SavedVolume      RE_ARRAY(0x00647800, u8)      // [3] music, effects, speech
#define g_SavedControlScheme  RE_GLOBAL(0x00647803, u8)
#define g_SavedLanguage    RE_GLOBAL(0x00647BFC, u8)
#define g_SavedExpansionPak   RE_GLOBAL(0x00647BFD, u8)

RE_FUNC(0x0059EC10, char*, __cdecl, crt_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059ED80, char*, __cdecl, crt_strupr, (char* s));
RE_FUNC(0x0048B3CC, void, __cdecl, Speech_SetVolume, (u8 volume));
RE_FUNC(0x00593414, void, __fastcall, sndMasterVolume, (u8 vol, u16 timeMs, u8 music, u8 fx));
RE_FUNC(0x00593084, void, __fastcall, sndOutputMode, (u8 mono));
u8 __cdecl Cheat_IsSavable(u8 cheat);   // cheats.c

// 0043b47d: nothing to write on PC
void __cdecl Save_Commit(void) {}
RE_HOOK(0x0043B47D, Save_Commit);

// 0043b482
void __cdecl Save_ClearDirtyFlag(void) { g_PakState = 0; }
RE_HOOK(0x0043B482, Save_ClearDirtyFlag);

// 0043b48e
void __cdecl Save_ResetPakState(void) { g_PakDirty = 0xffffffffu; }
RE_HOOK(0x0043B48E, Save_ResetPakState);

// 0043b49d
HighScoreRecord* __cdecl HighScores_GetTable(void) { return g_HighScoreTable; }
RE_HOOK(0x0043B49D, HighScores_GetTable);

// 0043ae82: player 0 always has 3 lives
void __cdecl Save_ResetLives(void) { g_Lives[0] = 3; }
RE_HOOK(0x0043AE82, Save_ResetLives);

// 0043be72: ammo of the craft's secondary weapon (0xff = unlimited); the X-wing's ion cannon (type 1) is unlimited
u8 __cdecl Craft_GetSecondaryAmmo(u8 craft, s8 weapon)
{
    switch (craft) {
        case 0: return weapon == 1 ? 0xff : 6;
        case 1: return 0x14;
        case 2: return 8;
        case 3: return 6;
        case 4: return 6;
        case 5: return 0xf;
        case 6: return 8;
        case 7: return 0xff;
        case 8: return 10;
    }
    return 0;
}
RE_HOOK(0x0043BE72, Craft_GetSecondaryAmmo);

// 0043afed: the secondary weapon of the mission and its ammo; clears the goals and counters
void __cdecl Save_ResetMission(void)
{
    g_ProfileSecondary = g_GameInfo.secondaryWeapon;
    g_ProfileSecAmmo = Craft_GetSecondaryAmmo(g_GameInfo.craft, (s8)g_GameInfo.secondaryWeapon);
    g_MissionFlags[0] = 0;
    g_MissionFlags[1] = 0;
    g_MissionFlags[2] = 0;
    memset(g_MissionScratch, 0, 0x10);
}
RE_HOOK(0x0043AFED, Save_ResetMission);

// 0043b285
void __cdecl Save_ClearSlot(u8 slot)
{
    FE_ASSERT(slot <= 10, "slot_id < MAX_SAVE_SLOT", "load_save.c", 0x21c);
    memset(&g_SaveSlots[slot], 0, sizeof(ProfileProgress));
    g_SaveSlotUsedMask &= ~(u8)(1u << (slot & 0x1f));
    Save_Commit();
}
RE_HOOK(0x0043B285, Save_ClearSlot);

// 0043b2f2: medals are stored 2 bits per mission (19 missions in 5 bytes)
void __cdecl Save_UnpackMedals(ProfileProgress* p, u8* out)
{
    for (u32 i = 0; i < 0x13; i++)
        out[i] = (p->medals[i >> 2] >> ((i & 3) << 1)) & 3;
}
RE_HOOK(0x0043B2F2, Save_UnpackMedals);

// 0043b355
void __cdecl Save_PackMedals(ProfileProgress* p, const u8* medals)
{
    for (u8 i = 0; i < 5; i++)
        p->medals[i] = 0;
    for (u32 i = 0; i < 0x13; i++)
        p->medals[i >> 2] |= (u8)((medals[i] & 3) << ((i & 3) << 1));
}
RE_HOOK(0x0043B355, Save_PackMedals);

// 0043b403: default table, best first (score 9 .. 0)
void __cdecl HighScores_InitDefaults(void)
{
    for (s8 i = 0; i < 10; i++) {
        crt_strcpy(g_HighScoreTable[i].name, HighScore_DefaultName(i));
        g_HighScoreTable[i].packedScore = (u16)(9 - i);
        g_HighScoreTable[i].mission = (u8)(9 - i);
    }
}
RE_HOOK(0x0043B403, HighScores_InitDefaults);

// 0043b4a7: first owner id (1..254) not used by an entry of the table
u8 __cdecl HighScores_NextOwnerId(void)
{
    s8 id;
    for (id = 1; id != -1; id++) {
        bool used = false;
        for (u8 i = 0; i < 10; i++) {
            if (g_HighScoreTable[i].ownerId == (u8)id) {
                used = true;
                break;
            }
        }
        if (!used)
            break;
    }
    FE_ASSERT(id != 0 && id != -1, "slot_id != 0 && slot_id != 255", "load_save.c", 0x380);
    return (u8)id;
}
RE_HOOK(0x0043B4A7, HighScores_NextOwnerId);

// 0043b820: ordering key: (bronze + 2 silver + 4 gold) * 2, plus 1 for the current pilot's entries
s32 __cdecl HighScores_Rank(u32 index)
{
    const HighScoreRecord* r = &g_HighScoreTable[index & 0xff];
    u32 s = (*r).packedScore;
    s32 rank = (s32)(((s & 0x1f) + ((s >> 5) & 0x1f) * 2 + ((s >> 10) & 0x1f) * 4) * 2);
    if ((*r).ownerId == g_ProfileOwnerId)
        rank++;
    return rank;
}
RE_HOOK(0x0043B820, HighScores_Rank);

// 0043b88d: entry = current pilot name (upper-cased in place), mission, score, owner
void __cdecl HighScores_Set(u32 index, u16 packedScore, u8 mission)
{
    HighScoreRecord* r = &g_HighScoreTable[index & 0xff];
    crt_strcpy((*r).name, crt_strupr(g_ProfileName));
    (*r).mission = mission;
    (*r).packedScore = packedScore;
    (*r).ownerId = g_ProfileOwnerId;
}
RE_HOOK(0x0043B88D, HighScores_Set);

// 0043bbbe
void __cdecl Settings_DefaultCheatFlags(void)
{
    g_GameInfo.cheatFlags = CTRLF_ALT_MODE | CTRLF_AUTO_PITCH | CTRLF_AUTO_LEVEL | CTRLF_DISPLAYS | CTRLF_COCKPIT |
                            CTRLF_CROSSHAIRS | CTRLF_LOOK_CENTRE;
    g_GameInfo.flags &= ~GAMEF_HIGH_RES;
    if (g_GameInfo.expansionPak != 0)
        g_GameInfo.flags |= GAMEF_HIGH_RES;
}
RE_HOOK(0x0043BBBE, Settings_DefaultCheatFlags);

// 0043bc1f: full volume; flags: clears 0x8c, sets 0x10
void __cdecl Settings_DefaultVolume(void)
{
    g_GameInfo.volume[0] = 0x7f;
    g_GameInfo.volume[1] = 0x7f;
    g_GameInfo.volume[2] = 0x7f;
    g_GameInfo.flags = (g_GameInfo.flags & ~(GAMEF_SFX_OFF | GAMEF_SPEECH_OFF | GAMEF_MONO)) | GAMEF_NO_SUBTITLES;
}
RE_HOOK(0x0043BC1F, Settings_DefaultVolume);

// 0043bc6f: "seen" bits (first-time hints), one bit per id
u8 __cdecl Settings_GetSeenBit(u8 bit)
{
    return (g_SeenBits[bit >> 3] & (1u << (bit & 7))) != 0;
}
RE_HOOK(0x0043BC6F, Settings_GetSeenBit);

// 0043bcaa
void __cdecl Settings_SetSeenBit(u8 bit)
{
    if (!Settings_GetSeenBit(bit)) {
        g_SeenBits[bit >> 3] |= (u8)(1u << (bit & 7));
        Save_ResetPakState();
        Save_Commit();
    }
}
RE_HOOK(0x0043BCAA, Settings_SetSeenBit);

// 0043bd11: apply volumes (music/effects fade in 0 ms, speech) and output mode (flag 0x80 = mono)
// from GameInfo; the mute bits 2/4/8 of GameInfo.flags are recomputed from the volumes.
void __cdecl Settings_ApplyAudio(void)
{
    u8 speech = g_GameInfo.volume[2];
    u8 effects = g_GameInfo.volume[1];
    g_GameInfo.flags &= ~(GAMEF_MUSIC_OFF | GAMEF_SFX_OFF | GAMEF_SPEECH_OFF);
    if (g_GameInfo.volume[0] == 0) g_GameInfo.flags |= GAMEF_MUSIC_OFF;
    if (g_GameInfo.volume[1] == 0) g_GameInfo.flags |= GAMEF_SFX_OFF;
    if (g_GameInfo.volume[2] == 0) g_GameInfo.flags |= GAMEF_SPEECH_OFF;
    sndMasterVolume(g_GameInfo.volume[0], 0, 1, 0);
    sndMasterVolume(effects, 0, 0, 1);
    Speech_SetVolume(speech);
    sndOutputMode((u8)g_GameInfo.flags & GAMEF_MONO);
}
RE_HOOK(0x0043BD11, Settings_ApplyAudio);

// 0043baa8: GameInfo -> saved settings block
void __cdecl Settings_Store(void)
{
    g_SavedFlags = g_GameInfo.flags;
    g_SavedCheatBits = g_GameInfo.cheatFlags & CTRLF_SAVED_OPTIONS;
    g_SavedVolume[0] = g_GameInfo.volume[0];
    g_SavedVolume[1] = g_GameInfo.volume[1];
    g_SavedVolume[2] = g_GameInfo.volume[2];
    g_SavedControlScheme = g_GameInfo.controlScheme;
    g_SavedLanguage = g_language;
    g_SavedProgress[0] = 0;
    g_SavedProgress[1] = 0;
    for (u8 i = 0; i < 0x23; i++) {
        if ((g_ProgressWords[i >> 5] & (1u << (i & 0x1f))) && Cheat_IsSavable(i))
            g_SavedProgress[i >> 5] |= 1u << (i & 0x1f);
    }
    Save_Commit();
}
RE_HOOK(0x0043BAA8, Settings_Store);

// 0043b8fb: saved settings block -> GameInfo. Also keeps the saved copy in step with the
// N64 memory expansion (GameInfo.expansionPak): bit 0 of GameInfo.flags and g_SavedExpansionPak.
void __cdecl Settings_Load(void)
{
    g_GameInfo.flags = g_SavedFlags;
    g_GameInfo.cheatFlags = (g_GameInfo.cheatFlags & ~CTRLF_SAVED_OPTIONS) | (g_SavedCheatBits & CTRLF_SAVED_OPTIONS);
    g_GameInfo.volume[0] = g_SavedVolume[0];
    g_GameInfo.volume[1] = g_SavedVolume[1];
    g_GameInfo.volume[2] = g_SavedVolume[2];
    g_GameInfo.controlScheme = g_SavedControlScheme;
    g_language = g_SavedLanguage;
    g_ProgressWords[0] = 0;
    g_ProgressWords[1] = 0;
    for (u8 i = 0; i < 0x23; i++) {
        if ((g_SavedProgress[i >> 5] & (1u << (i & 0x1f))) && Cheat_IsSavable(i))
            g_ProgressWords[i >> 5] |= 1u << (i & 0x1f);
    }
    if (g_GameInfo.expansionPak == 0) {
        g_GameInfo.flags &= ~GAMEF_HIGH_RES;
        if (g_SavedExpansionPak == 1)
            Settings_Store();
    } else if (g_SavedExpansionPak == 0) {
        g_GameInfo.flags |= GAMEF_HIGH_RES;
        Settings_Store();
    }
}
RE_HOOK(0x0043B8FB, Settings_Load);

// 0043bde8: clear the mission setup (GameInfo, lives, scratch) and the default flags/volume
void __cdecl GameInfo_Reset(void)
{
    memset(&g_GameInfo, 0, 0x40);
    memset(g_Lives, 0, 0x28);
    memset(g_MissionScratch, 0, 0x10);
    g_GameInfo.flags = GAMEF_NO_SUBTITLES;
    *(u8*)RE_ADDR(0x0070425C) = 0;
    Settings_DefaultCheatFlags();
    Settings_DefaultVolume();
}
RE_HOOK(0x0043BDE8, GameInfo_Reset);

// 0043be4f
void __cdecl Settings_ClearSaved(void)
{
    memset((void*)RE_ADDR(0x006477F0), 0, 0x414);
    HighScores_InitDefaults();
    Save_Commit();
}
RE_HOOK(0x0043BE4F, Settings_ClearSaved);

// 0043be3b
void __cdecl Settings_ResetAll(void)
{
    GameInfo_Reset();
    Settings_ClearSaved();
    Settings_Store();
}
RE_HOOK(0x0043BE3B, Settings_ResetAll);

// ---------------------------------------------------------------------------------------------
// Pilot slots (the PC shell keeps the real files; these move a slot into / out of the live game state)
// ---------------------------------------------------------------------------------------------
#include <windows.h>
#include <stdio.h>
#ifdef RE_V10
#include <string.h>
#include <time.h>
#endif

#define g_SlotStaging      RE_GLOBAL(0x00647C08, ProfileProgress)     // scratch slot built by Save_StoreCurrent
#define g_MedalArray       RE_ARRAY(0x0070494C, u8)                   // [0x13] medal (0..3) per mission
#define g_ContinueMode     RE_GLOBAL(0x00704961, u8)
RE_VAR(0x00708638, void **, g_gameSvc);  // table of function pointers
RE_FUNC(0x004DCF42, s32, __cdecl, Game_SetSetting, (s32 category, s32 a, s32 b, s32 c, u32 value));
RE_FUNC(0x0059ED00, size_t, __cdecl, crt_strlen, (const char* s));
RE_FUNC(0x00584550, void, __fastcall, hal_MemCopy, (void* dst, const void* src, u32 n));
// 0043b145 calls through the Fett table (+0x18): cdecl (category, a, b, c, ptr); fills the slot from the pilot file
typedef s32(__cdecl* FettGetSettingFn)(s32, s32, s32, s32, void*);
void __cdecl Save_Commit(void);
u8 __cdecl HighScores_NextOwnerId(void);
void __cdecl Save_UnpackMedals(ProfileProgress* p, u8* out);
void __cdecl Save_PackMedals(ProfileProgress* p, const u8* medals);

// 0043b1c3: copy a slot into the in-memory slot array, mark it used and current, persist it
// (Game_SetSetting 6 = write this pilot's progress, 7 = save the roster).
void __cdecl Save_PutSlot(ProfileProgress* p, u8 slot)
{
    FE_ASSERT(slot < 11, "slot_id < MAX_SAVE_SLOT", "load_save.c", 0x1ef);
    if (p->missionsCompleted > 0x10)
        p->missionsCompleted = 0x10;
    if (p != &g_SaveSlots[slot])
        hal_MemCopy(&g_SaveSlots[slot], p, sizeof(ProfileProgress));
    g_SaveSlotUsedMask |= (u8)(1u << (slot & 0x1f));
    g_CurrentSaveSlot = slot;
    Save_Commit();
    Game_SetSetting(6, 6, 0, 0, (u32)Clami_ValueOfPointer(p));
    Game_SetSetting(7, 0, 0, 0, 0);
}
RE_HOOK(0x0043B1C3, Save_PutSlot);

// 0043b145: read a slot from the pilot file (through the Fett table), clamp missionsCompleted to 16.
ProfileProgress* __cdecl Save_GetSlot(u8 slot)
{
    ((FettGetSettingFn)g_gameSvc[6])(6, 6, 0, 0, &g_SaveSlots[slot]);
    FE_ASSERT(slot < 11, "slot_id < MAX_SAVE_SLOT", "load_save.c", 0x1cd);
    ProfileProgress* p = &g_SaveSlots[slot];
    if (p->missionsCompleted > 0x10)
        p->missionsCompleted = 0x10;
    return p;
}
RE_HOOK(0x0043B145, Save_GetSlot);

// 0043b062: build a ProfileProgress from the live game state (name, lives, highest level, cheat
// flags 10-23, owner id, packed medals, "date  time" stamp) in the staging slot and store it.
ProfileProgress* __cdecl Save_StoreCurrent(u8 slot)
{
    crt_strcpy(g_SlotStaging.pilotName, g_ProfileName);
    g_SlotStaging.rank = g_ProfileRank;
    g_SlotStaging.missionsCompleted = g_HighestLevel;
    g_SlotStaging.progressFlags = g_GameInfo.cheatFlags & CTRLF_PILOT;
    g_SlotStaging.highScoreId = g_ProfileOwnerId;
    Save_PackMedals(&g_SlotStaging, g_MedalArray);
#ifdef RE_V10
    char buf[16];
    _strdate(buf);
    crt_strcpy(g_SlotStaging.timestamp, buf);
    strcat(g_SlotStaging.timestamp, "  ");
    _strtime(buf);
    strcat(g_SlotStaging.timestamp, buf);
#else
    SYSTEMTIME now;
    char timeStr[20];
    char dateStr[20];
    GetLocalTime(&now);
    GetTimeFormatA(0x400, 0x80000000, &now, NULL, timeStr, 0x14);
    GetDateFormatA(0x400, 1, &now, NULL, dateStr, 0x14);
    sprintf(g_SlotStaging.timestamp, "%s  %s", dateStr, timeStr);
#endif
    Save_PutSlot(&g_SlotStaging, slot);
    return &g_SlotStaging;
}
RE_HOOK(0x0043B062, Save_StoreCurrent);

// 0043ad75: start a new pilot in `slot`: 3 lives, no progress, medals cleared, name (<= 20 chars).
void __cdecl Save_NewGame(const char* pilotName, u8 slot)
{
    Save_ResetLives();
    g_ProfileRank = 0;
    crt_strcpy(g_ProfileName, pilotName);
    FE_ASSERT(crt_strlen(pilotName) <= 0x14, "strlen(player_name) <= MAX_PLAYERNAME", "load_save.c", 0xf1);
    g_GameInfo.cheatFlags &= ~CTRLF_PILOT;
    g_HighestLevel = 0;
    memset(g_MedalArray, 0, 0x13);
    g_GameInfo.level = 0;
    g_GameInfo.saveSlot = slot;
    g_ContinueMode = 1;
    if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_ALL_POWERUPS))
        g_GameInfo.cheatFlags |= CTRLF_UPGRADES;
    g_ProfileOwnerId = HighScores_NextOwnerId();
    Save_StoreCurrent(slot);
}
RE_HOOK(0x0043AD75, Save_NewGame);

// 0043aeb8: make a stored slot the current pilot: lives, name, cheat flags 10-23, highest level
// (also the selected level), owner id, medals.
void __cdecl Save_LoadSlot(u8 slot)
{
    Save_ResetLives();
    ProfileProgress* p = &g_SaveSlots[slot];
    g_ProfileRank = p->rank;
    crt_strcpy(g_ProfileName, p->pilotName);
    g_GameInfo.cheatFlags = (g_GameInfo.cheatFlags & ~CTRLF_PILOT) | (p->progressFlags & CTRLF_PILOT);
    g_HighestLevel = p->missionsCompleted;
    g_GameInfo.level = p->missionsCompleted;
    g_ProfileOwnerId = p->highScoreId;
    g_GameInfo.saveSlot = slot;
    u8 medals[0x14];
    Save_UnpackMedals(p, medals);
    hal_MemCopy(g_MedalArray, medals, 0x13);
    g_ContinueMode = 1;
    if (g_ProgressWords[0] & CHEAT_BIT(CHEAT_ALL_POWERUPS))
        g_GameInfo.cheatFlags |= CTRLF_UPGRADES;
    if (g_CurrentSaveSlot != slot) {
        g_CurrentSaveSlot = slot;
        Save_Commit();
    }
}
RE_HOOK(0x0043AEB8, Save_LoadSlot);

// 0043b131 / 0043b13b: read back the used-slot mask and the current slot
u8 __cdecl Save_NoOp1(void)
{
    return g_SaveSlotUsedMask;
}
RE_HOOK(0x0043B131, Save_NoOp1);

u8 __cdecl Save_NoOp2(void)
{
    return g_CurrentSaveSlot;
}
RE_HOOK(0x0043B13B, Save_NoOp2);

RE_FUNC(0x004DBA0B, void, __cdecl, HighScores_Save, (void));
#define g_HighScoreRank RE_GLOBAL(0x00704254, u8)   // 1 + index of the current pilot's entry after an insert

// 0043b55f: record the current pilot's medal tally for `mission` in the high-score table. The
// score packs the number of bronze/silver/gold medals of the 19 missions (5 bits each). The
// pilot's own entry is replaced when there is one; otherwise the score goes in front of the
// first entry it ties or beats (the rest shift down, the last entry falls off). Then the table
// is bubble-sorted by HighScores_Rank, the pilot's rank noted and the table saved.
void __cdecl HighScores_Insert(u8 mission)
{
    g_HighScoreRank = 0;
    u8 count[4] = {0, 0, 0, 0};      // the original leaves count[0] uninitialised; it is never read
    for (s32 i = 0; i < 0x13; i++) {
        if (g_MedalArray[i] > 0)
            count[g_MedalArray[i]]++;
    }
    s32 score = count[1] | (count[2] << 5) | (count[3] << 10);

    s32 own = -1;
    for (s32 i = 0; i < 10; i++) {
        if (g_HighScoreTable[i].ownerId == g_ProfileOwnerId) {
            own = i;
            break;
        }
    }
    if (own != -1) {
        HighScores_Set((u8)own, (u16)score, mission);
    } else {
        for (s32 i = 0; i < 10; i++) {
            if (score < HighScores_Rank((u8)i))
                continue;
            for (s32 j = 8; j >= i; j--)
                g_HighScoreTable[j + 1] = g_HighScoreTable[j];
            HighScores_Set((u8)i, (u16)score, mission);
            break;
        }
    }
    for (s32 i = 0; i < 10; i++) {
        for (s32 j = i + 1; j < 10; j++) {
            if (HighScores_Rank((u8)i) < HighScores_Rank((u8)j)) {
                HighScoreRecord tmp = g_HighScoreTable[i];
                g_HighScoreTable[i] = g_HighScoreTable[j];
                g_HighScoreTable[j] = tmp;
            }
        }
    }
    g_HighScoreRank = 0;
    for (s32 i = 0; i < 10; i++) {
        if (g_HighScoreTable[i].ownerId == g_ProfileOwnerId) {
            g_HighScoreRank = (u8)(i + 1);
            break;
        }
    }
    HighScores_Save();
}
RE_HOOK(0x0043B55F, HighScores_Insert);

RE_FUNC(0x00586180, u8, __cdecl, gsys_PollInput, (void));
RE_FUNC(0x00573D40, u8, __cdecl, hal_IsRenderReady, (void));
RE_FUNC(0x0056A210, u32, __cdecl, hal_BeginFrame, (void));
RE_FUNC(0x0056D110, u32, __fastcall, hal_RenderView, (HalView* view));
RE_FUNC(0x0056E780, u32, __cdecl, hal_TerminateFrameDL, (void));
RE_FUNC(0x0056E7E0, u8, __cdecl, hal_EndFrame, (void));
RE_FUNC(0x00568550, void, __fastcall, hal_MtxIdentity, (HalMatrix* m));
RE_FUNC(0x0056EA70, u8, __fastcall, hal_SetBorderColor, (u8 r, u8 g, u8 b));
RE_FUNC(0x0043E41D, u8, __cdecl, Input_GetEnabled, (void));

// 0043ac40: boot: show black for 32 frames (empty 320x224 view, FOV 45), clear the settings
// block and GameInfo, reset the front-end flags, 8 more frames, then load the saved settings
void __cdecl LoadSave_Init(void)
{
    HalView view;
    memset(&view, 0, sizeof view);
    view.width = 0x140;
    view.height = 0xe0;
    view.centerX = 0xa0;
    view.centerY = 0x70;
    view.fovDeg = 45.0f;
    view.zNear = 0.5f;
    view.zFar = 10.0f;
    hal_MtxIdentity(&view.matrix);
    hal_SetBorderColor(0, 0, 0);
    for (u32 i = 0; i < 0x20; i++) {
        gsys_PollInput();
        hal_IsRenderReady();
        hal_BeginFrame();
        hal_RenderView(&view);
        hal_TerminateFrameDL();
        hal_EndFrame();
    }
    memset((void*)RE_ADDR(0x006477F0), 0, 0x414);
    GameInfo_Reset();
    RE_GLOBAL(0x007041E0, u8) = 0;      // g_FrontendActive
    RE_GLOBAL(0x007041CF, u8) = 0;
    RE_GLOBAL(0x00704200, u8) = 0;
    RE_GLOBAL(0x0070426C, u8) = 0;
    RE_GLOBAL(0x00704960, u8) = 1;
    RE_GLOBAL(0x00704961, u8) = 0;
    for (u32 i = 0; i < 8; i++) {
        gsys_PollInput();
        hal_IsRenderReady();
        hal_BeginFrame();
        hal_RenderView(&view);
        hal_TerminateFrameDL();
        hal_EndFrame();
    }
    g_InputLocked = (Input_GetEnabled() != 0) ? 0 : 1;
    Settings_Load();
}
RE_HOOK(0x0043AC40, LoadSave_Init);
