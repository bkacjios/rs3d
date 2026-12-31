// RE_EDITOR: the C half of the level editor (see editor.h): its state, the level's files, the hooks in the game loop,
// the camera and the actors' models.
#ifdef RE_EDITOR
#include <windows.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
FILE* re_fopen(const char* path, const char* mode);   // linux/files.c: the game's Windows paths
#define fopen re_fopen
#endif

#include "re/hook.h"
#include "re/mods.h"
#include "main/object.h"
#include "main/extern.h"
#include "main/camera.h"
#include "craft/craft.h"
#include "main/game.h"
#include "dx_glue/menu_scale.h"
#include "dx_glue/windowed.h"
#include "editor/editor.h"
#include "editor/edui.h"
#include "editor/editor_terrain.h"
#include "editor/hangar_gpu.h"

RE_FUNC(0x005873F0, u32, __stdcall, ed_GetResourceLength, (int group, const char* name));
RE_FUNC(0x00586E60, int, __stdcall, ed_LoadResource, (u32 thread, u16* asyncStatus, int group, const char* name, u16 flags));
RE_FUNC(0x00587500, u8, __stdcall, ed_GetData, (u32 thread, u16* asyncStatus, int slot, u32 offset, u32 length, void* dest));
RE_FUNC(0x005872D0, u8, __stdcall, ed_UnloadResource, (u32 thread, int slot));
RE_FUNC(0x004706D7, ModelInst*, __cdecl, ed_ModelCreateInst, (const char* name));
RE_FUNC(0x004710E0, void, __cdecl, ed_ModelFreeInst, (ModelInst* inst));
RE_FUNC(0x004715B2, s32, __cdecl, ed_ModelDraw, (void* view, ModelInst* inst, ObjFrame* frame, f32 scale));
RE_FUNC(0x005685F0, void, __thiscall, ed_MtxPreScale, (HalMatrix* m, f32 x, f32 y, f32 z));
RE_FUNC(0x00568580, void, __thiscall, ed_MtxAddTranslation, (HalMatrix* m, f32 x, f32 y, f32 z));
f32 __cdecl World_GetHeight(f32 x, f32 z, void* cache, WorldHit* out);              // world/world.c
s32 __cdecl World_LineOfSight(HalVec3* from, HalVec3* delta, void* cache, WorldHit* out);
const char* __cdecl Frontend_GetTurretModelName(u8 objType);                         // frontend/cutscene.c

RE_VAR(0x00796628, void *, g_hMainWnd);  // the game's window
#define ed_ViewportFov    (g_Viewports[0].view.hal.fovDeg)
#define ED_VIEWPORT0_VIEW ((void*)&g_Viewports[0].view)      // as Camera_Frame passes it
enum { LOOP_EXIT_FLAG = 0x40, LOOP_PAUSED_FLAG = 0x01 };

static const char* const kPlayMod = "_editor_play";
static const char* const kLevelNames[ED_LEVELS] = {
    "Mos Eisley", "Barkhesh", "Nonnah", "Corellia", "Gerrard V", "Jade Moon", "Construction Yards", "Kile II",
    "Kessel (train)", "Kessel (bunkers)", "Taloraan", "Fest", "Chandrila", "Sullust", "Moff Seerdon", "Calamari",
    "Beggar's Canyon", "Death Star trench", "Battle of Hoth", "Test level",
};

static EdState s_ed = {.level = -1, .docLevel = -1, .selIndex = -1};
static int s_enabled;
static int s_startLevel;
static volatile int s_next = -1;    // level to load when the loop ends, -2 leave
static volatile int s_editing;
static volatile LONG s_sceneRect[4];
static int s_wantPlay;              // the next load is the play mode

// models of kind 0 (actors), one per record, NULL where none could be made
static ModelInst** s_inst;
static float* s_radius;
static const void** s_def;              // what each instance's def was when it was made (CheckModels)
static int s_numInst;

EdState* ed_State(void) { return &s_ed; }
int editor_Enabled(void) { return s_enabled; }
int editor_Editing(void) { return s_editing; }
volatile int ed_farView;
int editor_FarView(void) { return ed_farView && s_editing; }
const char* ed_LevelName(int level) { return level >= 0 && level < ED_LEVELS ? kLevelNames[level] : "?"; }
static char LevelChar(int level) { return (char)(level < 10 ? '0' + level : 'a' + level - 10); }

void ed_SetStatus(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_ed.status, sizeof s_ed.status, fmt, ap);
    va_end(ap);
    re_Log("editor: %s\n", s_ed.status);
}

