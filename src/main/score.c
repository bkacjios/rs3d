// score.c (funcmap: 0x0047a310..0x0047f124): the HUD object (Hud_*): overlay sprites, cockpit
// screen text, health colours, screen wipes and the in-game pause menu with the spinning logo.
// Decompiled from ROGUE SQUADRON.EXE v1.0 and checked against the disassembly.
#include <stddef.h>
#include <stdio.h>
#include "re/hook.h"
#include "main/viewport.h"
#include "frontend/menu_keys.h"
#include "main/object.h"
#include "main/sim.h"            // Obj_Create, msg_SendToList, List_Insert, Frame_*
#include "craft/craft_obj.h"      // Model_CreateInst/FreeInst, g_LoopFlags, Glow_MapCanopy
#include "craft/craft_anim.h"     // hal_MtxAddTranslation
#include "craft/cockpit_view.h"   // Cockpit_FindNamed
#include "main/renderfx.h"       // ParticleEmitterParams
#ifdef RE_ENHANCEMENTS
#include <string.h>
#include "pc/option_pages.h"     // master volume
#include "main/game.h"
#include "vr/vr.h"
#endif

// The two lights of the logo canopy, linked
RE_VAR(0x005FA4C0, HalLight[2], g_LogoLights);
RE_VAR_DATA(0x005FA4C0, 0xb0, HalLight[2], g_LogoLights, {
    { .next = &g_LogoLights[1], .type = HALLIGHT_DIRECTIONAL, .worldDir = { 0.0f, 0.0f, 1.0f }, .color = { 0.25f, 0.25f, 0.25f } },
    { .prev = &g_LogoLights[0], .type = HALLIGHT_DIRECTIONAL, .worldDir = { -0.5f, 0.5f, 4.0f }, .color = { 1.0f, 1.0f, 1.0f }, .range = 10.0f },
});

typedef struct Radar Radar;     // radar.c
Radar* __cdecl Radar_Load(HalNode** outNode, HalMatrix** outMtx);
u8 __cdecl Radar_IsEnabled(Radar* r);
void __cdecl Radar_FadeIn(Radar* r, f32 dt);
void __cdecl Radar_Update(Radar* r, f32 dt);
u8 __cdecl Secondary_GetAmmo(void);                                 // xwing.c
f32 __cdecl Player_GetHealthFraction(s32 player);
ModelNamedObj* __cdecl Model_FindNamed2C(ModelInst* inst, char* name);       // object.c

RE_FUNC(0x0059EC10, char*, __cdecl, score_strcpy, (char* dst, const char* src));
RE_FUNC(0x0059E470, int, __cdecl, score_sprintf, (char* dst, const char* fmt, ...));
RE_FUNC(0x00587390, s32, __stdcall, gsys_ResourceExists, (s32 group, char* name));
RE_FUNC(0x00474B52, void, __cdecl, Particle_InitParams, (ParticleEmitterParams* p, void* frame, s32 unused));
RE_FUNC(0x00473344, u16, __cdecl, Particle_CreateEmitter, (ParticleEmitterParams* params));
RE_FUNC(0x00473404, void, __cdecl, Particle_AttachEmitter, (u16 id, u16 objId, f32* offset, f32 velInherit));
RE_FUNC(0x004778B0, void, __cdecl, Radar_Reset, (void));
RE_FUNC(0x0046CA7A, s16, __cdecl, hud_ScreenWidth, (void));                       // App_GetScreenWidth
RE_FUNC(0x0046CA85, s16, __cdecl, hud_ScreenHeight, (void));                      // App_GetScreenHeight
RE_FUNC(0x004D9D56, u32, __cdecl, hud_CraftType, (s32 player));                   // Player_GetCraftType
RE_FUNC(0x0043E4D2, u32, __cdecl, hud_ReadPad, (u8 player));                      // Input_ReadPlayer
RE_FUNC(0x0046C343, u16, __cdecl, hud_LoadTexture, (const char* res, const char* tex, u16 flags));  // Texture_LoadResource
RE_FUNC(0x0046C416, u16*, __cdecl, hud_LoadTextureSet, (const char* res, const char* fmt, u16* ids, u16 flags, s32 shareEvery));  // Texture_LoadSet
RE_FUNC(0x0046C68D, void, __cdecl, hud_LoadTextureStrip, (const char* res, const char* base, u16 frameH, u16* ids, s32 maxFrames, u16 flags));  // Texture_LoadStrip
RE_FUNC(0x0046FA6C, void*, __cdecl, hud_LoadPackage, (const char* path, void* mask, u32 flags, u32 size));  // Model_LoadPackage
RE_FUNC(0x00471D89, void, __cdecl, hud_SetDrawFlags, (ModelInst* inst, void* objList, u32 set, u32 clear));  // Model_SetDrawFlags
RE_FUNC(0x00434518, void, __cdecl, hud_FontLayout, (u16 font, HudSprite* l, u32 maxLen, char* text, s16 x, s16 y));  // Font_Layout
RE_FUNC(0x0048CD2A, char*, __cdecl, hud_Text, (s32 index));                       // TextRes_GetString
RE_FUNC(0x0048BB10, s32, __cdecl, hud_SpeechCurrent, (f32* timeLeft));            // Speech_GetCurrent
RE_FUNC(0x0048B5C5, void, __cdecl, hud_SpeechQueueFront, (s16 id, u8 volume, f32 delay, u16 flags));  // Speech_QueueFront
RE_FUNC(0x004DA4D6, void, __cdecl, hud_ShellSettingsStore, (void));               // Shell_SettingsStore
RE_FUNC(0x0043BAA8, void, __cdecl, hud_SettingsStore, (void));                    // Settings_Store
RE_FUNC(0x0043BD11, void, __cdecl, hud_ApplyAudio, (void));                       // Settings_ApplyAudio
RE_FUNC(0x0058EEBC, void, __fastcall, hud_FXAssignVolGroup, (u16 fxId, u8 group));   // sndFXAssignVolGroup2FX, ret 0
RE_FUNC(0x005933DA, void, __fastcall, hud_Volume, (u8 vol, u16 timeMs, u8 group));  // sndVolume, ret 4
RE_FUNC(0x0058EE59, u32, __fastcall, hud_FXStart, (u16 fxId, u8 vol, u8 pan));      // sndFXStart, ret 4
RE_FUNC(0x005685B0, void, __thiscall, hud_MtxSetTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));  // ret 0xc
RE_FUNC(0x0056E960, u8, __fastcall, hud_ClearObjectViewFlags, (HalObject* obj));     // ret 0

#define g_HudVariant        RE_GLOBAL(0x00704FE0, s16)   // digit for Hud_ResolveName ("0name")
#define g_HudObj            RE_GLOBAL(0x0064BA60, u16)   // the HUD object's id
#define g_WipeColour        RE_ARRAY(0x00704CBC, u8)     // [4] Hud_StartWipe colour; [3] != 0: wipe out
#define g_HudAlpha          RE_GLOBAL(0x00704CC0, f32)   // overlay alpha, 0 while paused
#define g_LevelGoalSlots    ((u8*)RE_ADDR(0x005FA218))            // [level][4] goal text ids, 0 = none
#define g_LevelGoalSpeech   ((u8*)RE_ADDR(0x005FA268))            // [level][4] goal speech - 0x2c0, 0xff = none
#define Hud_CraftName(type) ((const char*)RE_IMAGE_PTR(RE_IMAGE(0x005FA190, u32)[type]))   // per craft type, "ov/..." icon
#define Hud_SecName(icon)   ((const char*)RE_IMAGE_PTR(RE_IMAGE(0x005FA1B8, u32)[icon]))   // per secondary icon, "%s" of "ov/ov_2_%s"
#define g_HudSecLvColour    ((u32*)RE_ADDR(0x005FA1C8))           // per upgrade level
#define g_HudSecColour      ((u32*)RE_ADDR(0x005FA1D8))           // per upgrade level
#define g_HudHealthPal      ((u8(*)[8])RE_ADDR(0x005FA1E8))       // [0] crash grace, [1..4] full to empty; 2 RGBA
#define g_HudMenuAudio      ((HudMenuItem*)RE_ADDR(0x005FA388))   // menu 2; [17] is the speech volume row
#define g_LogoDir           RE_GLOBAL(0x005FA530, HalVec3)
RE_VAR(0x00704CC8, u32 *, particle_colors);

#define HUD_PI 3.14159274f      // f32 constant 0x5c0598

// Cockpit screen polygon (0x48 bytes) filled by Hud_SetupFace from a 4-vertex cockpit mesh;
// +0x20.. is the HalMesh polygon record (the mesh's polys point here).
typedef struct HudFace {
    u8   unk_00[0x20];
    u32  flags;             // +0x20 0x100 hidden (Hud_SetText id 0xffff), 0x180, 2 (flag arg)
    u32  header;            // +0x24 0x0a0c9005: 10 dwords
    u32  material;          // +0x28 id << 16
    u16  vtx[4];            // +0x2c corners: top left, top right, bottom right, bottom left
    u16  uv[4][2];          // +0x34
    u32  rgba;              // +0x44
} HudFace;

// Hud.menuState
enum {
    PAUSEMENU_CLOSED  = 0,
    PAUSEMENU_OPENING = 1,              // fades in
    PAUSEMENU_CLOSING = 2,
    PAUSEMENU_OPEN    = 3
};

// Pause menu row (8 bytes; tables at 0x5fa2c0.., ended by flags 0xffff).
typedef struct HudMenuItem {
    u32  flags;             // 1 selectable, 2/4/8 toggles bit `arg` of g_LoopFlags / the player's
                            // control flags / g_GameInfo.flags, 0x10 goal `text`, 0x20 opens menu `arg`,
                            // 0x40 resume, 0x80 quit, 0x100 inverted toggle, 0x200 volume `arg`,
                            // 0x400 two-line header, 0x800 volume bar (arg 0) or its frame,
                            // 0x1000 gap of `text` half lines, 0x4000 dim, 0x8000 white,
                            // 0x10000 restart
    s16  text;              // +4 TextRes index (goal number for 0x10, volume for 0x800)
    s16  arg;               // +6
} HudMenuItem;
enum {
    HUDMENU_SELECT      = 0x00001,
    HUDMENU_LOOP_BIT    = 0x00002,      // toggles bit `arg` of g_LoopFlags
    HUDMENU_CTRL_BIT    = 0x00004,      // ... of the player's control flags
    HUDMENU_GAME_BIT    = 0x00008,      // ... of g_GameInfo.flags
    HUDMENU_TOGGLE      = HUDMENU_LOOP_BIT | HUDMENU_CTRL_BIT | HUDMENU_GAME_BIT,
    HUDMENU_GOAL        = 0x00010,
    HUDMENU_SUBMENU     = 0x00020,      // opens menu `arg`
    HUDMENU_RESUME      = 0x00040,
    HUDMENU_QUIT        = 0x00080,
    HUDMENU_INVERTED    = 0x00100,      // the toggle reads "on" while the bit is clear
    HUDMENU_VOLUME      = 0x00200,      // changes volume `arg`
    HUDMENU_HEADER      = 0x00400,      // two lines
    HUDMENU_VOLUME_BAR  = 0x00800,      // the bar (arg 0) or its frame
    HUDMENU_GAP         = 0x01000,
    HUDMENU_DIM         = 0x04000,
    HUDMENU_WHITE       = 0x08000,
    HUDMENU_COLOUR      = 0x0e000,      // both, and 0x2000: no use known
    HUDMENU_RESTART     = 0x10000
};

