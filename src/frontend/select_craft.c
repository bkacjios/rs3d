// frontend/select_craft.c: the hangar (craft select) screen. Only helpers are ported so far;
// Hangar_Init/Run/Draw are still original.
// Original source path D:\Scoundrel\Code\RoguePC\src\frontend\select_craft.c.
#include "frontend/common.h"
#include "frontend/fonts.h"

#define g_HangarLabel      RE_GLOBAL(0x0064848C, FontFade*)  // mission name fade at the top of the screen
#define g_HangarLabelLevel RE_GLOBAL(0x0064839C, u8)         // variant shown in the label
#define g_HangarFadeScale  RE_GLOBAL(0x0064820C, f32)
#define g_HangarPool       RE_GLOBAL(0x00648158, LayerPool*)
#define g_HangarEntryCount RE_GLOBAL(0x00648210, u16)
#define g_HangarEntries    RE_GLOBAL(0x006482FC, u8*)        // 0x260 bytes per entry
#define g_HangarParseBuf   ((char*)0x00648130)
#define g_LabelColour      ((u8*)0x005F1C04)

RE_FUNC(0x004472C4, char*, __cdecl, Bridge_FormatLevelName, (u8 level, u8 variant));
RE_FUNC(0x00592E45, void, __cdecl, sndSilence, (void));
RE_FUNC(0x00593788, u8, __cdecl, sndIsIdle, (void));
RE_FUNC(0x0056E7C0, void, __cdecl, hal_BackendEndScene, (void));
RE_FUNC(0x0048B0D8, s32, __cdecl, Speech_Shutdown, (void));
RE_FUNC(0x004289F1, void, __cdecl, Fade_End, (LayerPool* pool));

// 00441360: text of a label after its first character, up to a '#' or '*' (shared buffer)
char* __cdecl Hangar_ParseLabel(const char* s)
{
    s32 n = 0;
    for (s32 i = 1; s[i] != '\0' && s[i] != '#' && s[i] != '*'; i++)
        g_HangarParseBuf[n++] = s[i];
    g_HangarParseBuf[n] = '\0';
    return g_HangarParseBuf;
}
RE_HOOK(0x00441360, Hangar_ParseLabel);

// 00443015: append a model entry; its index is stored in *outId
void __cdecl Hangar_AddEntry(u16* outId, u32 model, u16 flags)
{
    *outId = g_HangarEntryCount;
    *(u32*)(g_HangarEntries + (u32)g_HangarEntryCount * 0x260) = model;
    *(u16*)(g_HangarEntries + (u32)g_HangarEntryCount * 0x260 + 0x40) = flags;
    g_HangarEntryCount++;
}
RE_HOOK(0x00443015, Hangar_AddEntry);

// 004435e3: silence, wait for the sound hardware to drain, end the scene, drop the fade
void __cdecl Hangar_Shutdown(void)
{
    sndSilence();
    while (!sndIsIdle())
        ;
    hal_BackendEndScene();
    Fade_End(g_HangarPool);
    Speech_Shutdown();
}
RE_HOOK(0x004435E3, Hangar_Shutdown);

// 00446f39: set byte +0x27 of every 0x28-byte entry of a list (entries at +8, count at +0xc)
void __cdecl Hangar_SetEntryFlag(u8* list, u8 flag)
{
    u8* e = *(u8**)(list + 8);
    for (u32 i = 0; i < *(u32*)(list + 0xc); i++) {
        e[0x27] = flag;
        e += 0x28;
    }
}
RE_HOOK(0x00446F39, Hangar_SetEntryFlag);

// 004470b1: camera position and target (3 floats each), reset of the transition state
void __cdecl Hangar_SetCamera(const u32* pos, const u32* target)
{
    RE_GLOBAL(0x006484B4, u32) = 0;
    RE_GLOBAL(0x00648154, u32) = 0;
    RE_GLOBAL(0x006481E0, u32) = pos[0];
    RE_GLOBAL(0x006481E4, u32) = pos[1];
    RE_GLOBAL(0x006481E8, u32) = pos[2];
    RE_GLOBAL(0x006482D8, u32) = target[0];
    RE_GLOBAL(0x006482DC, u32) = target[1];
    RE_GLOBAL(0x006482E0, u32) = target[2];
}
RE_HOOK(0x004470B1, Hangar_SetCamera);

// 0044720a: create the mission-name label (font 2, layers 1 and 2)
void __cdecl Hangar_CreateLabel(u8 level, u8 variant)
{
    char* text = Bridge_FormatLevelName(level, variant);
    g_HangarLabel = FontFade_Create(2, text, 0x10, 1, -0x140, 0x97);
    Font_SetLayerColour(2, 1, g_LabelColour);
    Font_SetLayerColour(2, 2, g_LabelColour);
    g_HangarLabelLevel = variant;
}
RE_HOOK(0x0044720A, Hangar_CreateLabel);

// 00447268: change the label text when the variant changed, then advance its fade
void __cdecl Hangar_SetLabel(u8 level, s8 variant, f32 dt)
{
    if ((u8)variant != g_HangarLabelLevel) {
        FontFade_SetText(g_HangarLabel, Bridge_FormatLevelName(level, (u8)variant));
        g_HangarLabelLevel = (u8)variant;
    }
    FontFade_Update(g_HangarLabel, g_HangarFadeScale, dt);
}
RE_HOOK(0x00447268, Hangar_SetLabel);