void ed_SetProblem(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_ed.status, sizeof s_ed.status, fmt, ap);
    va_end(ap);
    re_LogAt(RE_LOG_ERROR, "editor: %s\n", s_ed.status);
}

#ifdef RE_EDITOR_START
static int HasWord(const char* cmd, const char* word)
{
    const size_t n = strlen(word);
    for (const char* p = cmd; (p = strstr(p, word)) != NULL; p += n)
        if ((p == cmd || p[-1] == ' ') && (p[n] == 0 || p[n] == ' '))
            return 1;
    return 0;
}
#endif

void editor_ParseCommandLine(const char* cmd)
{
    if (cmd == NULL)
        cmd = "";
    const char* p = strstr(cmd, "-editor");
#ifdef RE_EDITOR_START      // this program is the editor; -game: the game
    if (p == NULL && HasWord(cmd, "-game"))
        return;
#else
    if (p == NULL)
        return;
#endif
    s_enabled = 1;
    if (p) {
        p += 7;
        while (*p == ' ')
            p++;
        if (*p >= '0' && *p <= '9')
            s_startLevel = atoi(p);
    }
    if (s_startLevel < 0 || s_startLevel >= ED_LEVELS)
        s_startLevel = 0;
    snprintf(s_ed.mod, sizeof s_ed.mod, "editor");
    const char* m = strstr(cmd, "-mod ");
    if (m) {
        m += 5;
        while (*m == ' ')
            m++;
        int n = 0;
        while (m[n] && m[n] != ' ' && n < (int)sizeof s_ed.mod - 1)
            n++;
        memcpy(s_ed.mod, m, (size_t)n);
        s_ed.mod[n] = 0;
    }
    s_next = s_startLevel;
    re_Log("editor: on, level %d, mod %s\n", s_startLevel, s_ed.mod);
}

// ---- the loop of levels (GameLoop.c) ----

void Settings_EditorDefaults(void);     // pc/pc_profile.c

// Without the front end no pilot logs in, and the controls are a pilot's: an editor pilot with the game's defaults for a
// new pilot, in memory only. The real pilots' files are not read or written.
void editor_SetupPilot(void)
{
    Settings_EditorDefaults();
    re_Log("editor: default controls of a new pilot\n");
}

int editor_NextLevel(void)
{
    const int next = s_next;
    s_next = -1;
    if (next == -2)
        return -1;
    if (next >= 0)
        return next;
    return s_ed.level >= 0 ? s_ed.level : s_startLevel;   // the mission ended by itself: edit it again
}

int editor_Craft(void) { return 0; }

void editor_BeforeLoad(void)
{
    s_ed.mode = s_wantPlay ? ED_PLAY : ED_EDIT;
    s_wantPlay = 0;
    const char* roots[2] = {kPlayMod, s_ed.mod};
    if (s_ed.mode == ED_PLAY)
        mods_SetRoots(roots, 2);
    else
        mods_SetRoots(roots + 1, 1);
}

static void FreeModels(void)
{
    edgpu_Reset();
    for (int i = 0; i < s_numInst; i++)
        if (s_inst[i])
            ed_ModelFreeInst(s_inst[i]);
    free(s_inst);
    free(s_radius);
    free(s_def);
    s_inst = NULL;
    s_radius = NULL;
    s_def = NULL;
    s_numInst = 0;
}