// HudSprite fields as the HUD uses them (Font_Layout fills the same three).
#define SPR_COLS(s)   ((s)->cols)                 // tiles across (glyph count for text)
#define SPR_ROWS(s)   ((s)->rows)
#define SPR_POS(s)    ((s16(*)[2])(s)->positions)      // per tile {x, y} offset, pixels

// HUD object variables (0xf64 bytes, GameObj.data).
typedef struct Hud {
    u16  radarTex[4];       // +0x000 "ov/radar" set
    u16  playerIdTex;       // +0x008
    u8   unk_00a[4];
    u16  craftTex;          // +0x00e craft icon (sprites 2, 3)
    u16  secTex;            // +0x010 secondary icon (sprite 5)
    u16  secLevelTex;       // +0x012 upgrade level (sprite 6)
    u16  ammoTex[2];        // +0x014 ammo digits (sprite 4)
    u16  font[16];          // +0x018 "o_fn" digits
    u16  wipeTex[2];        // +0x038 "ov/ov_wb" plain, "ov/ov_wp" with a soft left edge
    HudSprite spr[9];       // +0x03c 0 wipe, 1 lives, 2 3 craft, 4 ammo, 5 secondary, 6 level,
                            //        7 radar frame, 8 player id
    s16  ammoPos[2][2];     // +0x1ec
    s16  radarPos[4][2];    // +0x1f4
    u8   colour[9][4];      // +0x204 per sprite; alpha is scaled by g_HudAlpha
    u16  introTime;         // +0x228 8.8 seconds; lives digit fade in/out, 0xffff done
    u8   unk_22a[2];
    HalNode* radarNode;     // +0x22c
    Radar* radar;           // +0x230
    s32  player;            // +0x234
    f32  pulse;             // +0x238 low health blink phase
    f32  flash;             // +0x23c damage flash, 1 -> 0
    f32  lastHealth;        // +0x240
    f32  unk_244;           // +0x244 1.0
    f32  wipeRate;          // +0x248
    f32  wipe;              // +0x24c 1 -> 0
    ModelInst* logo;        // +0x250 "r_logo_ref"
    ModelNamedObj* logoWnd;    // +0x254 "wnd_a"
    u8   menuState;         // +0x258 PAUSEMENU_CLOSED .. PAUSEMENU_OPEN
    u8   unk_259[3];
    f32  menuFade;          // +0x25c 0..1
    f32  logoSpin;          // +0x260
    HudSprite menuSpr[16];  // +0x264 one per row
    u16  menuTex[300];      // +0x564 glyphs of all rows
    u16  savedLatch[3];     // +0x7bc g_CtrlLatches while the menu is open
    u8   goalSpeech;        // +0x7c2 next goal to read out
    u8   speakingGoal;      // +0x7c3 0xff none
    s16  menuPos[300][2];   // +0x7c4
    HalNode menuNode;       // +0xc74 dark backdrop quad
    HalObject menuObj;      // +0xcc0
    HalMesh menuMesh;       // +0xd04
    u32  menuPoly[2];       // +0xd14
    u32  menuMaterial;      // +0xd1c
    u16  menuIdx[4];        // +0xd20
    u8   menuRgba[4];       // +0xd28
    s16  menuVerts[4][4];   // +0xd2c
    s16  cursor;            // +0xd4c selectable row
    u8   menuId;            // +0xd4e
    u8   inputLatch;        // +0xd4f
    u8   saveDelay;         // +0xd50 frames to Settings_Store (menu 0)
    u8   unk_d51[3];
    f32  blink;             // +0xd54 cursor blink phase
    f32  time;              // +0xd58 logo wobble
    f32  repeat;            // +0xd5c up/down repeat delay
    f32  unk_d60;           // +0xd60 counts down, unused
    f32  speechTimer;       // +0xd64
    HudFace faces[7];       // +0xd68 cockpit text: sy, n0, n1, n3, li, sh, kr
    u8   hasCockpit;        // +0xf60
    u8   secIcon;           // +0xf61
    u8   secLevel;          // +0xf62
    u8   wipeRand;          // +0xf63
} Hud;
_Static_assert(sizeof(HudFace) == 0x48, "HudFace");
// The sprites hold ordinary pointers: only a 32-bit build has the original's offsets.
#define HUD_LAYOUT(cond) _Static_assert(sizeof(void*) != 4 || (cond), #cond)
HUD_LAYOUT(offsetof(Hud, spr) == 0x3c);
HUD_LAYOUT(offsetof(Hud, colour) == 0x204);
HUD_LAYOUT(offsetof(Hud, radarNode) == 0x22c);
HUD_LAYOUT(offsetof(Hud, menuSpr) == 0x264);
HUD_LAYOUT(offsetof(Hud, savedLatch) == 0x7bc);
HUD_LAYOUT(offsetof(Hud, menuNode) == 0xc74);
HUD_LAYOUT(offsetof(Hud, menuObj) == 0xcc0);
HUD_LAYOUT(offsetof(Hud, menuPoly) == 0xd14);
HUD_LAYOUT(offsetof(Hud, cursor) == 0xd4c);
HUD_LAYOUT(offsetof(Hud, blink) == 0xd54);
HUD_LAYOUT(offsetof(Hud, faces) == 0xd68);
HUD_LAYOUT(sizeof(Hud) == 0xf64);

enum { FACE_SY, FACE_N0, FACE_N1, FACE_N3, FACE_LI, FACE_SH, FACE_KR };

enum {  // flags of Hud_Layout: not scaled with the size of the screen
    HUDLAY_OWN_SCALE = 1,
    HUDLAY_OWN_PLACE = 2        // nothing passes it
};
void __cdecl Hud_Layout(Hud* h, s32 slot, u16* tex, s16 (*pos)[2], s16 x, s16 y, f32 scale, u32 flags);
void __cdecl Hud_SetupFace(HudFace* face, ModelNamedObj* snode, s8 flag);
void __cdecl Hud_SetText(void* item, u16 id, void* arg);
void __cdecl Hud_DrawHealth(Hud* h, f32 dt);
void __cdecl Hud_UpdateTimers(Hud* h);
enum {  // Hud_PauseInput
    PAUSEIN_UP     = 0,
    PAUSEIN_DOWN   = 1,
    PAUSEIN_LEFT   = 2,
    PAUSEIN_RIGHT  = 3,
    PAUSEIN_BACK   = 4,         // pad button only
    PAUSEIN_NONE   = 5,         // never down
    PAUSEIN_SELECT = 6          // the fire action or a pad button
};
u8 __cdecl Hud_PauseInput(s32 player, s32 which);
void __cdecl Hud_UpdateMenu(Hud* h, f32 dt);
void __cdecl Hud_Draw(DrawMsgArgs* args, Hud* h);

// Pushes a sprite on the front of the view's list.
static inline void Hud_PushSprite(HalView* view, HudSprite* s)
{
    s->next = view->bitmaps;
    if (s->next != NULL)
        s->next->prev = s;
    s->prev = NULL;
    view->bitmaps = s;
}

// Pushes a scene node on the front of a list.
static inline void Hud_PushNode(HalNode** head, void* node)
{
    HalNode* n = node;
    n->next = *head;
    if (n->next != NULL)
        n->next->prev = n;
    n->prev = NULL;
    *head = n;
}

#ifdef RE_ENHANCEMENTS
// The audio menu (2) has a master volume above the other three. Its table is the original's with five rows more; they do not
// fit into Hud.menuSpr, so the sprites of all menus are here.
enum { AUDIO_ROWS = 21, MASTER_ROWS = 5, MASTER_AT = 2, VOLUME_MASTER = 3, TEXT_MASTER = 0x7fff };
static HudSprite s_menuSpr[20];
#define MENU_SPR(h) s_menuSpr

static HudMenuItem* Hud_AudioItems(void)
{
    static const HudMenuItem master[MASTER_ROWS] = {
        {0x4201, TEXT_MASTER, VOLUME_MASTER}, {0x4400, VOLUME_MASTER, 0}, {0x4800, VOLUME_MASTER, 0},
        {0x4800, VOLUME_MASTER, 1}, {0x1000, 1, 0}};
    static HudMenuItem items[AUDIO_ROWS + MASTER_ROWS];
    // Copied each time: Hud_Draw changes a row of the original.
    memcpy(items, g_HudMenuAudio, MASTER_AT * sizeof *items);
    memcpy(items + MASTER_AT, master, sizeof master);
    memcpy(items + MASTER_AT + MASTER_ROWS, g_HudMenuAudio + MASTER_AT, (AUDIO_ROWS - MASTER_AT) * sizeof *items);
    return items;
}
#else
#define MENU_SPR(h) ((h)->menuSpr)
#endif

#ifdef RE_ENHANCEMENTS
// The HUD digits' size: the screen's height over 480, never below the original's 1.
static f32 Hud_DigitScale(void)
{
    const f32 s = (f32)(u16)hud_ScreenHeight() / 480.0f;
    return s > 1.0f ? s : 1.0f;
}
#endif

static char* Hud_RowText(s32 text)
{
#ifdef RE_ENHANCEMENTS
    if (text == TEXT_MASTER)
        return (char*)"MASTER VOLUME";
#endif
    return hud_Text(text);
}

static s32 Hud_RowVolume(s32 which)
{
#ifdef RE_ENHANCEMENTS
    if (which == VOLUME_MASTER)
        return option_MasterVolume();
#endif
    return g_GameInfo.volume[which == 0 ? 0 : which == 1 ? 1 : 2];
}

static inline HudMenuItem* Hud_MenuItems(s32 id)
{
    if (id == 0)
        return (HudMenuItem*)RE_ADDR(0x005FA2C0);
    if (id == 1)
        return (HudMenuItem*)RE_ADDR(0x005FA330);
#ifdef RE_ENHANCEMENTS
    if (id == 2)
        return Hud_AudioItems();
#endif
    if (id == 2)
        return (HudMenuItem*)RE_ADDR(0x005FA388);
    if (id == 3)
        return (HudMenuItem*)RE_ADDR(0x005FA430);
    return (HudMenuItem*)RE_ADDR(0x005FA478);
}

// 0x0047a310: copies src (if any) to out, then replaces the first character of the file name
// (after the last '/') with the digit '0' + n. Returns 1 if that resource exists in the level
// group; otherwise restores the character and returns 0.
u8 __cdecl Hud_ResolveName(char* out, char* src, s8 n)
{
    if (src != NULL)
        score_strcpy(out, src);
    char* name = out;
    for (s32 i = 0; out[i] != 0; i++) {
        if (out[i] == '/')
            name = &out[i + 1];
    }
    char saved = *name;
    *name = (char)(n + '0');
    if (gsys_ResourceExists(g_LevelResGroup, out) != 1) {
        *name = saved;
        return 0;
    }
    return 1;
}
RE_HOOK(0x0047A310, Hud_ResolveName);

// 0x0047a3ab: turns the 4-vertex cockpit mesh *obj into a screen for HUD text: no display list
// cache, no z test, and its single polygon is replaced by face (corners sorted by screen
// position, full texture). flag adds polygon flag 2.
void __cdecl Hud_SetupFace(HudFace* face, ModelNamedObj* snode, s8 flag)
{
    if (snode->fn->numVerts != 4)
        Assert_Fail("snode->fn->vertex_num==4", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\score.c", 0x1eb);
    snode->fn->flags &= ~HALOBJ_CACHE;
    snode->fn->flags |= HALOBJ_NOZTEST;
    face->flags = HALPOLY_TEXTURED | HALPOLY_QUAD;
    face->header = 0x0a0c9005;
    face->material = 0;
    s16 (*v)[4] = snode->fn->verts;   // x, y, z, pad
    s32 best = 0;
    for (u32 i = 1; i < 4; i++) {           // top left: smallest x and y
        if (v[i][0] <= v[best][0] && v[i][1] <= v[best][1])
            best = i;
    }
    face->vtx[0] = (u16)best;
    best = 0;
    for (u32 i = 1; i < 4; i++) {           // largest x, smallest y
        if (v[i][0] >= v[best][0] && v[i][1] <= v[best][1])
            best = i;
    }
    face->vtx[1] = (u16)best;
    best = 0;
    for (u32 i = 1; i < 4; i++) {           // largest x and y
        if (v[i][0] >= v[best][0] && v[i][1] >= v[best][1])
            best = i;
    }
    face->vtx[2] = (u16)best;
    best = 0;
    for (u32 i = 1; i < 4; i++) {           // smallest x, largest y
        if (v[i][0] <= v[best][0] && v[i][1] >= v[best][1])
            best = i;
    }
    face->vtx[3] = (u16)best;
    face->uv[0][0] = 0;
    face->uv[0][1] = 0;
    face->uv[1][0] = 0x1000;
    face->uv[1][1] = 0;
    face->uv[2][0] = 0x1000;
    face->uv[2][1] = 0x1000;
    face->uv[3][0] = 0;
    face->uv[3][1] = 0x1000;
    face->flags |= HALPOLY_ONE_SIDED | HALPOLY_SKIP;
    if (flag)
        face->flags |= HALPOLY_TRANSLUCENT;
    HalMesh* mesh = snode->fn->prims;
    if (mesh->numPolys != 1)
        Assert_Fail("snode->fn->list.face->face_num==1", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\score.c", 0x22a);
    mesh->polys = &face->flags;
}
RE_HOOK(0x0047A3AB, Hud_SetupFace);

// 0x0047a664: sets the material of a HUD sprite polygon (hidden with flag 0x100 when id is
// 0xffff) and copies its 4-byte colour.
void __cdecl Hud_SetText(void* item, u16 id, void* arg)
{
    HudFace* p = item;
    if (id != HAL_MATERR) {
        p->material = (u32)id << 16;
        p->flags &= ~HALPOLY_SKIP;
        p->rgba = *(u32*)arg;
    } else {
        p->flags |= HALPOLY_SKIP;
    }
}
RE_HOOK(0x0047A664, Hud_SetText);

// Loads "ov/..." resources named after the HUD variant; returns Hud_ResolveName's result.
static inline u8 Hud_Resolve(char* buf, char* src)
{
    return Hud_ResolveName(buf, src, (s8)g_HudVariant);
}

// Shows sprite slot of the HUD on the cockpit screen face (hidden when hide).
static inline void Hud_FaceText(Hud* h, s32 face, s32 slot, s32 glyph, s32 hide)
{
    Hud_SetText(&h->faces[face], hide ? HAL_MATERR : h->spr[slot].tiles[glyph], h->colour[slot]);
}

#ifdef RE_ENHANCEMENTS
#include "craft/tie_variants.h"
#include "craft/slave1.h"
#include "frontend/tie_blueprints.h"
RE_FUNC(0x00469116, void*, __cdecl, hud_DataLoad, (const char* name));
RE_FUNC(0x0046C2D0, void, __cdecl, Bitmap_Relocate, (void* header, s32 base));
RE_FUNC(0x005698B0, u32, __fastcall, hud_MaterialCreateAuto, (HalMaterial* tmpl, HalTexInfo* tex, u32 reset));

// The shield icon of a ship the original has none for (tie_variants.h): its blueprint of the level select, made smaller and put in
// the craft's icon `res` (4 bits of intensity, 4 of alpha), as the original's icons are their blueprints made smaller.
static u16 Hud_LoadTieIcon(const char* res, u32 variant)
{
    static const f32 size[4][2] = {{0.70f, 0.75f}, {0.84f, 0.69f}, {0.80f, 0.77f}, {0.80f, 0.87f}};     // of the icon's width and height
    if (variant == TIEV_INTERCEPTOR || (variant >= TIEV_MOD_FIRST && variant - TIEV_MOD_FIRST >= modship_Count()))
        return hud_LoadTexture(res, NULL, 0);
    const f32* fit = variant >= TIEV_MOD_FIRST ? modship_Get(variant - TIEV_MOD_FIRST)->shieldSize : size[variant - TIEV_FIGHTER];
    // a mod may have another picture for the shield
    const ModShip* mod = variant >= TIEV_MOD_FIRST ? modship_Get(variant - TIEV_MOD_FIRST) : NULL;
    const char (*own)[MOD_ICON_W + 1] = mod && mod->hasShieldIcon ? (const char (*)[MOD_ICON_W + 1])mod->shieldIcon : NULL;
    BitmapRes* data = hud_DataLoad(res);
    if (data == NULL)
        return hud_LoadTexture(res, NULL, 0);
    HalTexInfo info;
    HalTexInfo* tex = BITMAP_OPEN(&data->tex, &info);
    HalMaterial mat = {.flags = HALMATF_TEXTURED, .scaleU = 0.2f, .scaleV = 1.0f, .unk_10 = 1};     // as Texture_LoadResource
    if ((tex->flags & (HALTEXF_KIND_MASK | HALTEXF_ALPHA)) == (HALTEX_I4 | HALTEXF_ALPHA)) {
        const f32 w = tex->width, h = tex->height, dx = TIE_BLUEPRINT_W / (w * fit[0]), dy = TIE_BLUEPRINT_H / (h * fit[1]);
        for (u32 y = 0; y < tex->height; y++) {
            for (u32 x = 0; x < tex->width; x++) {
                const f32 u = ((f32)x - w * 0.5f) * dx + TIE_BLUEPRINT_W * 0.5f, v = ((f32)y - h * 0.5f) * dy + TIE_BLUEPRINT_H * 0.5f;
                f32 sum = 0.0f;
                u32 solid = 0;
                for (u32 k = 0; k < 64; k++) {          // the middle of 8 x 8 parts of the texel
                    const f32 px = u + ((f32)(k & 7) + 0.5f) * 0.125f * dx, py = v + ((f32)(k >> 3) + 0.5f) * 0.125f * dy;
                    if (px < 0.0f || py < 0.0f || px >= TIE_BLUEPRINT_W || py >= TIE_BLUEPRINT_H)
                        continue;
                    const char c = (own ? own[(u32)py] : tie_BlueprintRow(variant, (u32)py))[(u32)px];
                    if (c == '.')
                        continue;
                    solid++;
                    sum += (f32)(c <= '9' ? c - '0' : c - 'a' + 10);
                }
                const u8 grey = solid ? (u8)(sum / (f32)solid + 0.5f) : 0;
                tex->mip[0][y * tex->width + x] = (u8)(grey << 4 | (solid * 15 + 32) / 64);
            }
        }
        snprintf(mat.name, sizeof mat.name, "%s", variant == SHIP_ID_SLAVE1 ? "s1_icon" : tie_VariantInfo(variant)->model);
        tex->name = mat.name;
    } else {
        snprintf(mat.name, sizeof mat.name, "%.15s", tex->name);
    }
    const u16 id = (u16)hud_MaterialCreateAuto(&mat, tex, 0);
    gsys_free(data);
    return id;
}
#endif

// HUD message 1: creates the variables, sprites, cockpit screens and the pause menu logo.
static void Hud_Init(GameObj* obj)
{
    char name[20];
    HalMatrix* mtx;
    Hud* sv = gsys_malloc(sizeof(Hud), 0);
    obj->data = sv;
    if (sv == NULL)
        Assert_Fail("sv != NULL", "D:\\Scoundrel\\Code\\RoguePC\\src\\main\\score.c", 0x258);
    Hud_Layout(sv, 0, &sv->wipeTex[1], NULL, 0, 0, 2.0f, 0);
    sv->spr[0].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    g_WipeColour[3] = 0;
    g_WipeColour[2] = g_WipeColour[3];
    g_WipeColour[1] = g_WipeColour[2];
    g_WipeColour[0] = g_WipeColour[1];
    sv->wipe = 0.0f;
    sv->wipeRate = 0.0f;

    u8 found = Hud_Resolve(name, "ov/radar");
    hud_LoadTextureSet(name, NULL, sv->radarTex, 0, 0);
    if (found) {
        Hud_Layout(sv, 7, sv->radarTex, sv->radarPos, 0xa6, -0xdd, 1.0f, HUDLAY_OWN_SCALE);
        SPR_ROWS(&sv->spr[7]) = 4;
    } else {
        Hud_Layout(sv, 7, sv->radarTex, NULL, 0xa6, -0xdd, 1.0f, 0);
    }
    for (s32 i = 0; i < 4; i++) {
        sv->radarPos[i][0] = 0;
        sv->radarPos[i][1] = (s16)(i << 5);
    }
    sv->spr[7].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    sv->colour[7][0] = 0xbe;
    sv->colour[7][1] = 5;
    sv->colour[7][2] = 0;

    Hud_Layout(sv, 8, &sv->playerIdTex, NULL, 0xe4, -0x9d, 2.0f, 0);
    sv->playerIdTex = hud_LoadTexture("ov/ov_player_id", NULL, 0);
    sv->spr[8].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    sv->colour[8][0] = 0x1f;
    sv->colour[8][1] = 0xa5;
    sv->colour[8][2] = 0xc;

    sv->radar = Radar_Load(&sv->radarNode, &mtx);
    hal_MtxSetScale(mtx, 0.13f, 0.13f, 0.2f);
    hal_MtxAddTranslation(mtx, 0.55f, -0.372f, 0.9f);

    score_strcpy(name, Hud_CraftName(hud_CraftType(0)));
    found = Hud_Resolve(name, NULL);
#ifdef RE_ENHANCEMENTS
    if (hud_CraftType(0) == CRAFT_TIE)
        sv->craftTex = Hud_LoadTieIcon(name, tie_VariantId());
#ifdef RE_SLAVE1
    else if (hud_CraftType(0) == CRAFT_NABOO && g_Slave1Selected)
        sv->craftTex = Hud_LoadTieIcon(name, SHIP_ID_SLAVE1);
#endif
    else
#endif
    sv->craftTex = hud_LoadTexture(name, NULL, 0);
    Hud_Layout(sv, 2, &sv->craftTex, NULL, -0x118, -0xc8, 1.0f, found != 0);
    sv->spr[2].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    Hud_Layout(sv, 3, &sv->craftTex, NULL, -0x11a, -0xca, 1.05f, found != 0);
    sv->spr[3].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;

    found = Hud_Resolve(name, "ov/ov_font");
    hud_LoadTextureStrip(name, "o_fn", 0x14, sv->font, 1000, 0);
    Hud_Layout(sv, 1, sv->font, NULL, -0x100, -0xb4, 1.0f, HUDLAY_OWN_SCALE);
    sv->spr[1].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    sv->colour[1][3] = 100;
    Hud_Layout(sv, 4, sv->ammoTex, sv->ammoPos, -0xfe, (s16)(0xa2 - (found != 0)), 1.0f, HUDLAY_OWN_SCALE);
    sv->spr[4].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    sv->ammoPos[0][0] = 0;
    sv->ammoPos[1][0] = 0x10;
    sv->ammoPos[1][1] = 0;
    sv->ammoPos[0][1] = 0;
#ifdef RE_ENHANCEMENTS
    // The lives and ammo digits keep the font's pixel size (flag 1), made for 640 x 480: at a higher resolution they shrank
    // while the rest of the HUD grew. They grow with the screen's height here (the same in x, so they keep their shape);
    // the gap between the ammo's two digits grows with them (hal_EmitBitmap scales the tile positions).
    {
        const f32 digits = Hud_DigitScale();
        sv->spr[1].scaleX = sv->spr[1].scaleY = digits;
        sv->spr[4].scaleX = sv->spr[4].scaleY = digits;
    }
#endif

    Hud_Layout(sv, 5, &sv->secTex, NULL, -0x118, 0x8c, 1.0f, 0);
    Hud_UpdateTimers(sv);
    score_sprintf(name, "ov/ov_2_%s", Hud_SecName(sv->secIcon));
    if (Hud_Resolve(name, NULL)) {
        sv->spr[5].scaleY = 1.0f;
        sv->spr[5].scaleX = 1.0f;
    }
    sv->secTex = hud_LoadTexture(name, NULL, 0);
    sv->spr[5].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    *(u32*)sv->colour[5] = g_HudSecColour[sv->secLevel];
    Hud_Layout(sv, 6, &sv->secLevelTex, NULL, -0x118, 0x8c, 1.0f, 0);
    score_sprintf(name, "ov/ov_2_lv%c", sv->secLevel + '1');
    if (Hud_Resolve(name, NULL)) {
        sv->spr[6].scaleY = 1.0f;
        sv->spr[6].scaleX = 1.0f;
    }
    sv->secLevelTex = hud_LoadTexture(name, NULL, 0);
    sv->spr[6].flags |= HALBMP_QUALITY_BOTH(1) | HALBMP_TRANSLUCENT | HALBMP_OWN_COLOUR;
    *(u32*)sv->colour[6] = g_HudSecLvColour[sv->secLevel];

    sv->introTime = 0;
    sv->pulse = 0.0f;
    sv->unk_244 = 1.0f;
    // Quirk: with "ckp_sy" but no "ckp_kr", hasCockpit is left uninitialised.
    ModelNamedObj* o = Cockpit_FindNamed("ckp_sy");
    if (o != NULL) {
        Hud_SetupFace(&sv->faces[FACE_SY], o, 1);
        o = Cockpit_FindNamed("ckp_kr");
        if (o != NULL) {
            Hud_SetupFace(&sv->faces[FACE_KR], o, 1);
            Hud_SetupFace(&sv->faces[FACE_N0], Cockpit_FindNamed("ckp_n0"), 1);
            Hud_SetupFace(&sv->faces[FACE_N1], Cockpit_FindNamed("ckp_n1"), 1);
            Hud_SetupFace(&sv->faces[FACE_N3], Cockpit_FindNamed("ckp_n3"), 1);
            Hud_SetupFace(&sv->faces[FACE_LI], Cockpit_FindNamed("ckp_li"), 1);
            Hud_SetupFace(&sv->faces[FACE_SH], Cockpit_FindNamed("ckp_sh"), 1);
            sv->hasCockpit = 1;
        }
    } else {
        sv->hasCockpit = 0;
    }

    if (1) {
        hud_LoadPackage("gnrc_stuff/r_logo_ref", NULL, 0, 0);
        sv->logo = Model_CreateInst("r_logo_ref");
        hud_SetDrawFlags(sv->logo, NULL, HALOBJ_NOZWRITE | HALOBJ_QUALITY(1) | HALOBJ_UNK28(3), HALOBJ_CACHE | HALOBJ_UNLIT);
        if (g_GameInfo.flags & GAMEF_HIGH_RES)
            hud_SetDrawFlags(sv->logo, NULL, HALOBJ_NOZTEST | HALOBJ_QUALITY(1) | HALOBJ_UNK28(1), HALOBJ_QUALITY_MASK | HALOBJ_UNK28_MASK);
    } else {   // dead
        hud_LoadPackage("gnrc_stuff/r_logo", NULL, 1, HALOBJ_NOZWRITE | HALOBJ_QUALITY(1) | HALOBJ_UNK28(3));
        sv->logo = Model_CreateInst("r_logo_ref");
    }
    sv->logoWnd = Model_FindNamed2C(sv->logo, "wnd_a");
    sv->menuState = PAUSEMENU_CLOSED;
    sv->wipeTex[0] = hud_LoadTexture("ov/ov_wb", NULL, 0);
    sv->wipeTex[1] = hud_LoadTexture("ov/ov_wp", NULL, 0);
    g_HudAlpha = 1.0f;
    List_Insert(g_ObjListIds[OBJLIST_HUD], obj);
    sv->player = 0;
}

// HUD message 3: intro fade of the lives digit, overlay alpha, health colours, pause menu,
// ammo digits, radar fade and the screen wipe.
static void Hud_Update(Hud* h, f32* dtp)
{
    u16 step = (u16)(s32)(*dtp * 256.0f);
    if (g_LoopFlags & (LOOP_DISPLAYS_OFF | LOOP_NO_HUD)) {
        g_HudAlpha = g_HudAlpha - *dtp / 0.5f;
        if (g_HudAlpha < 0.0f)
            g_HudAlpha = 0.0f;
    } else {
        g_HudAlpha = *dtp / 0.5f + g_HudAlpha;
        if (g_HudAlpha > 1.0f)
            g_HudAlpha = 1.0f;
    }
    if (h->introTime < 0xffff) {
        h->introTime += step;
        if (h->introTime < 0x100) {
            h->colour[1][3] = 0;
        } else if (h->introTime < 0x180) {
            h->colour[1][3] = (u8)((h->introTime - 0x100) * 0xff / 0x80);
        } else {
            h->introTime += step;   // twice as fast once visible
            if (h->introTime < 0x680) {
                h->colour[1][3] = 0xff;
            } else if (h->introTime < 0x780) {
                h->colour[1][3] = (u8)((0x780 - h->introTime) * 0xff / 0x100);
            } else {
                h->colour[1][3] = 0;
                h->introTime = 0xffff;
            }
        }
    }
    Hud_DrawHealth(h, *dtp);
    Hud_UpdateMenu(h, *dtp);

    s32 n = Secondary_GetAmmo();
    if (n > 99)
        n = 99;
    h->ammoTex[0] = h->font[n / 10];
    h->ammoTex[1] = h->font[n % 10];
    h->spr[4].tiles = n >= 10 ? &h->ammoTex[0] : &h->ammoTex[1];
    SPR_COLS(&h->spr[4]) = (u16)((n >= 10) + 1);
#ifdef RE_ENHANCEMENTS
    // Two digits sit half a digit (8 pixels at 640 x 480) further left, so the number stays centred: half a digit of the
    // grown font.
    h->spr[4].x = (f32)(u16)hud_ScreenWidth() * -254.0f / 640.0f - (SPR_COLS(&h->spr[4]) == 1 ? 0.0f : 8.0f * Hud_DigitScale());
#else
    if (SPR_COLS(&h->spr[4]) == 1)
        h->spr[4].x = (f32)(u16)hud_ScreenWidth() * -254.0f / 640.0f;
    else
        h->spr[4].x = (f32)(u16)hud_ScreenWidth() * -262.0f / 640.0f;
#endif
    Radar_FadeIn(h->radar, *dtp);

    if (h->wipe > 0.0f) {
        h->wipe = h->wipe - h->wipeRate * *dtp;
        if (!(h->wipe > 0.0f))
            h->wipe = g_WipeColour[3] ? 0.001f : 0.0f;
    }
}

// HUD message 4: links the radar, the overlay sprites (by camera mode, craft and secondary),
// the cockpit screen text, the pause menu and the wipe into the view's draw lists.
static void Hud_DrawAll(Hud* h, DrawMsgArgs* args)
{
    HalView* view = args->view;
    s32 inCockpit = 0;
    Radar_Update(h->radar, 0.0f);           // the original pushes only the radar (dt unused)
    if (Viewport_Camera(0)->mode == CAMMODE_COCKPIT && (g_PlayerCtrlFlags[0] & CTRLF_COCKPIT) && Radar_IsEnabled(h->radar)) {
        Hud_PushNode(args->drawList[VPLIST_COCKPIT], h->radarNode);
        inCockpit = 1;
    }
    if ((g_LoopFlags & (LOOP_DISPLAYS_OFF | LOOP_NO_HUD)) && !(g_HudAlpha > 0.0f) && Viewport_Camera(0)->mode != CAMMODE_COCKPIT)
        goto menu;
    if (!inCockpit)
        Hud_PushNode(args->drawList[VPLIST_SCREEN], h->radarNode);

    for (s32 i = 8; i >= 0; i--) {
        s32 slot;
        switch (i) {
        case 0:
            slot = -1;
            break;
        case 1:
            slot = (!inCockpit && h->introTime < 0xffff) ? i : -1;
            break;
        case 4:
        case 5:
        case 6:
            if ((hud_CraftType(0) == CRAFT_XWING && g_ProfileSecondary == SECONDARY_CHARGED) || hud_CraftType(0) == CRAFT_SPEEDER ||
                g_ProfileSecondary == SECONDARY_NONE || inCockpit)
                slot = -1;
            else
                slot = i;
            break;
        case 2:
        case 3:
        case 7:
        case 8:
            slot = inCockpit ? -1 : i;
            break;
        default:
            slot = i;
            break;
        }
        if (slot >= 0) {
            h->spr[i].rgba[0] = h->colour[i][0];
            h->spr[i].rgba[1] = h->colour[i][1];
            h->spr[i].rgba[2] = h->colour[i][2];
            h->spr[i].rgba[3] = (u8)(s32)((f32)h->colour[i][3] * g_HudAlpha);
            Hud_PushSprite(view, &h->spr[slot]);
        }
        if (!h->hasCockpit || Viewport_Camera(0)->mode != CAMMODE_COCKPIT)
            continue;
        s32 noSec;
        switch (i) {
        case 1:
            Hud_FaceText(h, FACE_LI, 1, 0, 0);
            break;
        case 2:
            Hud_FaceText(h, FACE_SH, 2, 0, 0);
            break;
        case 4:
            noSec = hud_CraftType(0) == CRAFT_SPEEDER || g_ProfileSecondary == SECONDARY_NONE;
            if (!noSec && SPR_COLS(&h->spr[4]) > 1) {
                Hud_FaceText(h, FACE_N0, 4, 0, 0);
                Hud_FaceText(h, FACE_N1, 4, 1, 0);
                Hud_FaceText(h, FACE_N3, 4, 0, 1);
            } else if (!noSec) {
                Hud_FaceText(h, FACE_N0, 4, 0, 1);
                Hud_FaceText(h, FACE_N1, 4, 0, 1);
                Hud_FaceText(h, FACE_N3, 4, 0, 0);
            } else {
                Hud_FaceText(h, FACE_N0, 4, 0, 1);
                Hud_FaceText(h, FACE_N1, 4, 0, 1);
                Hud_FaceText(h, FACE_N3, 4, 0, 1);
            }
            break;
        case 5:
            Hud_FaceText(h, FACE_SY, 5, 0, hud_CraftType(0) == CRAFT_SPEEDER || g_ProfileSecondary == SECONDARY_NONE);
            break;
        case 6:
            Hud_FaceText(h, FACE_KR, 6, 0, hud_CraftType(0) == CRAFT_SPEEDER || g_ProfileSecondary == SECONDARY_NONE);
            break;
        }
    }

menu:
    if (h->menuState)
        Hud_Draw(args, h);
    if (h->wipe > 0.0f) {
        HudSprite* s = &h->spr[0];
        *(u32*)s->rgba = *(u32*)g_WipeColour;
        s->rgba[3] = 0xff;
        s->x = (f32)(-view->width / 2);
        s->y = (f32)(-view->height / 2);
        f32 t = g_WipeColour[3] == 0 ? h->wipe : 1.0f - h->wipe;
        s->x = (f32)(view->width / 2) - (f32)view->width * t;
        if ((f32)(-view->width / 2 + 1) < s->x)
            s->tiles = &h->wipeTex[1];
        else
            s->tiles = &h->wipeTex[0];
        s->scaleX = (f32)view->width / 14.0f;
        s->scaleY = (f32)view->height / 5.0f;
#ifdef RE_VR
        if (vr_Running()) {                       // no edge that moves over a part of what the eyes see: all of it fades
            s->tiles = &h->wipeTex[0];
            s->x = (f32)(-view->width / 2);
            s->rgba[3] = (u8)(t > 0.99f ? 255.0f : 255.0f * t);
        }
#endif
        Hud_PushSprite(view, s);
    }
}

// 0x0047a6b5: the HUD object.
s32 __cdecl Hud_Handler(GameObj* obj, s16 msg, void* data)
{
    Hud* sv = obj->data;
    switch ((u16)msg) {
    case MSG_CREATE:
        Hud_Init(obj);
        break;
    case MSG_DESTROY:
        Model_FreeInst(sv->logo);
        gsys_free(sv->radar);
        break;
    case MSG_UPDATE:
        Hud_Update(sv, data);
        break;
    case MSG_DRAW:
        Hud_DrawAll(sv, data);
        break;
    case MSG_HIT:     // Hud_StartWipe
        sv->wipe = 1.0f;
        sv->wipeRate = *(f32*)data;
        sv->wipeRand = (u8)(crt_rand() & 1);
        break;
    case MSG_RESET:   // Hud_Reset
        sv->spr[1].tiles = &sv->font[g_Lives[0]];
        sv->introTime = 0;
        sv->pulse = 0.0f;
        sv->flash = 0.0f;
        sv->lastHealth = 0.0f;
        break;
    }
    return 1;
}
RE_HOOK(0x0047A6B5, Hud_Handler);

// 0x0047bbaa: places sprite slot: textures tex (tiles at pos when given), at x, y on the 640 x
// 480 screen centre-relative, at scale. Flag 1 keeps the size and 2 the position unscaled by
// the screen size. Colour white.
void __cdecl Hud_Layout(Hud* h, s32 slot, u16* tex, s16 (*pos)[2], s16 x, s16 y, f32 scale, u32 flags)
{
    u32 sflags = 0;
    HudSprite* s = &h->spr[slot];
    f32 sx = (f32)(u16)hud_ScreenWidth() / 640.0f;
    f32 sy = (f32)(u16)hud_ScreenHeight() / 480.0f;
    s->prev = NULL;
    s->next = NULL;
    SPR_ROWS(s) = 1;
    SPR_COLS(s) = 1;
    s->tiles = tex;
    s->positions = (s16*)pos;
    if (pos != NULL)
        sflags |= HALBMP_TILE_POS;
    s->flags = sflags;
    s->x = (f32)x;
    s->y = (f32)y;
    s->fog = 0;
    s->scaleY = scale;
    s->scaleX = scale;
    if (!(flags & HUDLAY_OWN_SCALE)) {
        s->scaleX = s->scaleX * sx;
        s->scaleY = s->scaleY * sy;
    }
    if (!(flags & HUDLAY_OWN_PLACE)) {
        s->x = s->x * sx;
        s->y = s->y * sy;
    }
    h->colour[slot][3] = 0xff;
    h->colour[slot][2] = 0xff;
    h->colour[slot][1] = 0xff;
    h->colour[slot][0] = 0xff;
}
RE_HOOK(0x0047BBAA, Hud_Layout);

// 0x0047bd10: colours of the craft icon (sprites 2 and 3) from the health: green to red in
// four steps, blue while crash grace lasts. Below a quarter the icon pulses faster as health
// drops; a health loss flashes it white for a second.
void __cdecl Hud_DrawHealth(Hud* h, f32 dt)
{
    u8* pal;
    f32 t;
    f32 frac = Player_GetHealthFraction(h->player);
    if (frac < 0.25f) {
        t = (0.25f - frac) / 0.25f;
        pal = g_HudHealthPal[3];
    } else if (Player_Craft(h->player)->crashGrace > 0.0f) {
        t = 1.0f - Player_Craft(h->player)->crashGrace / 1.0f;
        pal = g_HudHealthPal[0];
        h->lastHealth = frac;
    } else {
        t = (1.0f - frac) * 4.0f;
        s32 step = (s32)t;
        pal = g_HudHealthPal[1 + step];
        t = t - (f32)step;
    }
    if (h->lastHealth > frac)
        h->flash = 1.0f;
    h->lastHealth = frac;
    for (s32 c = 0; c < 2; c++) {
        for (s32 k = 0; k < 3; k++)
            h->colour[2 + c][k] = (u8)(s32)((double)pal[c * 4 + k] + (double)(pal[8 + c * 4 + k] - pal[c * 4 + k]) * t);
        h->colour[2 + c][3] = c == 0 ? 0xb9 : 0x5c;
    }
    if (frac < 0.25f) {
        double a = (double)h->colour[2][3];
        h->colour[2][3] = (u8)(s32)((crt_cos((double)(h->pulse * HUD_PI * 2.0f)) + 1.0) / 2.0 * a);
        t = 2.0f * t + 1.0f;
        h->pulse = t * dt + h->pulse;
    }
    if (h->flash > 0.0f) {
        t = (f32)((crt_sin((double)(h->flash * 2.0f * HUD_PI * 2.0f - 1.57079637f)) + 1.0) / 2.0);
        for (s32 k = 0; k < 3; k++)
            h->colour[2][k] = (u8)(s32)((double)h->colour[2][k] + (double)(0xff - h->colour[2][k]) * t);
        double a = (double)h->colour[2][3];
        h->colour[2][3] = (u8)(s32)((crt_cos((double)(h->flash * 2.0f * HUD_PI * 2.0f)) + 1.0) / 2.0 * a);
        h->flash = h->flash - 1.0f * dt;
        if (h->flash < 0.0f)
            h->flash = 0.0f;
    }
}
RE_HOOK(0x0047BD10, Hud_DrawHealth);

// 0x0047c1af: secondary weapon icon and upgrade level (0..2) from the profile's secondary
// weapon and the player's upgrade bits.
void __cdecl Hud_UpdateTimers(Hud* h)
{
    u8 icon, level;
    u32 f = g_PlayerCtrlFlags[0];
    switch (g_ProfileSecondary) {
    case SECONDARY_MISSILE: icon = 0; level = (f & CTRLF_ADV_MISSILES) != 0; break;
    case SECONDARY_HOMING_MISSILE: icon = 0; level = 2; break;
    case SECONDARY_BOMB: icon = 3; level = (f & CTRLF_ADV_BOMBS) != 0; break;
    case SECONDARY_TORPEDO: icon = 2; level = (f & CTRLF_ADV_TORPEDOES) ? 1 : ((f & CTRLF_SEEKER_TORPEDOES) ? 2 : 0); break;
    case SECONDARY_CLUSTER: icon = 1; level = (f & CTRLF_SEEKER_CLUSTER) != 0; break;
    case SECONDARY_HOMING_TORPEDO: icon = 2; level = 2; break;
    case SECONDARY_HOMING_CLUSTER: icon = 1; level = 2; break;
    default: icon = 0; level = 0; break;
    }
    h->secIcon = icon;
    h->secLevel = level;
}
RE_HOOK(0x0047C1AF, Hud_UpdateTimers);

// 0x0047c2cc: pause menu input of player: which is PAUSEIN_*. The pad is always player 0's.
u8 __cdecl Hud_PauseInput(s32 player, s32 which)
{
    s32 on = 0;
    u32 pad = hud_ReadPad(0);
    switch (which) {
    case PAUSEIN_UP: {
        s32 axis = g_CtrlAxes[player][0] > 0.2f;
        on = Ctrl_IsActionDown(player, ACT_MENU_UP) | axis;
        break;
    }
    case PAUSEIN_DOWN: {
        s32 axis = g_CtrlAxes[player][0] < -0.2f;
        on = Ctrl_IsActionDown(player, ACT_MENU_DOWN) | axis;
        break;
    }
    case PAUSEIN_LEFT:
        on = g_CtrlAxes[player][1] < -0.2f;
#ifdef RE_ENHANCEMENTS
        on |= (pad & MENUKEY_PAD_LEFT) != 0;   // a pad's D-pad left (Input_ReadDevices)
#endif
        break;
    case PAUSEIN_RIGHT:
        on = g_CtrlAxes[player][1] > 0.2f;
#ifdef RE_ENHANCEMENTS
        on |= (pad & MENUKEY_PAD_RIGHT) != 0;   // D-pad right
#endif
        break;
    case PAUSEIN_BACK:
        on = (pad & MENUKEY_CANCEL) != 0;
        break;
    case PAUSEIN_SELECT:
        on = Ctrl_IsActionDown(player, ACT_FIRE) || (pad & MENUKEY_CONFIRM);
        break;
    }
    return on != 0;
}
RE_HOOK(0x0047C2CC, Hud_PauseInput);

// Menu entry and exit flag changes (the original has the same two shapes inline).
static inline void Hud_ReadGoal(Hud* h)
{
    u8 g = h->goalSpeech;
    u8 id = g_LevelGoalSpeech[g + g_CurrentLevelId * 4];
    if (id != 0xff && !(g_GoalsHidden & (1 << g)) && !(g_GoalsDone & (1 << g))) {
        hud_SpeechQueueFront((s16)(id + 0x2c0), 0x73, 0.0f, 0x80);
        h->speakingGoal = h->goalSpeech;
        h->goalSpeech = (u8)((h->goalSpeech + 1) % 4);
        h->speechTimer = h->goalSpeech == 0 ? 1000.0f : 0.5f;
    } else {
        h->goalSpeech = (u8)((h->goalSpeech + 1) % 4);
        h->speechTimer = h->goalSpeech == 0 ? 1000.0f : 0.1f;
        h->speakingGoal = 0xff;
    }
}

// 0x0047c45d: pause menu. Opens in loop mode 5 (sound groups ducked, the pad latch saved),
// fades in and out over a second and reads the goals of menu 0 aloud. Up/down move the cursor
// (repeat 0.5 s), left/right change volume rows, select runs the row, back returns to menu 0.
void __cdecl Hud_UpdateMenu(Hud* h, f32 dt)
{
    if (h->menuState == PAUSEMENU_CLOSED) {
        if (g_LoopMode != LOOPMODE_PAUSED)
            return;
        h->menuState = PAUSEMENU_OPENING;
        h->menuFade = 0.0f;
        h->logoSpin = 0.0f;
        h->cursor = 0;
        h->menuId = 0;
        h->inputLatch = 1;
        h->saveDelay = 0;
        h->blink = 0.0f;
        h->time = 0.0f;
        h->repeat = 0.0f;
        h->unk_d60 = 0.0f;
        h->menuNode.children = NULL;
        h->menuNode.parent = NULL;
        h->menuNode.prev = NULL;
        h->menuNode.next = NULL;
        h->menuNode.objects = &h->menuObj;
        h->menuNode.unk_14 = 0;
        hud_MtxSetTranslation(&h->menuNode.local, 0.0f, 0.0f, 1.0f);
        h->menuObj.prev = NULL;
        h->menuObj.next = NULL;
        h->menuObj.source = NULL;
        h->menuObj.flags = HALOBJ_NOZTEST | HALOBJ_NOZWRITE | HALOBJ_UNLIT | HALOBJ_QUALITY_BOTH(1);
        h->menuObj.fogDist = 0.0f;
        h->menuObj.lights = NULL;
        h->menuObj.numVerts = 4;
        h->menuObj.numNormals = 0;
        h->menuObj.prims = &h->menuMesh;
        h->menuObj.verts = h->menuVerts;
        h->menuObj.normals = NULL;
        hud_ClearObjectViewFlags(&h->menuObj);
        h->menuMesh.prev = NULL;
        h->menuMesh.next = NULL;
        h->menuMesh.polys = h->menuPoly;
        h->menuMesh.numPolys = 1;
        h->menuPoly[0] = HALPOLY_QUAD;
        h->menuPoly[1] = 0x060c5140;
        h->menuMaterial = 0;
        h->menuPoly[0] |= HALPOLY_TRANSLUCENT;
        h->menuIdx[0] = 3;
        h->menuIdx[1] = 2;
        h->menuIdx[2] = 1;
        h->menuIdx[3] = 0;
        h->menuRgba[0] = 0;
        h->menuRgba[1] = 0;
        h->menuRgba[2] = 0;
        h->menuRgba[3] = 0;
        h->menuVerts[3][0] = (s16)0xff00;
        h->menuVerts[1][1] = (s16)0xff00;
        h->menuVerts[0][1] = (s16)0xff00;
        h->menuVerts[0][0] = (s16)0xff00;
        h->menuVerts[3][1] = 0x100;
        h->menuVerts[2][1] = 0x100;
        h->menuVerts[2][0] = 0x100;
        h->menuVerts[1][0] = 0x100;
        h->menuVerts[3][2] = 0;
        h->menuVerts[2][2] = 0;
        h->menuVerts[1][2] = 0;
        h->menuVerts[0][2] = 0;
        hud_FXAssignVolGroup(0x18, 10);
        hud_FXAssignVolGroup(0x17, 10);
        hud_Volume(0x7f, 0, 10);
        h->speechTimer = 8.0f;
        h->goalSpeech = 0;
        for (s32 i = 0; i < 3; i++) {
            h->savedLatch[i] = g_CtrlLatches[i];
            g_CtrlLatches[i] = 0;
        }
        if (!(g_GameInfo.flags & GAMEF_HIGH_RES)) {
            g_HudFlags = (g_HudFlags & ~0x11u) | 4;
            g_GameFlags704fe8 = (g_GameFlags704fe8 | 0x11) & ~4u;
        } else {
            g_HudFlags |= 0xc;
            g_GameFlags704fe8 |= 0xfffffff3;
        }
    }
    h->logoSpin = dt / 4.0f * HUD_PI + h->logoSpin;

    if (h->menuState == PAUSEMENU_OPENING) {
        h->menuFade = dt / 1.0f + h->menuFade;
        if (!(h->menuFade < 1.0f)) {
            h->menuState = PAUSEMENU_OPEN;
            h->menuFade = 1.0f;
        }
        return;
    }
    if (h->menuState == PAUSEMENU_CLOSING) {
        h->menuFade = h->menuFade - dt / 1.0f;
        if (!(h->menuFade > 0.0f)) {
            h->menuState = PAUSEMENU_CLOSED;
            g_LoopEvents |= LOOPEV_UNPAUSE;
            hud_FXAssignVolGroup(0x18, 0xfe);
            hud_FXAssignVolGroup(0x17, 0xfe);
            for (s32 i = 0; i < 3; i++)
                g_CtrlLatches[i] = h->savedLatch[i];
            if (!(g_GameInfo.flags & GAMEF_HIGH_RES)) {
                g_HudFlags &= ~0x15u;
                g_GameFlags704fe8 |= 0x15;
            } else {
                g_HudFlags &= ~0xcu;
                g_GameFlags704fe8 |= 0xc;
            }
            hud_ShellSettingsStore();
#ifdef RE_ENHANCEMENTS
            option_SaveMasterVolume();
#endif
        }
        if (g_PauseKeepMenu && (g_LoopFlags & LOOP_NO_HUD) && h->menuFade < 0.5f)
            g_LoopFlags &= ~LOOP_NO_HUD;
        return;
    }
    if (h->menuState != PAUSEMENU_OPEN)
        return;

    HudMenuItem* items = Hud_MenuItems(h->menuId);
    HudMenuItem* cur = items;
    if (h->menuId == 0 && h->saveDelay != 0) {
        h->saveDelay--;
        if (h->saveDelay == 0)
            hud_SettingsStore();
    }
    s32 count = 0;
    for (s32 i = 0; items[i].flags != 0xffff; i++) {
        if ((items[i].flags & HUDMENU_SELECT) && count++ == h->cursor)
            cur = &items[i];
    }
    if (!(g_GameInfo.flags & GAMEF_SPEECH_OFF) && h->menuId == 0 && hud_SpeechCurrent(NULL) < 0) {
        h->speechTimer = h->speechTimer - dt;
        if (!(h->speechTimer > 0.0f))
            Hud_ReadGoal(h);
        else
            h->speakingGoal = 0xff;
    }
    h->blink = dt * 1.0f + h->blink;
    h->time = dt * 0.75f + h->time;
    h->repeat = h->repeat - dt;
    h->unk_d60 = h->unk_d60 - dt;

    if (g_PlayerDying) {
        g_HudFlags &= ~0x1du;
        g_GameFlags704fe8 |= 0x1d;
        if (g_MissionOver)
            g_LoopFlags &= ~LOOP_PAUSED;
        else
            g_LoopFlags |= LOOP_PAUSED;
        return;
    }

    if (Hud_PauseInput(h->player, PAUSEIN_BACK) && h->menuId != 0 && !h->inputLatch) {
        // Quirk: back to menu 0 counts one row for this frame and keeps cur from the old menu.
        h->inputLatch = 1;
        h->menuId = 0;
        h->cursor = 0;
        count = 1;
        h->speechTimer = 8.0f;
        h->goalSpeech = 0;
    } else if (Hud_PauseInput(h->player, PAUSEIN_SELECT) || Hud_PauseInput(h->player, PAUSEIN_NONE)) {
        if (!h->inputLatch) {
            h->inputLatch = 1;
            if (cur->flags & HUDMENU_SUBMENU) {
                HudMenuItem* sub = Hud_MenuItems(cur->arg);
                count = 0;
                for (s32 i = 0; sub[i].flags != 0xffff; i++) {
                    if (sub[i].flags & HUDMENU_SELECT) {
                        count++;
                        if ((sub[i].flags & HUDMENU_SUBMENU) && sub[i].arg == h->menuId)
                            break;
                    }
                }
                h->menuId = (u8)cur->arg;
                h->cursor = (s16)(count - 1);
                h->speechTimer = 8.0f;
                h->goalSpeech = 0;
            } else if (cur->flags & HUDMENU_QUIT) {
                g_MissionResult = MISSION_RESULT_FAILED_RETRY;
                g_LoopEvents |= LOOPEV_QUIT;
                hud_ShellSettingsStore();
            } else if (cur->flags & HUDMENU_RESTART) {
                g_MissionResult = MISSION_RESULT_FRONTEND;
                g_LoopEvents |= LOOPEV_QUIT;
                hud_ShellSettingsStore();
            } else if (cur->flags & HUDMENU_CTRL_BIT) {
                g_PlayerCtrlFlags[h->player] ^= 1u << cur->arg;
                h->saveDelay = 3;
            } else if (cur->flags & HUDMENU_GAME_BIT) {
                g_GameInfo.flags ^= 1u << cur->arg;
                h->saveDelay = 3;
                if (cur->arg == 7)
                    hud_ApplyAudio();
            } else if (cur->flags & HUDMENU_LOOP_BIT) {
                g_LoopFlags ^= 1u << cur->arg;
                h->saveDelay = 3;
            } else if (cur->flags & HUDMENU_RESUME) {
                h->menuState = PAUSEMENU_CLOSING;
            }
            hud_FXStart(0x18, 0x5f, 0x40);
        }
    } else {
        h->inputLatch = 0;
    }

    if (cur->flags & HUDMENU_VOLUME) {
        s32 changed = 0;
        f32 v = (f32)Hud_RowVolume(cur->arg);
        f32 step = dt * 32.0f;
        if (step < 1.0f)
            step = 1.0f;
        if (Hud_PauseInput(h->player, PAUSEIN_LEFT)) {
            v = v - step;
            if (v < 0.0f)
                v = 0.0f;
            changed = 1;
        } else if (Hud_PauseInput(h->player, PAUSEIN_RIGHT)) {
            v = v + step;
            if (v > 127.0f)
                v = 127.0f;
            changed = 1;
        }
#ifdef RE_ENHANCEMENTS
        if (changed && cur->arg == VOLUME_MASTER) {
            option_SetMasterVolume((s32)v);
            changed = 0;
        } else {
            option_SaveMasterVolume();      // the key is up again
        }
#endif
        if (changed) {
            g_GameInfo.volume[cur->arg == 0 ? 0 : cur->arg == 1 ? 1 : 2] = (u8)(s32)v;
            h->saveDelay = 3;
            hud_ApplyAudio();
        }
    }
#ifdef RE_ENHANCEMENTS
    else {
        option_SaveMasterVolume();
    }
#endif

    if (Hud_PauseInput(h->player, PAUSEIN_UP) || (cur->text == 0x32 && Hud_PauseInput(h->player, PAUSEIN_LEFT))) {
        if (!(h->repeat > 0.0f)) {
            h->repeat = 0.5f;
            h->blink = 0.25f;
            h->cursor--;
            if (h->cursor < 0)
                h->cursor = (s16)(count - 1);
            hud_FXStart(0x17, 0x5f, 0x40);
        }
    } else if (Hud_PauseInput(h->player, PAUSEIN_DOWN) || (cur->text == 0x31 && Hud_PauseInput(h->player, PAUSEIN_RIGHT))) {
        if (!(h->repeat > 0.0f)) {
            h->repeat = 0.5f;
            h->blink = 0.25f;
            h->cursor++;
            if (h->cursor >= count)
                h->cursor = 0;
            hud_FXStart(0x17, 0x5f, 0x40);
        }
    } else {
        h->repeat = 0.0f;
    }
    if (g_PlayerCtrlFlags[h->player] & CTRLF_DISPLAYS)
        g_LoopFlags &= ~LOOP_DISPLAYS_OFF;
    else
        g_LoopFlags |= LOOP_DISPLAYS_OFF;
    if (g_LoopMode != LOOPMODE_PAUSED)
        h->menuState = PAUSEMENU_CLOSING;
}
RE_HOOK(0x0047C45D, Hud_UpdateMenu);

// Last glyph position of a laid out text sprite.
#define SPR_LAST(s, k)  (SPR_POS(s)[SPR_COLS(s) - 1][k])

// 0x0047d455: lays out the pause menu rows (one text sprite each, two passes: measure, then
// align), the dark backdrop quad, and the spinning logo with its canopy reflection.
void __cdecl Hud_Draw(DrawMsgArgs* args, Hud* h)
{
    HalView* view = args->view;
    s32 tmp = 0;                // wrap index, toggle state, then the top offset (shared)
    s32 maxCol = 0x1b;
    s32 lineH = 0;
    s32 barW = 0;
    s32 valW = 0;
    s32 goalEnd = 0;
    char buf[80];
    s32 screenW = (u16)hud_ScreenWidth();
    s32 viewH = view->height;
#ifdef RE_ENHANCEMENTS
    // The original lays the rows out in pixels, so they shrink as the resolution grows. Above 480 lines they are laid out
    // for 640x480 here and scaled to the screen at the end, like the other HUD sprites (Hud_Layout).
    f32 scaleX = 1.0f, scaleY = 1.0f;
    if ((u16)hud_ScreenHeight() > 480) {
        scaleX = (f32)screenW / 640.0f;
        scaleY = (f32)(u16)hud_ScreenHeight() / 480.0f;
        screenW = 640;
        viewH = (s32)((f32)viewH / scaleY);
    }
#endif
    if (g_PlayerDying)
        return;
    if (g_GameInfo.volume[2] == 0)       // speech volume row: selectable only with speech on
        g_HudMenuAudio[17].flags = (g_HudMenuAudio[17].flags & ~(HUDMENU_COLOUR | HUDMENU_SELECT)) | HUDMENU_DIM;
    else
        g_HudMenuAudio[17].flags = (g_HudMenuAudio[17].flags & ~HUDMENU_COLOUR) | HUDMENU_DIM | HUDMENU_SELECT;

    HudMenuItem* it = Hud_MenuItems(h->menuId);
    s32 y = 0;
    s32 maxW = 0;
    s32 sel = 0;
    s32 n;
    for (n = 0; it->flags != 0xffff; n++, it++) {
        HudSprite* s = &MENU_SPR(h)[n];
        s->prev = n == 0 ? NULL : &MENU_SPR(h)[n - 1];
        s->next = &MENU_SPR(h)[n + 1];
        SPR_ROWS(s) = 1;
        SPR_COLS(s) = 1;
        s->tiles = n == 0 ? h->menuTex : s->prev->tiles + SPR_COLS(s->prev);
        s->positions = n == 0 ? h->menuPos[0] : SPR_POS(s->prev)[SPR_COLS(s->prev)];
        s->flags = HALBMP_OWN_COLOUR | HALBMP_TILE_POS | HALBMP_POINT_FILTER;
        s->fog = view->zNear;
        s->scaleY = 1.0f;
        s->scaleX = 1.0f;
        s->rgba[0] = 0xe1;
        s->rgba[1] = 0xaf;
        s->rgba[2] = 0;
        s->rgba[3] = 0xff;
        if (lineH == 0) {
            hud_FontLayout(g_subtitleWindow, s, 0x50, "A\nA", 0, 0);
            lineH = SPR_LAST(s, 1);
        }
        if (valW == 0) {
            score_sprintf(buf, "%sA", hud_Text(0x2c));
            hud_FontLayout(g_subtitleWindow, s, 0x50, buf, 0, 0);
            valW = SPR_LAST(s, 0);
            score_sprintf(buf, "%sA", hud_Text(0x2d));
            hud_FontLayout(g_subtitleWindow, s, 0x50, buf, 0, 0);
            if (valW < SPR_LAST(s, 0))
                valW = SPR_LAST(s, 0);
        }
        if (barW == 0)
            barW = 100;
        if (it->flags & HUDMENU_DIM) {
            s->rgba[0] = 0xa0;
            s->rgba[1] = 0x7d;
            s->rgba[2] = 0;
        }
        if (it->flags & HUDMENU_WHITE) {
            s->rgba[0] = 0xff;
            s->rgba[1] = 0xff;
            s->rgba[2] = 0xff;
        }
        if (it->flags & HUDMENU_SELECT) {
            if (h->cursor == sel) {
                double r = (double)s->rgba[0];
                s->rgba[0] = (u8)(s32)(crt_sin((double)(h->blink * HUD_PI * 2.0f)) * 40.0 + r);
                double g = (double)s->rgba[1];
                s->rgba[1] = (u8)(s32)(crt_sin((double)(h->blink * HUD_PI * 2.0f)) * 40.0 + g);
            }
            sel++;
        }

        if (it->flags & HUDMENU_GOAL) {             // goal: "# text", wrapped at maxCol with indent
            u8 slot = g_LevelGoalSlots[it->text + g_CurrentLevelId * 4];
            if (slot == 0 || (g_GoalsHidden & (1 << it->text))) {
                n--;
                continue;
            }
            if (h->speakingGoal == it->text) {
                s->rgba[0] = (u8)(s32)(crt_cos((double)(h->blink * HUD_PI * 2.0f)) * 30.0 + 160.0);
                s->rgba[1] = (u8)(s32)(crt_cos((double)(h->blink * HUD_PI * 2.0f)) * 30.0 + 125.0);
            }
            score_sprintf(buf, "# %s", hud_Text(g_LevelGoalSlots[it->text + g_CurrentLevelId * 4]));
            s32 j = 2;
            for (s32 col = 0; buf[j] != 0; j++, col++) {
                if (col <= maxCol)
                    continue;
                for (col = j; col > 0; col--) {
                    if (buf[col] != ' ')
                        continue;
                    for (tmp = col; buf[tmp] != 0; tmp++)
                        ;
                    for (; tmp > col; tmp--)
                        buf[tmp + 3] = buf[tmp];
                    buf[col++] = '\n';
                    buf[col++] = ' ';
                    buf[col++] = ' ';
                    buf[col] = ' ';
                    j += 3;
                    col = j - col;
                    break;
                }
            }
            buf[j++] = 'A';
            buf[j++] = '\n';
            buf[j++] = 'A';
            buf[j++] = 0;
            if (g_GoalsDone & (1 << it->text)) {
                buf[0] = '$';
                s->rgba[0] = 0x46;
                s->rgba[1] = 0xe1;
                s->rgba[2] = 0x46;
            }
            hud_FontLayout(g_subtitleWindow, s, 0x50, buf, 0, 0);
            s->y = (f32)y;
            SPR_COLS(s) -= 2;
            for (j = 0; j <= SPR_COLS(s); j++) {
                if (maxW < SPR_POS(s)[j][0])
                    maxW = SPR_POS(s)[j][0];
            }
            goalEnd = y + SPR_POS(s)[SPR_COLS(s) + 1][1];
            y += lineH / 3;
        } else if (it->flags & HUDMENU_GAP) {    // gap
            y += it->text * lineH / 2;
            n--;
            continue;
        } else if (it->flags & HUDMENU_TOGGLE) {       // toggle: "text" and On/Off below
            if (it->flags & HUDMENU_CTRL_BIT)
                tmp = g_PlayerCtrlFlags[h->player] & (1u << it->arg);
            else if (it->flags & HUDMENU_GAME_BIT)
                tmp = g_GameInfo.flags & (1u << it->arg);
            else if (it->flags & HUDMENU_LOOP_BIT)
                tmp = g_LoopFlags & (1u << it->arg);
            else
                tmp = 1;
            if (it->flags & HUDMENU_INVERTED)
                tmp = tmp == 0;
            if ((it->flags & HUDMENU_GAME_BIT) && it->arg == 4 && g_GameInfo.volume[2] == 0)
                tmp = 0;
            score_sprintf(buf, "%s  A", hud_Text(it->text));
            hud_FontLayout(g_subtitleWindow, s, 0x50, buf, 0, 0);
            if (maxW < SPR_LAST(s, 0) + valW)
                maxW = SPR_LAST(s, 0) + valW;
            score_sprintf(buf, "%s\n%sAAA", hud_Text(it->text), hud_Text(tmp ? 0x2c : 0x2d));
            hud_FontLayout(g_subtitleWindow, s, 0x50, buf, 0, 0);
            s->y = (f32)y;
            SPR_COLS(s) -= 2;
        } else if (it->flags & HUDMENU_HEADER) {     // two-line header
            score_sprintf(buf, "%sAA\nA%sAA", hud_Text(0x36), hud_Text(0x37));
            hud_FontLayout(g_subtitleWindow, s, 0x50, buf, 0, 0);
            s->y = (f32)y;
            SPR_COLS(s) -= 2;
            y -= SPR_POS(s)[SPR_COLS(s) + 1][1];
        } else if (it->flags & HUDMENU_VOLUME_BAR) {     // volume bar (arg 0) or its frame
            score_sprintf(buf, "O\nAA");
            hud_FontLayout(g_subtitleWindow, s, 0x50, buf, 0, 0);
            *s->tiles = h->wipeTex[0];
            s->y = (f32)y;
            if (it->arg == 0) {
                tmp = Hud_RowVolume(it->text);
                s->rgba[3] = 0xff;
                s->scaleX = (f32)barW / 16.0f / 127.0f * (f32)tmp;
                if (s->scaleX < 0.01f) {
                    s->scaleX = 1.0f;
                    s->rgba[3] = 0;
                }
                s->scaleY = 0.8f;
                s->flags |= HALBMP_TRANSLUCENT;
                s->x = (f32)(-barW / 2);
                s->y = s->y + 1.0f;
                y -= SPR_LAST(s, 1);
            } else {
                s->scaleX = ((f32)barW + 2.0f) / 16.0f;
                s->scaleY = 1.0f;
                s->rgba[2] = 0;
                s->rgba[1] = 0;
                s->rgba[0] = 0;
                s->rgba[3] = 0x7f;
                s->flags |= HALBMP_TRANSLUCENT;
                s->x = (f32)(-(barW + 2) / 2);
            }
            SPR_COLS(s) -= 2;
        } else {                            // plain row; 0x31 left, 0x32 right aligned
            score_sprintf(buf, "%sA\nA", Hud_RowText(it->text));
            hud_FontLayout(g_subtitleWindow, s, 0x50, buf, 0, 0);
            SPR_COLS(s) -= 2;
            if (it->text == 0x31)
                s->x = (f32)(screenW * -50 / 640);
            else if (it->text == 0x32)
                s->x = (f32)(screenW * 50 / 640 - SPR_POS(s)[SPR_COLS(s)][0]);
            else
                s->x = (f32)(-SPR_POS(s)[SPR_COLS(s)][0] / 2);
            s->y = (f32)y;
        }
        y += SPR_POS(s)[SPR_COLS(s) + 1][1];
    }

    if (h->menuId == 0 && goalEnd == 0)
        goalEnd = (s32)MENU_SPR(h)[1].y;
    if (goalEnd > 0) {
        y -= goalEnd;
        tmp = (viewH / 2 - goalEnd) / 2 + viewH / 10;
        if (tmp < 0x10)
            tmp = 0x10;
        tmp -= viewH / 2;
    }

    it = Hud_MenuItems(h->menuId);
    for (n = 0; it->flags != 0xffff; n++, it++) {
        HudSprite* s = &MENU_SPR(h)[n];
        if (it->flags & HUDMENU_GAP) {
            n--;
            continue;
        }
        if (it->flags & HUDMENU_GOAL) {
            if (g_LevelGoalSlots[it->text + g_CurrentLevelId * 4] == 0 || (g_GoalsHidden & (1 << it->text))) {
                n--;
                continue;
            }
            s->x = (f32)(-maxW / 2);
        } else if (it->flags & HUDMENU_TOGGLE) {
            // The On/Off line goes right-aligned onto the first line.
            s32 j;
            SPR_COLS(s) -= 1;
            for (j = 0; j < SPR_COLS(s) && SPR_POS(s)[0][1] >= SPR_POS(s)[j][1]; j++)
                ;
            for (; j < SPR_COLS(s); j++) {
                SPR_POS(s)[j][0] = (s16)(maxW - (SPR_POS(s)[SPR_COLS(s)][0] - SPR_POS(s)[j][0]));
                SPR_POS(s)[j][1] = SPR_POS(s)[0][1];
            }
            s->x = (f32)(-maxW / 2);
        } else if (it->flags & HUDMENU_HEADER) {
            // The second header line goes onto the first, after the bar width; the "AA\nA"
            // glyphs between are hidden.
            s32 j;
            for (j = 0; j < SPR_COLS(s) && SPR_POS(s)[0][1] >= SPR_POS(s)[j][1]; j++)
                ;
            s->tiles[j] = HAL_MATERR;
            s->tiles[j - 1] = HAL_MATERR;
            s->tiles[j - 2] = HAL_MATERR;
            s->x = (f32)(-barW / 2 - SPR_POS(s)[j - 1][0]);
            tmp = SPR_POS(s)[j - 1][0] + barW;
            for (; j < SPR_COLS(s); j++) {
                SPR_POS(s)[j][0] += (s16)tmp;
                SPR_POS(s)[j][1] = SPR_POS(s)[0][1];
            }
        }
        if (goalEnd > 0 && (f32)goalEnd > s->y)
            s->y = (f32)tmp + s->y;     // quirk: a 0x400 row above changes tmp
        else if (goalEnd > 0)
            s->y = (f32)((viewH / 2 - y) / 2 - goalEnd) + s->y;
        else
            s->y = (f32)(-y / 2) + s->y;
#ifdef RE_ENHANCEMENTS
        s->x *= scaleX;
        s->y *= scaleY;
        s->scaleX *= scaleX;
        s->scaleY *= scaleY;
#endif
    }
    if (n > 0 && h->menuState == PAUSEMENU_OPEN) {
        MENU_SPR(h)[n - 1].next = view->bitmaps;
        if (MENU_SPR(h)[n - 1].next != NULL)
            MENU_SPR(h)[n - 1].next->prev = &MENU_SPR(h)[n - 1];
        MENU_SPR(h)[0].prev = NULL;
        view->bitmaps = &MENU_SPR(h)[0];
    }

    // Backdrop one unit in front of the camera (the frame computed first is overwritten).
    ObjFrame f;
    HalMatrix* cam = &Viewport_Camera(0)->view;
    Frame_FromMatrix(&f, cam);
    f.pos.x = f.pos.x + f.fwd.x;
    f.pos.y = f.pos.y + f.fwd.y;
    f.pos.z = f.pos.z + f.fwd.z;
    Frame_ToMatrix(&h->menuNode.local, &f, 1.0f);
    hal_MemCopy(&h->menuNode.local, cam, 0x30);
    f32* m = (f32*)&h->menuNode.local;
    hal_MtxAddTranslation(&h->menuNode.local, m[2], m[5], m[8]);
    f32 a = h->menuFade / 0.5f;
    if (a > 1.0f)
        a = 1.0f;
    h->menuRgba[3] = (u8)(s32)(128.0f * a);
#ifdef RE_ENHANCEMENTS
    {
        // The backdrop covers a 4:3 view. A wide screen shows more to the sides (hal_view.c): widen it by as much.
        const f32 aspect = g_halAspect;   // g_halAspect, width / height
        const s16 half = aspect > 1.334f ? (s16)(256.0f * aspect / 1.3333334f) + 8 : 0x100;
        h->menuVerts[0][0] = h->menuVerts[3][0] = (s16)-half;
        h->menuVerts[1][0] = h->menuVerts[2][0] = half;
    }
#endif
    Hud_PushNode(args->drawList[VPLIST_COCKPIT], &h->menuNode);

    // Logo: grows and turns half round with the fade, wobbles; shown front or back by angle.
    f32 scale = (f32)((1.0 - (crt_cos((double)(h->menuFade * HUD_PI)) + 1.0) / 2.0) * (double)0.18f);
    f32 angle = (f32)((1.0 - (crt_cos((double)(h->menuFade * HUD_PI)) + 1.0) / 2.0) * 360.0);
    if (!(scale > 0.01f))
        return;
    g_LogoDir.x = (f32)crt_sin((double)h->logoSpin);
    g_LogoDir.y = (f32)crt_cos((double)h->logoSpin);
    g_LogoDir.z = 0.0f;
    hal_VecNormalize(&g_LogoDir);
    s32 front = angle > 90.0f && angle < 270.0f;
    HalVec3 v;
    double w = crt_sin((double)(h->time * 30.0f / 39.0f)) * 2.5;
    v.x = (f32)((crt_sin((double)(h->time * 30.0f / 67.0f)) * (double)1.2f + w) * (double)0.8f);
    double ang = (double)angle;
    w = crt_sin((double)(h->time * 30.0f / 47.0f)) * 2.5;
    v.y = (f32)((crt_sin((double)(h->time * 30.0f / 53.0f)) * (double)1.1f + w) * (double)0.8f + ang);
    v.z = 0.0f;
    ModelNode* node = &((ModelInst*)h->logo)->nodes[0];
    hal_MtxSetScale(&node->local, scale, scale, scale);
    hal_MtxRotateX(&node->local, v.x);
    hal_MtxRotateY(&node->local, v.y + (front ? 0.0f : 180.0f));
    hal_MtxAddTranslation(&node->local, 0.0f, 0.0f, 1.0f);
    Hud_PushNode(args->drawList[VPLIST_SCREEN], node);
    if (h->logoWnd != NULL) {
        h->logoWnd->fn->lights = g_LogoLights;
        v.x = (f32)(crt_cos((double)(h->time * 30.0f * 1.1f * HUD_PI / 180.0f)) * (double)0.1f);
        v.y = (f32)(crt_sin((double)(h->time * 30.0f * 1.3f * HUD_PI / 180.0f)) * (double)0.1f);
        v.z = (f32)(crt_sin((double)(h->time * 30.0f * HUD_PI / 180.0f)) * (double)0.1f - 0.0);
        Glow_MapCanopy(h->logoWnd->fn, &node->local, &v);
    }
#ifndef RE_FIXES
    // Quirk: the view is the world's (viewport 0), and its lights are the level's sun, which nothing links again: from the
    // first pause on the world has no sun.
    view->lights = NULL;
#endif
}
RE_HOOK(0x0047D455, Hud_Draw);

// 0x0047eecc: counts the level's goal slots and creates the HUD object.
void __cdecl Hud_Create(void)
{
    s32 n = 0;
    for (s32 i = 0; i < 4; i++) {
        if (g_LevelGoalSlots[g_CurrentLevelId * 4 + i] != 0)
            n++;
    }
    g_HudNumGoals = (u8)n;
    g_HudObj = Obj_Create(Hud_Handler, NULL, OBJF_NO_MEM, 100);
}
RE_HOOK(0x0047EECC, Hud_Create);

// 0x0047ef36
void __cdecl Hud_Reset(void)
{
    msg_SendToList(g_HudObj, MSG_RESET, NULL);
    Radar_Reset();
}
RE_HOOK(0x0047EF36, Hud_Reset);

// 0x0047ef53 (was Hud_ShowMessage): starts a screen wipe in colour (RGBA; alpha != 0 wipes
// out instead of in) at rate per second (GameLoop.c binds it as Fade_Request).
void __cdecl Hud_StartWipe(u32* colour, f32 rate)
{
    *(u32*)g_WipeColour = *colour;
    msg_SendToList(g_HudObj, MSG_HIT, &rate);
}
RE_HOOK(0x0047EF53, Hud_StartWipe);

// 0x0047ef78: health / max health, 0 when dead.
f32 __cdecl Player_GetHealthFraction(s32 player)
{
    if (Player_Craft(player)->health <= 0.0f)
        return 0.0f;
    return Player_Craft(player)->health / Player_Craft(player)->maxHealth;
}
RE_HOOK(0x0047EF78, Player_GetHealthFraction);

// 0x0047efc0: damage smoke emitter at `at`, attached to objId unless 0xffff. life < 0 makes
// plain fire sprites (20 explosion frames, no colours) with life -life. Particle size grows from
// size/8 to size/6.
u16 __cdecl Craft_SpawnSmoke(u16 objId, ObjBody* at, f32 life, f32 rate, f32 size)
{
    ParticleEmitterParams p;
    Particle_InitParams(&p, at, 0);
    p.frames = g_ExplosionTex;
    p.numFrames = 0xb;
    p.pad6e = 0x1e00;
    p.colors = particle_colors + 0x10;
    p.numColors = 0x10;
    p.flags |= PF_RANDOM_FLIP | PF_CLAMP_ANIM;
    if (life < 0.0f) {
        p.numFrames = 0x14;
        p.pad6e = 0;
        p.colors = NULL;
        p.numColors = 0;
        p.flags &= (u16)~PF_CLAMP_ANIM;
        life = -life;
    }
    p.sizeStart = (u16)(s32)(size / 8.0f * 256.0f);
    p.sizeEnd = (u16)(s32)(size / 6.0f * 256.0f);
    p.unk58 = 1.0f;
    p.vel[2] = 0.0f;
    p.vel[0] = p.vel[2];
    p.vel[1] = 0.0f;
    p.spreadDir = 0;
    p.spreadSide = 0;
    p.spawnRadius = 0.0f;
    p.drag = 0.8f;
    p.meshFlags |= HALOBJ_QUALITY_BOTH(4);
    p.rate = rate;
    p.life = life;
    u16 id = Particle_CreateEmitter(&p);
    if (objId != NODE_NIL) {
        f32 offset[3] = { 0.0f, 0.0f, 0.0f };
        Particle_AttachEmitter(id, objId, offset, 0.0f);
    }
    return id;
}
RE_HOOK(0x0047EFC0, Craft_SpawnSmoke);