// The model that an actor's handler creates when its type chooses it in code (src/objects/*.c, Model_CreateInst on spawn;
// alive, not the wreck). NULL: the handler takes the record's model (+0x5c), or the type has no model.
static const char* ed_TypeModel(const LevelDatRec* r)
{
    switch (LevelDat_Type(r)) {
    case 0x0c: return "tie_fighter";
    case 0x12: return "tie_inter";
    case 0x13: return "tie_bomber";
    case 0x29: return "tie_d";
    case 0x43: return "v_tcc_hi";
    case 0x0d: return "i_gtu_hi";
    case 0x1e: return "i_mtu_hi";
    case 0x28: return "megaturret";
    case 0x41: return "r_tur_hi";
    case 0x42: return "b_ttu_hi";
    case 0x0e: return "probe_droid";
    case 0x0f: return "atat";
    case 0x1f: return "atst";
    case 0x47: return "atpt_imp";
    case 0x24: return "imp_shuttle";
    case 0x2c: return "v_hls_hi";
    case 0x48: return "mshuttle";
    case 0x4d: return "raptor";
    case 0x25: return "tankdroid";
    case 0x27:                                  // wingmen: the craft (Wingmen.c)
        switch ((s32)LevelDat_U32(r, 0x8c)) {
        case 1: return "wmywng";
        case 2: return "wmawng";
        case 3: return "wmvwng";
        case 4: return "wmspdr";
        case 5: return "wmfalc";
        case 6: return "tie";
        case 7: return "t16";
        default: return "wmxwng";
        }
    case 0x2a: return "b_lrsp";
    case 0x2b: return "reb_transport";
    case 0x2d: return "cargo_v01";
    case 0x2e: return "r_combat";
    case 0x2f: return "tr_engine";
    case 0x30: return "tr_defense";
    case 0x31: return "tr_container";
    case 0x34: return "r_tr_engine";
    case 0x35: return "r_tr_cargo";
    case 0x32: return "shield";
    case 0x37: return "wrld_dvstr";
    case 0x3b: return "gt_strun";
    case 0x3c: return "gt_rprun";
    case 0x50: return "gt_iburun";
    case 0x3d: return "gt_civrun";
    case 0x3e: return "assault_boat";
    case 0x40: return "waveskimmer";
    case 0x4c: return "r_pow";
    default: return NULL;
    }
}

int ed_ActorModel(int kind, int index, char* out, int size)
{
    if (kind != 0 || index < 0 || index >= s_ed.doc.count[0])
        return 0;
    const LevelDatRec* r = &s_ed.doc.recs[0][index];
    const char* name = ed_TypeModel(r);
    if (name == NULL)
        name = (LevelDat_U32(r, 0x4c) & 2) ? NULL : LevelDat_String(r, 0x5c);
    if (name == NULL || name[0] == 0)
        name = Frontend_GetTurretModelName((u8)LevelDat_Type(r));
    if (name == NULL || name[0] == 0)
        return 0;
    snprintf(out, (size_t)size, "%s", name);
    return 1;
}

// The box its model's collision shapes fill (ModelDef.shapes: boxes and cylinders, all taken in the root's space), and
// the model's matrix: m[0..8] row-major (scale in it), m[9..11] the place. 0: no model, or no shapes.
int ed_ActorBounds(int kind, int index, float m[12], float lo[3], float hi[3])
{
    if (kind != 0 || index < 0 || index >= s_numInst || s_inst[index] == NULL)
        return 0;
    const ModelDef* def = (const ModelDef*)s_inst[index]->def;
    const ModelShape* sh = def->shapes;
    if (sh == NULL)
        return 0;
    int any = 0;
    for (; sh->node != 0xff && (sh->type == MODELSHAPE_BOX || sh->type == MODELSHAPE_CYLINDER); sh++) {
        float a[3], b[3];
        if (sh->type == MODELSHAPE_BOX) {
            a[0] = sh->box.min.x; a[1] = sh->box.min.y; a[2] = sh->box.min.z;
            b[0] = sh->box.max.x; b[1] = sh->box.max.y; b[2] = sh->box.max.z;
        } else {
            const float rr = sqrtf(sh->cyl.radius2 > 0 ? sh->cyl.radius2 : 0);
            const float y0 = sh->cyl.base.y, y1 = sh->cyl.base.y + sh->cyl.height;
            a[0] = sh->cyl.base.x - rr; a[1] = y0 < y1 ? y0 : y1; a[2] = sh->cyl.base.z - rr;
            b[0] = sh->cyl.base.x + rr; b[1] = y0 < y1 ? y1 : y0; b[2] = sh->cyl.base.z + rr;
        }
        for (int k = 0; k < 3; k++) {
            if (!any || a[k] < lo[k]) lo[k] = a[k];
            if (!any || b[k] > hi[k]) hi[k] = b[k];
        }
        any = 1;
    }
    if (!any)
        return 0;
    const HalMatrix* mm = (const HalMatrix*)((const u8*)s_inst[index] + 0x28);
    for (int k = 0; k < 9; k++)
        m[k] = mm->m[k];
    m[9] = mm->t.x;
    m[10] = mm->t.y;
    m[11] = mm->t.z;
    return 1;
}

int ed_ActorRadius(int kind, int index, float* radius)
{
    if (kind != 0 || index < 0 || index >= s_numInst || s_inst[index] == NULL)
        return 0;
    *radius = s_radius[index];
    return 1;
}

static void PlaceModel(int i)
{
    ModelInst* inst = s_inst[i];
    const LevelDatRec* r = &s_ed.doc.recs[0][i];
    HalMatrix* m = (HalMatrix*)((u8*)inst + 0x28);      // the root node's matrix, as WorldActor_Handler does
    hal_MtxSetRotX(m, LevelDat_F32(r, 0x1c));
    hal_MtxRotateY(m, LevelDat_F32(r, 0x20));
    hal_MtxRotateZ(m, LevelDat_F32(r, 0x24));
    float sx = LevelDat_F32(r, 0x28), sy = LevelDat_F32(r, 0x2c), sz = LevelDat_F32(r, 0x30);
    if (sx == 0.0f && sy == 0.0f && sz == 0.0f)
        sx = sy = sz = 1.0f;
    ed_MtxPreScale(m, sx, sy, sz);
    ed_MtxAddTranslation(m, LevelDat_F32(r, 0x10), LevelDat_F32(r, 0x14), LevelDat_F32(r, 0x18));
    float s = fabsf(sx);
    if (fabsf(sy) > s) s = fabsf(sy);
    if (fabsf(sz) > s) s = fabsf(sz);
    s_radius[i] = ((ModelDef*)inst->def)->sphereScale * s;
}

static void MakeModel(int i)
{
    char name[64];
    if (s_inst[i]) {
        ed_ModelFreeInst(s_inst[i]);
        s_inst[i] = NULL;
    }
    if (!ed_ActorModel(0, i, name, sizeof name) || LevelDat_Type(&s_ed.doc.recs[0][i]) == 0xffff)
        return;
    ModelInst* inst = ed_ModelCreateInst(name);
    if (inst == NULL)
        return;
    inst->flags |= 0x20;        // INSTF_KEEP_SPHERE
    s_inst[i] = inst;
    s_def[i] = inst->def;
    PlaceModel(i);
}

// Something wrote over an actor's model once (its def was 0, and PlaceModel read through it), and what did is not known. So the
// models are looked at several times a frame: a damaged one is reported, with what is in it and since when, and made anew. The
// old one is not freed: its block cannot be trusted.
static void CheckModels(const char* since)
{
    for (int i = 0; i < s_numInst; i++) {
        const ModelInst* inst = s_inst[i];
        if (inst == NULL || (const void*)inst->def == s_def[i])
            continue;
        const u32* w = (const u32*)inst;
        char name[64];
        if (!ed_ActorModel(0, i, name, sizeof name))
            snprintf(name, sizeof name, "?");
        re_LogAt(RE_LOG_ERROR, "editor: the model of actor %d (%s) at %p was overwritten %s; it is made anew\n", i, name, (const void*)inst, since);
        if ((inst->flags & INSTF_POOLED) == 0)
            re_Log("editor:   before it %08x %08x %08x %08x\n", w[-4], w[-3], w[-2], w[-1]);
        re_Log("editor:   in it %08x %08x %08x %08x %08x %08x %08x %08x\n", w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7]);
        s_inst[i] = NULL;
        MakeModel(i);
    }
}

void ed_ActorsChanged(void)
{
    if (s_ed.level < 0)
        return;
    FreeModels();
    s_numInst = s_ed.doc.count[0];
    s_inst = calloc((size_t)s_numInst + 1, sizeof *s_inst);
    s_radius = calloc((size_t)s_numInst + 1, sizeof *s_radius);
    s_def = calloc((size_t)s_numInst + 1, sizeof *s_def);
    for (int i = 0; i < s_numInst; i++)
        MakeModel(i);
}

void ed_ActorChanged(int kind, int index)
{
    s_ed.dirty = 1;
    if (kind != 0 || index < 0 || index >= s_numInst)
        return;
    MakeModel(index);
}

// The terrain as edited, over a reload of the same level (Play and Stop read the level anew, from the saved files).
static void* s_terStash;
static size_t s_terStashSize;
static int s_terStashLevel = -1, s_terStashChanged;

// A file of the level's resource group as the game reads it (with the mods' replacements), malloc'ed; NULL none.
u8* ed_ReadResource(const char* path, u32* size)
{
    *size = ed_GetResourceLength(g_LevelResGroup, path);
    if (*size == 0)
        return NULL;
    u8* bytes = malloc(*size);
    if (!bytes)
        return NULL;
    const int slot = ed_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, path, 0);
    ed_GetData(g_GameThreadId, NULL, slot, 0, *size, bytes);
    ed_UnloadResource(g_GameThreadId, slot);
    return bytes;
}

static int LoadDoc(int level)
{
    char path[64];
    snprintf(path, sizeof path, "level/lv_%c/dat", LevelChar(level));
    const u32 size = ed_GetResourceLength(g_LevelResGroup, path);
    if (size == 0)
        return 0;
    u8* bytes = malloc(size);
    const int slot = ed_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, path, 0);
    ed_GetData(g_GameThreadId, NULL, slot, 0, size, bytes);
    ed_UnloadResource(g_GameThreadId, slot);
    LevelDat_Free(&s_ed.doc);
    const int ok = LevelDat_Parse(&s_ed.doc, bytes, size);
    free(bytes);
    s_ed.docLevel = ok ? level : -1;
    s_ed.dirty = 0;
    s_ed.selIndex = -1;
    return ok;
}

static void CameraToStart(void)
{
    // behind and above the player's start, looking the same way (an actor's yaw turns its +z towards +x; a camera's
    // the other way)
    for (int i = 0; i < s_ed.doc.count[0]; i++) {
        const LevelDatRec* r = &s_ed.doc.recs[0][i];
        if (LevelDat_Type(r) != 1)
            continue;
        const float yaw = LevelDat_F32(r, 0x20);
        const float a = yaw * 3.14159265f / 180.0f;
        s_ed.cam.yaw = -yaw;
        s_ed.cam.pitch = 20.0f;
        s_ed.cam.pos[0] = LevelDat_F32(r, 0x10) - sinf(a) * 8.0f;
        s_ed.cam.pos[1] = LevelDat_F32(r, 0x14) - 4.0f;
        s_ed.cam.pos[2] = LevelDat_F32(r, 0x18) - cosf(a) * 8.0f;
        break;
    }
    // RE_EDITOR_CAM="x y z yaw pitch" (as the status bar shows them): a view of one's own, the same each time (to compare
    // builds by RE_RT_STATS, say).
    const char* env = getenv("RE_EDITOR_CAM");
    float c[5];
    if (env && sscanf(env, "%f %f %f %f %f", &c[0], &c[1], &c[2], &c[3], &c[4]) == 5) {
        memcpy(s_ed.cam.pos, c, sizeof s_ed.cam.pos);
        s_ed.cam.yaw = c[3];
        s_ed.cam.pitch = c[4];
    }
}

void editor_LevelLoaded(void)
{
    edui_Init(g_hMainWnd);
    const int level = (int)g_CurrentLevelId;
    const int newLevel = s_ed.docLevel != level;
    s_ed.level = level;
    if (s_ed.mode == ED_EDIT) {
        if (newLevel) {
            if (!LoadDoc(level))
                ed_SetProblem("lv_%c/dat could not be read", LevelChar(level));
            else
                ed_SetStatus("%s: %d actors", ed_LevelName(level), s_ed.doc.count[0]);
            if (s_ed.cam.speed == 0.0f) {
                s_ed.cam.speed = 8.0f;
                s_ed.cam.fovDeg = 65.0f;
            }
            CameraToStart();
        }
        g_LoopFlags |= LOOP_PAUSED_FLAG;
        ed_ActorsChanged();
        if (!ter_Load(level))
            re_Log("editor: the terrain of level %d could not be read for editing\n", level);
        else if (s_terStash && s_terStashLevel == level && !newLevel && s_terStashSize == ter_StateSize()) {
            ter_LoadState(s_terStash);   // as it was edited before Play
            if (!s_terStashChanged)
                ter_Saved();
        }
        free(s_terStash);
        s_terStash = NULL;
        s_terStashLevel = -1;
        s_editing = 1;
    }
}

void editor_LevelUnloading(void)
{
    s_editing = 0;
    if (ter_Loaded() && ter_AnyEdited()) {
        free(s_terStash);
        s_terStashSize = ter_StateSize();
        s_terStash = malloc(s_terStashSize);
        if (s_terStash) {
            ter_SaveState(s_terStash);
            s_terStashLevel = s_ed.docLevel;
            s_terStashChanged = ter_Changed();
        }
    }
    ter_Free();
    FreeModels();
}

void ed_RequestLevel(int level)
{
    if (level < 0 || level >= ED_LEVELS)
        return;
    s_next = level;
    g_LoopFlags |= LOOP_EXIT_FLAG;
}

static int MakeDirs(const char* path)   // every folder of path (up to its last '\\')
{
    char p[MAX_PATH];
    snprintf(p, sizeof p, "%s", path);
    for (char* c = p; *c; c++) {
        if (*c != '\\')
            continue;
        *c = 0;
        CreateDirectoryA(p, NULL);
        *c = '\\';
    }
    return 1;
}

static int WriteDoc(const char* mod)
{
    if (s_ed.docLevel < 0)
        return 0;
    char path[MAX_PATH];
    snprintf(path, sizeof path, "mods\\%s\\data\\level\\lv_%c\\dat", mod, LevelChar(s_ed.docLevel));
    MakeDirs(path);
    u32 size;
    u8* bytes = LevelDat_Write(&s_ed.doc, &size);
    FILE* f = fopen(path, "wb");
    int ok = f != NULL && fwrite(bytes, 1, size, f) == size;
    if (f)
        ok &= fclose(f) == 0;
    free(bytes);
    if (!ok) {
        ed_SetProblem("could not write %s", path);
        return 0;
    }
    if (ter_AnyEdited()) {   // the terrain beside it: "hmp"
        u32 n;
        u8* map = ter_Write(&n);
        snprintf(path, sizeof path, "mods\\%s\\data\\level\\lv_%c\\hmp", mod, LevelChar(s_ed.docLevel));
        f = map ? fopen(path, "wb") : NULL;
        ok = f != NULL && fwrite(map, 1, n, f) == n;
        if (f)
            ok &= fclose(f) == 0;
        free(map);
        if (!ok)
            ed_SetProblem("could not write %s", path);
    }
    return ok;
}

int ed_Save(void)
{
    if (!WriteDoc(s_ed.mod))
        return 0;
    s_ed.dirty = 0;
    ter_Saved();
    ed_SetStatus("saved mods\\%s\\data\\level\\lv_%c\\dat", s_ed.mod, LevelChar(s_ed.docLevel));
    return 1;
}

void ed_RequestPlay(void)
{
    if (s_ed.mode != ED_EDIT || s_ed.level < 0)
        return;
    if (!WriteDoc(kPlayMod))
        return;
    s_wantPlay = 1;
    s_next = s_ed.level;
    g_LoopFlags |= LOOP_EXIT_FLAG;
}

void ed_RequestStop(void)
{
    if (s_ed.mode != ED_PLAY)
        return;
    s_next = s_ed.level;
    g_LoopFlags |= LOOP_EXIT_FLAG;
}

void ed_RequestQuit(void)
{
    s_next = -2;
    g_LoopFlags |= LOOP_EXIT_FLAG;
}

// ---- camera ----

// As the game's cameras (Mtx_SetEulerRot without roll): +y of the world is down, a camera looks along its +z with its +x to
// the right and its +y down; yaw > 0 turns to -x, pitch > 0 looks down. up is the camera's -y.
void ed_CameraBasis(float right[3], float up[3], float fwd[3])
{
    const float h = s_ed.cam.yaw * 3.14159265f / 180.0f, e = s_ed.cam.pitch * 3.14159265f / 180.0f;
    const float sh = sinf(h), ch = cosf(h), se = sinf(e), ce = cosf(e);
    right[0] = ch;
    right[1] = 0.0f;
    right[2] = sh;
    up[0] = -sh * se;
    up[1] = -ce;
    up[2] = ch * se;
    fwd[0] = -sh * ce;
    fwd[1] = se;
    fwd[2] = ch * ce;
}

void editor_AfterCamera(void)
{
    if (!s_editing)
        return;
    // The player's craft, made at player_StartPosition with the mission, is no object of the level: not drawn while it
    // is edited (CRAFTST_HIDDEN). Play loads it anew.
    g_Players[0].craftVars.statusFlags |= 0x100;
    Camera* cam = Viewport_ActiveCamera(0);
    if (cam == NULL)
        return;
    float r[3], u[3], f[3];
    ed_CameraBasis(r, u, f);
    HalMatrix* m = &cam->view;      // camera to world: its columns are the camera's axes (+y down)
    m->m[0] = r[0]; m->m[1] = -u[0]; m->m[2] = f[0];
    m->m[3] = r[1]; m->m[4] = -u[1]; m->m[5] = f[1];
    m->m[6] = r[2]; m->m[7] = -u[2]; m->m[8] = f[2];
    m->t.x = s_ed.cam.pos[0];
    m->t.y = s_ed.cam.pos[1];
    m->t.z = s_ed.cam.pos[2];
    cam->pos = m->t;
    ed_ViewportFov = s_ed.cam.fovDeg;
    Camera_ApplyView(ED_VIEWPORT0_VIEW, cam);
}

void editor_Draw(void* drawMsg)
{
    if (!s_editing)
        return;
    void* view = *(void**)drawMsg;
    CheckModels("by the game's own work");
    for (int i = 0; i < s_numInst; i++) {
        if (s_inst[i] == NULL)
            continue;
        const LevelDatRec* r = &s_ed.doc.recs[0][i];
        ObjFrame frame;
        memset(&frame, 0, sizeof frame);
        frame.pos.x = LevelDat_F32(r, 0x10);
        frame.pos.y = LevelDat_F32(r, 0x14);
        frame.pos.z = LevelDat_F32(r, 0x18);
        PlaceModel(i);
        ed_ModelDraw(view, s_inst[i], &frame, s_radius[i]);
    }
}

int editor_BlocksGameInput(void) { return s_editing; }    // in play mode the game has everything

// ---- the picture ----

void ed_SetSceneRect(int x, int y, int w, int h)
{
    InterlockedExchange(&s_sceneRect[0], x);
    InterlockedExchange(&s_sceneRect[1], y);
    InterlockedExchange(&s_sceneRect[2], w);
    InterlockedExchange(&s_sceneRect[3], h);
}

int editor_SceneRect(int* x, int* y, int* w, int* h)
{
    if (!s_editing || s_sceneRect[2] <= 0 || s_sceneRect[3] <= 0)
        return 0;
    *x = s_sceneRect[0];
    *y = s_sceneRect[1];
    *w = s_sceneRect[2];
    *h = s_sceneRect[3];
    return 1;
}

// The picture over the scene: as large as it takes to cover it, the rest cut off (no black bars, as Unity's scene).
void editor_CoverPicture(int rw, int rh, int picW, int picH, int* x, int* y, int* w, int* h)
{
    if (picW <= 0 || picH <= 0) {
        *x = *y = 0;
        *w = rw;
        *h = rh;
        return;
    }
    const double sx = (double)rw / picW, sy = (double)rh / picH, k = sx > sy ? sx : sy;
    *w = (int)(picW * k + 0.5);
    *h = (int)(picH * k + 0.5);
    *x = (rw - *w) / 2;
    *y = (rh - *h) / 2;
}

void ed_PictureRect(float* x, float* y, float* w, float* h)
{
    s32 rx = s_sceneRect[0], ry = s_sceneRect[1], rw = s_sceneRect[2], rh = s_sceneRect[3];
    s32 px, py, pw, ph;
    editor_CoverPicture(rw, rh, menuScale_Width(), menuScale_Height(), &px, &py, &pw, &ph);
    *x = (float)(rx + px);
    *y = (float)(ry + py);
    *w = (float)pw;
    *h = (float)ph;
}

static float Aspect(void)
{
    float x, y, w, h;
    ed_PictureRect(&x, &y, &w, &h);
    return h > 0 ? w / h : 4.0f / 3.0f;
}

void ed_ViewMatrices(float view[16], float proj[16])
{
    float r[3], u[3], f[3];
    ed_CameraBasis(r, u, f);
    const float* p = s_ed.cam.pos;
    memset(view, 0, 16 * sizeof(float));
    for (int i = 0; i < 3; i++) {   // column-major: rows of the rotation are the camera's axes
        view[i * 4 + 0] = r[i];
        view[i * 4 + 1] = u[i];
        view[i * 4 + 2] = f[i];
    }
    view[12] = -(r[0] * p[0] + r[1] * p[1] + r[2] * p[2]);
    view[13] = -(u[0] * p[0] + u[1] * p[1] + u[2] * p[2]);
    view[14] = -(f[0] * p[0] + f[1] * p[1] + f[2] * p[2]);
    view[15] = 1.0f;
    const float n = 0.1f, fa = 2000.0f;
    const float t = 1.0f / tanf(s_ed.cam.fovDeg * 3.14159265f / 360.0f);
    memset(proj, 0, 16 * sizeof(float));
    proj[0] = t / Aspect();          // left-handed, z 0..1
    proj[5] = t;
    proj[10] = fa / (fa - n);
    proj[11] = 1.0f;
    proj[14] = -n * fa / (fa - n);
}

int ed_ScreenRay(float sx, float sy, float origin[3], float dir[3])
{
    float x, y, w, h;
    ed_PictureRect(&x, &y, &w, &h);
    if (w <= 0 || h <= 0 || sx < x || sy < y || sx >= x + w || sy >= y + h)
        return 0;
    const float nx = (sx - x) / w * 2.0f - 1.0f, ny = 1.0f - (sy - y) / h * 2.0f;
    const float t = tanf(s_ed.cam.fovDeg * 3.14159265f / 360.0f);
    float r[3], u[3], f[3];
    ed_CameraBasis(r, u, f);
    float len = 0;
    for (int i = 0; i < 3; i++) {
        dir[i] = f[i] + r[i] * nx * t * (w / h) + u[i] * ny * t;
        len += dir[i] * dir[i];
        origin[i] = s_ed.cam.pos[i];
    }
    len = sqrtf(len);
    for (int i = 0; i < 3; i++)
        dir[i] /= len;
    return 1;
}

int ed_RayTerrain(const float origin[3], const float dir[3], float maxDist, float hit[3])
{
    // in steps: World_LineOfSight walks the map cells of one segment
    const float step = 32.0f;
    for (float d = 0; d < maxDist; d += step) {
        HalVec3 from = {origin[0] + dir[0] * d, origin[1] + dir[1] * d, origin[2] + dir[2] * d};
        HalVec3 delta = {dir[0] * step, dir[1] * step, dir[2] * step};
        WorldHit out;
        memset(&out, 0, sizeof out);
        if (World_LineOfSight(&from, &delta, NULL, &out)) {
            hit[0] = out.pos.x;
            hit[1] = out.pos.y;
            hit[2] = out.pos.z;
            return 1;
        }
    }
    return 0;
}

float ed_GroundHeight(float x, float z)
{
    WorldHit out;
    memset(&out, 0, sizeof out);
    return World_GetHeight(x, z, NULL, &out);
}

// ---- the user interface ----

void ed_UiFrame(float dt);              // editor_ui.cpp

void editor_Frame(float dt)
{
    if (s_editing)
        CheckModels("while the picture was made");
    if (!edui_BeginFrame(dt))
        return;
    ed_UiFrame(dt);
    edui_EndFrame();
    if (s_editing)
        CheckModels("by the editor's windows");
}

int editor_WndProc(void* hwnd, unsigned msg, unsigned wParam, long lParam)
{
    if (!s_enabled)
        return 0;
    const int eaten = edui_WndProc(hwnd, msg, wParam, lParam);   // the user interface sees every message ...
    return s_editing && eaten;                                     // ... but takes none from a mission
}

// ---- names ----

const char* ed_KindName(int kind)
{
    switch (kind) {
    case 0: return "Actors";
    case 2: return "Points";
    case 3: return "Paths";
    case 6: return "Areas";
    case 7: return "Zones";
    default: return "?";
    }
}

const char* ed_TypeName(int kind, uint16_t type)
{
    if (type == 0xffff)
        return "(disabled)";
    if (kind == 3)
        return "Path";
    if (kind == 2)
        return "Point";
    if (kind == 6) {
        switch (type) {
        case 0x04: return "Area (tiles 0x4000)";
        case 0x05: return "Area (tiles 0x8000)";
        case 0x10: return "SoundBox";
        default: return "Area";
        }
    }
    if (kind == 7) {
        switch (type) {
        case 0x18: return "Trigger";
        case 0x19: return "ObjGen";
        default: return "Zone";
        }
    }
    switch (type) {
    case 0x01: return "Player start";
    case 0x0c: case 0x12: case 0x13: case 0x29: case 0x43: return "Tie";
    case 0x0d: case 0x1e: case 0x28: case 0x41: case 0x42: return "Turret";
    case 0x0e: return "ProbeDroid";
    case 0x0f: return "AT-AT";
    case 0x14: return "Destroyable";
    case 0x1f: return "AT-ST";
    case 0x21: return "Yacht";
    case 0x24: case 0x2c: case 0x48: case 0x4d: return "Shuttle";
    case 0x25: return "TankDroid";
    case 0x27: return "Wingman";
    case 0x2a: return "RadarDish";
    case 0x2b: case 0x2d: case 0x2e: return "Convoy";
    case 0x2f: case 0x30: case 0x31: case 0x34: case 0x35: return "Train";
    case 0x32: return "Shield";
    case 0x33: case 0x36: case 0x44: case 0x4b: case 0x4f: return "NonDestructible";
    case 0x37: return "Devastator";
    case 0x3b: case 0x3c: case 0x3d: case 0x50: return "Trooper";
    case 0x3e: case 0x40: return "AttackCraft";
    case 0x46: return "Vehicle";
    case 0x47: return "AT-PT";
    case 0x4a: return "PowerGen";
    case 0x4c: return "TechItem";
    default: return "World object";
    }
}

#endif
