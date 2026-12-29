// Not original: ships that mods bring (mod_ships.h). A line that is wrong is told in rogue_re.log and left out; a ship that would
// stop the game, because its model is missing or has no guns, is left out as a whole.
#ifdef RE_ENHANCEMENTS
#include "re/hook.h"
#include "craft/mod_ships.h"
#include "craft/craft_ctrl.h"
#include "craft/craft_fire.h"
#include "craft/ship_script.h"
#include "frontend/cheats.h"
#include "main/game.h"
#include "main/object.h"
#include "main/renderfx.h"
#include "musyx/types.h"
#include "gsys/gsys.h"
#ifdef RE_STANDALONE
#include "re/mods.h"
#endif

#include <windows.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

RE_FUNC(0x00586E60, s32, __stdcall, modship_LoadResource, (u32 thread, u16* asyncStatus, s32 group, const char* name, u16 flags));
RE_FUNC(0x005872D0, u8, __stdcall, modship_UnloadResource, (u32 thread, s32 slot));
RE_FUNC(0x00587390, u8, __stdcall, modship_ResourceExists, (s32 group, const char* name));
RE_FUNC(0x00587480, u32, __stdcall, modship_ResourceSize, (s32 group, const char* name));
RE_FUNC(0x00587500, u8, __stdcall, modship_GetData, (u32 thread, u16* asyncStatus, s32 slot, u32 offset, u32 length, void* dest));

static ModShip s_ships[MOD_SHIPS_MAX];
static u32 s_numShips;

#ifdef RE_EDITOR
static ModShipTell s_tell;      // the editor reads a ship.ini: it is told instead of the log
static void* s_tellContext;
#endif

static void Problem(const char* path, const char* text)     // path: the ship.ini
{
#ifdef RE_EDITOR
    if (s_tell) {
        s_tell(s_tellContext, text);
        return;
    }
#endif
#ifdef RE_STANDALONE
    mods_Problem(path, text);
#else
    re_Log("mods: %s: %s\n", path, text);
#endif
}

// ---- ship.ini ----

typedef struct Word { const char* name; s32 value; } Word;
static const Word kCrafts[] = {{"xwing", CRAFT_XWING}, {"ywing", CRAFT_YWING}, {"awing", CRAFT_AWING}, {"vwing", CRAFT_VWING},
    {"speeder", CRAFT_SPEEDER}, {"falcon", CRAFT_FALCON}, {"tie", CRAFT_TIE}, {"t16", CRAFT_T16}, {"naboo", CRAFT_NABOO},
    {"cloud_car", ENGINE_CLOUD_CAR}, {"shuttle", ENGINE_SHUTTLE}, {NULL}};
static const Word kBases[] = {{"tie", CRAFT_TIE}, {"naboo", CRAFT_NABOO}, {NULL}};
static const Word kMissions[] = {{"xwing", CRAFTBIT_XWING}, {"ywing", CRAFTBIT_YWING}, {"awing", CRAFTBIT_AWING}, {"vwing", CRAFTBIT_VWING},
    {"tie", CRAFTBIT_TIE}, {"naboo", CRAFTBIT_NABOO}, {NULL}};
static const Word kLasers[] = {{"green", SHOT_LASER_GREEN}, {"red", SHOT_LASER}, {NULL}};
static const Word kWeapons[] = {{"none", -1}, {"missiles", SECONDARY_MISSILE}, {"seeker_missiles", SECONDARY_HOMING_MISSILE},
    {"bombs", SECONDARY_BOMB}, {"torpedoes", SECONDARY_TORPEDO}, {"seeker_torpedoes", SECONDARY_HOMING_TORPEDO},
    {"cluster_missiles", SECONDARY_CLUSTER}, {"seeker_cluster_missiles", SECONDARY_HOMING_CLUSTER}, {NULL}};
static const Word kShadows[] = {{"tie", SHADOW_TIE}, {"flyer", SHADOW_FLYER}, {"round", SHADOW_BLOB}, {"tie_bomber", SHADOW_TIE_BOMBER}, {NULL}};
static const Word kPlaces[] = {{"xwing", HANGAR_PLACE_XWING}, {"awing", HANGAR_PLACE_AWING}, {"ywing", HANGAR_PLACE_YWING},
    {"vwing", HANGAR_PLACE_VWING}, {"speeder", HANGAR_PLACE_SPEEDER}, {"falcon", HANGAR_PLACE_FALCON}, {"naboo", HANGAR_PLACE_NABOO},
    {"interceptor", HANGAR_PLACE_INTERCEPTOR}, {"interceptor_left", HANGAR_PLACE_INTERCEPTOR_LEFT},
    {"interceptor_right", HANGAR_PLACE_INTERCEPTOR_RIGHT}, {"bomber", HANGAR_PLACE_BOMBER}, {"cloud_car", HANGAR_PLACE_CLOUD_CAR},
    {"slave1", HANGAR_PLACE_SLAVE1}, {"left_corner", HANGAR_PLACE_LEFT_CORNER}, {"left_bay", HANGAR_PLACE_LEFT_BAY},
    {"left_wall", HANGAR_PLACE_LEFT_WALL}, {"right_bay", HANGAR_PLACE_RIGHT_BAY}, {"right_wall", HANGAR_PLACE_RIGHT_WALL},
    {"centre", HANGAR_PLACE_CENTRE}, {"left_doors", HANGAR_PLACE_LEFT_DOORS}, {"right_doors", HANGAR_PLACE_RIGHT_DOORS},
    {"doors", HANGAR_PLACE_DOORS}, {NULL}};
static const Word kDeeper[] = {{"no", 0}, {"yes", SND_EMITTER_LOWER}, {NULL}};

enum { K_TEXT, K_F32, K_WHOLE, K_WORD, K_LINES, K_ICON };
typedef struct Key {
    const char* name;           // section.key
    u8 kind, size;              // K_TEXT: the room for it; K_F32: how many; K_WHOLE, K_WORD: bytes of the field
    u16 at;                     // in ModShip
    f32 lo, hi;
    const Word* words;
} Key;
#define AT(m)       offsetof(ModShip, m)
#define TEXT_OF(m)  K_TEXT, sizeof(((ModShip*)0)->m), AT(m)
#define FLOATS(m,n) K_F32, n, AT(m)
#define WHOLE(m)    K_WHOLE, sizeof(((ModShip*)0)->m), AT(m)
#define WORD_OF(m)  K_WORD, sizeof(((ModShip*)0)->m), AT(m), 0, 0
static const Key kKeys[] = {
    {"ship.name", TEXT_OF(title)}, {"ship.package", TEXT_OF(package)}, {"ship.model", TEXT_OF(model)}, {"ship.code", TEXT_OF(code)},
    {"ship.base", WORD_OF(craft), kBases}, {"ship.pilot_pictures", TEXT_OF(pilot)},
    {"ship.missions", WORD_OF(missions), kMissions}, {"ship.cutscene_like", TEXT_OF(cutscene)},
    {"flight.shields", WHOLE(v.shields), 1, 5000}, {"flight.turn", FLOATS(v.turnScale, 1), 0.1f, 5},
    {"flight.speed_min", FLOATS(throttle.minSpeed, 1), 0.5f, 15}, {"flight.speed_cruise", FLOATS(throttle.cruise, 1), 0.5f, 15},
    {"flight.speed_max", FLOATS(throttle.maxSpeed, 1), 0.5f, 15}, {"flight.brake", FLOATS(throttle.step, 1), 0.01f, 2},
    {"flight.accelerate", FLOATS(throttle.holdGain, 1), 0.01f, 5}, {"flight.thrust", FLOATS(thrust, 1), 0.01f, 2},
    {"flight.drag", FLOATS(drag, 1), 0.01f, 2}, {"flight.burst", FLOATS(throttle.burst, 1), 0, 15},
    {"flight.camera", FLOATS(throttle.camDist, 1), 0.1f, 3}, {"flight.camera_pull", FLOATS(throttle.zoomRange, 1), 0.1f, 15},
    {"guns.laser", WORD_OF(v.shot), kLasers}, {"guns.damage", FLOATS(v.damage, 1), 0.1f, 20},
    {"guns.delay_single", FLOATS(v.refire, 1), 0.03f, 5}, {"guns.delay_both", FLOATS(v.refireAll, 1), 0.03f, 5},
    {"special.weapon", WORD_OF(v.secondary), kWeapons}, {"special.ammo", WHOLE(v.ammo), 0, 99},
    {"sound.engine", WORD_OF(v.soundCraft), kCrafts}, {"sound.deeper", WORD_OF(v.soundFlags), kDeeper},
    {"shadow.shape", WORD_OF(v.shadowType), kShadows}, {"shadow.width", FLOATS(v.shadowW, 1), 0.01f, 3},
    {"shadow.length", FLOATS(v.shadowL, 1), 0.01f, 3},
    {"hangar.spot", WORD_OF(place), kPlaces}, {"hangar.height", FLOATS(height, 1), 20, 29}, {"hangar.scale", FLOATS(scale, 1), 0.01f, 2},
    {"hangar.shadow", FLOATS(shadow, 2), 0.1f, 20}, {"hangar.lines", K_LINES, 4, AT(lines), 0, 255},
    {"icon.file", K_ICON, 0, AT(icon)}, {"icon.shield_file", K_ICON, 1, AT(shieldIcon)}, {"icon.level_size", FLOATS(levelSize, 2), 0.1f, 2}, {"icon.shield_size", FLOATS(shieldSize, 2), 0.1f, 2},
};
enum { NUM_KEYS = sizeof kKeys / sizeof kKeys[0] };

static u8* ReadFileOf(const char* path, u32* size)     // with a zero after it
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return NULL;
    const DWORD n = GetFileSize(h, NULL);
    u8* data = n <= 0x100000 ? malloc(n + 1) : NULL;
    DWORD got = 0;
    if (data != NULL && (!ReadFile(h, data, n, &got, NULL) || got != n)) {
        free(data);
        data = NULL;
    }
    CloseHandle(h);
    if (data != NULL) {
        data[n] = 0;
        *size = n;
    }
    return data;
}

// A Targa picture of 64 x 80 pixels, with or without run lengths, of 8 (grey), 16 (grey and alpha), 24 or 32 bits. Without alpha
// black is clear.
static bool ReadIcon(char (*icon)[MOD_ICON_W + 1], const char* path)
{
    u32 size = 0;
    u8* f = ReadFileOf(path, &size);
    if (f == NULL)
        return false;
    bool ok = false;
    const u32 type = size > 18 ? f[2] : 0, bytes = size > 18 ? f[16] / 8u : 0;
    const bool grey = (type & 7) == 3, packed = (type & 8) != 0;
    if ((type == 2 || type == 3 || type == 10 || type == 11) && f[1] == 0 && (f[12] | f[13] << 8) == MOD_ICON_W &&
        (f[14] | f[15] << 8) == MOD_ICON_H && (grey ? bytes == 1 || bytes == 2 : bytes == 3 || bytes == 4)) {
        u32 at = 18u + f[0];
        u32 run = 0;
        bool same = false;
        ok = true;
        for (u32 i = 0; i < MOD_ICON_W * MOD_ICON_H; i++) {
            if (packed && run == 0) {
                if (at >= size) {
                    ok = false;
                    break;
                }
                same = (f[at] & 0x80) != 0;
                run = (f[at++] & 0x7fu) + 1;
            }
            if (at + bytes > size) {
                ok = false;
                break;
            }
            const u8* p = f + at;
            const u32 g = grey ? p[0] : (p[0] + p[1] + p[2]) / 3u;
            const u32 a = bytes == 2 ? p[1] : bytes == 4 ? p[3] : g ? 255 : 0;
            const u32 x = i % MOD_ICON_W, y = i / MOD_ICON_W;
            icon[f[17] & 0x20 ? y : MOD_ICON_H - 1 - y][x] = a < 128 ? '.' : "0123456789abcdef"[(g * 15 + 127) / 255];
            if (!packed || --run == 0 || !same)
                at += bytes;
        }
    }
    free(f);
    return ok;
}

static void PutWhole(void* at, u32 size, s32 v)
{
    const u8 b = (u8)v;
    const u16 w = (u16)v;
    memcpy(at, size == 1 ? (const void*)&b : size == 2 ? (const void*)&w : (const void*)&v, size);
}

// NULL, or what is wrong.
static const char* SetKey(ModShip* s, const char* folder, const char* name, const char* value)
{
    u32 n = 0;
    while (n < NUM_KEYS && _stricmp(kKeys[n].name, name) != 0)
        n++;
    if (n == NUM_KEYS)
        return "there is no such setting";
    const Key* k = &kKeys[n];
    u8* at = (u8*)s + k->at;
    if (k->kind == K_TEXT) {
        if (strlen(value) >= k->size)
            return "the text is too long";
        strcpy((char*)at, value);
        return NULL;
    }
    if (k->kind == K_WORD) {
        for (const Word* w = k->words; w->name; w++)
            if (_stricmp(w->name, value) == 0) {
                PutWhole(at, k->size, w->value);
                return NULL;
            }
        return "it cannot be this (docs/mods.md has what it can be)";
    }
    if (k->kind == K_ICON) {
        char path[MAX_PATH];
        if (strstr(value, "..") || strchr(value, ':') || snprintf(path, sizeof path, "%s\\%s", folder, value) >= (int)sizeof path)
            return "the file has to be in the mod's folder";
        const bool ok = ReadIcon((char (*)[MOD_ICON_W + 1])at, path);
        *(k->size ? &s->hasShieldIcon : &s->hasIcon) = ok;
        return ok ? NULL : "the picture has to be a .tga of 64 x 80 pixels";
    }
    f32 v[4];
    const char* p = value;
    n = 0;
    while (*p && n < 4) {
        char* end;
        const f32 x = (f32)strtod(p, &end);
        if (end == p || !(x >= k->lo && x <= k->hi) || (k->kind != K_F32 && x != (f32)(s32)x))
            return "the number is wrong, too small or too large";
        v[n++] = x;
        for (p = end; *p == ' ' || *p == '\t' || *p == ','; p++)
            ;
    }
    if (*p || n == 0 || (k->kind == K_F32 && n != k->size) || (k->kind == K_WHOLE && n != 1))
        return "it has too many or too few numbers";
    if (k->kind == K_F32) {
        memcpy(at, v, n * sizeof v[0]);
    } else if (k->kind == K_WHOLE) {
        PutWhole(at, k->size, (s32)v[0]);
    } else {
        for (u32 i = 0; i < n; i++)
            s->lines[i] = (s16)(SPEECH_EXTRA + (s32)v[i]);
        s->lines[n] = -1;
    }
    return NULL;
}

// What a ship.ini does not say: a ship like the TIE Fighter.
static void SetDefaults(ModShip* s)
{
    memset(s, 0, sizeof *s);
    s->v = (TieVariant){.shields = 75, .damage = 1.0f, .secondary = -1, .ammo = 8, .guns = 2, .shot = SHOT_LASER_GREEN,
        .soundCraft = CRAFT_TIE, .shadowType = SHADOW_FLYER, .shadowW = 0.125f, .shadowL = 0.125f, .turnScale = 1.45f, .refire = 0.11f,
        .refireAll = 0.28f};
    s->throttle = (ScaledThrottle){0.375f, 0.2f, 0.375f, 2.25f, 0.4f, 3.0f, 4.125f, 1.875f, false};
    s->craft = CRAFT_TIE;
    s->thrust = 0.15f;
    s->drag = 0.075f;
    s->cheat = -1;
    s->missions = CRAFTBIT_TIE;
    strcpy(s->cutscene, "tie_fighter");
    s->scale = 0.175f;
    s->shadow[0] = s->shadow[1] = 3.5f;
    s->lines[0] = -1;
    s->levelSize[0] = s->shieldSize[0] = 0.9f;
    s->levelSize[1] = s->shieldSize[1] = 0.75f;
}

static char* Trim(char* s)
{
    while (*s == ' ' || *s == '\t')
        s++;
    char* end = s + strlen(s);
    while (end > s && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r'))
        *--end = 0;
    return s;
}

// The number of the ship's passcode: one of the game's, the same as another mod's, or a new one. NULL, or what is wrong.
static const char* FindCode(ModShip* s)
{
    char typed[12] = "----------";          // as the passcode box gives it
    const u32 n = strlen(s->code);
    if (n > 10)
        return "it is longer than 10 letters";
    for (u32 i = 0; i < n; i++) {
        if (s->code[i] >= 'a' && s->code[i] <= 'z')
            s->code[i] -= 'a' - 'A';
        if ((s->code[i] < 'A' || s->code[i] > 'Z') && s->code[i] != ' ')
            return "it may only have letters and spaces";
        typed[i] = s->code[i];
    }
    const u32 known = Cheat_FindCode(typed);
    if (known >= CHEAT_LIMIT) {
        s->cheat = (s8)(CHEAT_MOD_FIRST + s_numShips);
        return NULL;
    }
    if (!Cheat_IsSavable((u8)known))
        return "it does something else in the game";
    s->cheat = (s8)known;
    return NULL;
}

// The pointers and what follows from the settings. NULL, or why the ship cannot be used.
static const char* Finish(ModShip* s)
{
    if (!s->title[0] || !s->package[0] || !s->model[0])
        return "it needs a name, a package and a model";
    for (const char* c = s->model; *c; c++)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= '0' && *c <= '9') || *c == '_'))
            return "the model's name may only have small letters, digits and _";
    const char last = s->model[strlen(s->model) - 1];
    if (last >= '0' && last <= '9')
        return "the model's name may not end in a digit";       // the hangar takes that for the number of a copy
    const ScaledThrottle* k = &s->throttle;
    if (!(k->minSpeed <= k->cruise && k->cruise <= k->maxSpeed))
        return "speed_min, speed_cruise and speed_max have to go up";
    if (s->craft != CRAFT_TIE && (s->v.secondary == SECONDARY_BOMB || k->burst > 0.0f))
        return "bombs and the burst need base = tie";
    s->throttle.camStep = s->throttle.camDist;
    for (char* c = s->title; *c; c++)
        if (*c >= 'a' && *c <= 'z')
            *c -= 'a' - 'A';            // the font has no small letters
    s->v.title = s->title;
    s->v.package = s->package;
    s->v.model = s->model;
    s->v.throttle = &s->throttle;
    s->label[0] = '+';
    strcpy(s->label + 1, s->model);
    if (s->code[0]) {
        const char* wrong = FindCode(s);
        if (wrong) {
            char text[160];
            snprintf(text, sizeof text, "the passcode %s cannot be used: %s. The ship is always there", s->code, wrong);
            Problem(s->file, text);
            s->code[0] = 0;
        }
    }
    return NULL;
}

static bool HasModel(const char* model)
{
    for (u32 i = 0; i < s_numShips; i++)
        if (strcmp(s_ships[i].model, model) == 0)
            return true;
    return false;
}

// The text of a ship.ini (a zero after it), which is changed. NULL, or why the ship cannot be used.
static const char* ReadSettings(ModShip* s, const char* folder, const char* path, char* text, u32 size)
{
    SetDefaults(s);
    snprintf(s->file, sizeof s->file, "%s", path);
    char section[32] = "";
    u32 number = 0;
    char* line = text;
    if (size >= 3 && memcmp(text, "\xef\xbb\xbf", 3) == 0)
        line += 3;              // Notepad's mark for UTF-8
    while (line != NULL) {
        char* next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        number++;
        char* comment = strchr(line, ';');
        if (comment)
            *comment = 0;
        line = Trim(line);
        char* equals = strchr(line, '=');
        char* close = strchr(line, ']');
        const char* wrong = NULL;
        if (line[0] == '[' && close) {
            *close = 0;
            snprintf(section, sizeof section, "%s", line + 1);
        } else if (equals) {
            *equals = 0;
            char name[80];
            snprintf(name, sizeof name, "%s.%s", section, Trim(line));
            wrong = SetKey(s, folder, name, Trim(equals + 1));
        } else if (line[0]) {
            wrong = "this is neither a [section] nor a setting";
        }
        if (wrong) {
            char where[160];
            snprintf(where, sizeof where, "ship.ini, line %u: %s", (unsigned)number, wrong);
            Problem(path, where);
        }
        line = next;
    }
    return Finish(s);
}

static void ScriptTell(void* ship, bool error, const char* text)
{
    const char* file = ((const ModShip*)ship)->file;
    if (error)
        Problem(file, text);
    else
        re_Log("%s, ship.lua: %s\n", file, text);
}

static void LoadScript(ModShip* s, const char* folder)
{
    char path[MAX_PATH];
    u32 size = 0;
    char* text = snprintf(path, sizeof path, "%s\\ship.lua", folder) < (int)sizeof path ? (char*)ReadFileOf(path, &size) : NULL;
    s->hasScript = text != NULL;
    if (text != NULL)
        s->script = shipscript_Load(text, size, ScriptTell, s);
    free(text);
}

static void __attribute__((unused)) LoadShip(const char* folder)
{
    char path[MAX_PATH];
    if (snprintf(path, sizeof path, "%s\\ship.ini", folder) >= (int)sizeof path)
        return;
    u32 size = 0;
    char* text = (char*)ReadFileOf(path, &size);
    if (text == NULL)
        return;                 // a mod without a ship
    if (s_numShips == MOD_SHIPS_MAX) {
        char full[64];
        snprintf(full, sizeof full, "left out: there is room for %d ships", MOD_SHIPS_MAX);
        Problem(path, full);
        free(text);
        return;
    }
    ModShip* s = &s_ships[s_numShips];
    const char* wrong = ReadSettings(s, folder, path, text, size);
    free(text);
    if (wrong == NULL && HasModel(s->model))
        wrong = "another mod has a ship with a model of this name";
    if (wrong) {
        char left[160];
        snprintf(left, sizeof left, "left out: %s", wrong);
        Problem(path, left);
        return;
    }
    LoadScript(s, folder);
    s_numShips++;
    re_Log("mods: ship %s (%s)%s\n", s->title, path, s->script ? ", with a script" : "");
}

static void LoadShips(void)
{
    static bool done;
    if (done)
        return;
    done = true;
#ifdef RE_STANDALONE
    for (int i = 0; i < mods_RootCount(); i++)
        LoadShip(mods_Root(i));
#endif
}

u32 modship_Count(void)
{
    LoadShips();
    return s_numShips;
}

ModShip* modship_Get(u32 i) { return &s_ships[i]; }

const ModShip* modship_OfFolder(const char* folder, u32* index)
{
    const size_t n = strlen(folder);
    for (u32 i = 0; i < modship_Count(); i++)
        if (_strnicmp(s_ships[i].file, folder, n) == 0 && s_ships[i].file[n] == '\\') {
            *index = i;
            return &s_ships[i];
        }
    return NULL;
}

bool modship_TitleIn(const char* folder, char* title, u32 titleSize)
{
    char path[MAX_PATH];
    u32 size = 0;
    char* text = snprintf(path, sizeof path, "%s\\ship.ini", folder) < (int)sizeof path ? (char*)ReadFileOf(path, &size) : NULL;
    bool inShip = false, found = false;
    for (char* line = text; line != NULL && !found;) {
        char* next = strchr(line, '\n');
        if (next)
            *next++ = 0;
        line[strcspn(line, ";")] = 0;
        line = Trim(line);
        char* equals = strchr(line, '=');
        if (strstr(line, "[") && strchr(line, ']')) {
            inShip = strstr(line, "[ship]") != NULL;
        } else if (inShip && equals) {
            *equals = 0;
            const char* value = Trim(equals + 1);
            found = _stricmp(Trim(line), "name") == 0 && value[0] != 0;
            if (found)
                snprintf(title, titleSize, "%s", value);
        }
        line = next;
    }
    free(text);
    for (char* c = title; found && *c; c++)
        if (*c >= 'a' && *c <= 'z')
            *c -= 'a' - 'A';
    return found;
}

bool modship_NeedsCode(const ModShip* s) { return s->cheat >= 0 && !CHEAT_ON(s->cheat); }

u32 modship_InOrder(u32 mission, u8* out, u32 first)
{
    u32 n = 0;
    for (u32 p = 1; p <= HANGAR_PLACES; p++)                // those that name no place come last
        for (u32 i = 0; i < modship_Count(); i++)
            if (s_ships[i].missions == mission && s_ships[i].place == p % HANGAR_PLACES)
                out[n++] = (u8)(first + i);
    return n;
}

bool modship_IsPackage(const char* package)
{
    for (u32 i = 0; i < modship_Count(); i++)
        if (_stricmp(s_ships[i].package, package) == 0)
            return true;
    return false;
}

const char* modship_Code(u32 i)
{
    return i < modship_Count() && s_ships[i].cheat == (s32)(CHEAT_MOD_FIRST + i) ? s_ships[i].code : "";
}

const ModShip* modship_Flown(u32 craft)
{
    const u32 id = tie_VariantId();
    const ModShip* s = id >= TIEV_MOD_FIRST && id - TIEV_MOD_FIRST < modship_Count() ? &s_ships[id - TIEV_MOD_FIRST] : NULL;
    return s != NULL && s->craft == craft ? s : NULL;
}

const ModShip* modship_WithPilot(const char* file)
{
    LoadShips();
    for (u32 i = 0; i < s_numShips; i++) {
        const size_t n = strlen(s_ships[i].package);
        if (s_ships[i].pilot[0] && _strnicmp(file, s_ships[i].package, n) == 0 && _stricmp(file + n, "_HMT") == 0)
            return &s_ships[i];
    }
    return NULL;
}

static u32 Word32(const u8* p) { u32 v; memcpy(&v, p, 4); return v; }
static u32 Word16(const u8* p) { return p[0] | (u32)p[1] << 8; }

// A texture of 16 colours by name; its record has offsets to pixels (+0), palette (+0x20) and name (+0x24), and the size (+0x28),
// format and transparent colour from +0x2c on. NULL: there is none, or it is not all in the file.
static const u8* FindTexture(const u8* hmt, u32 size, const char* name)
{
    const u32 table = size >= 8 ? Word32(hmt + 4) : size;
    if (table >= size || size - table < 4)
        return NULL;
    for (u32 i = 0, n = Word16(hmt + table); i < n && size - table - 4 >= (i + 1) * 0x34; i++) {
        const u8* t = hmt + table + 4 + i * 0x34;
        const u32 at = Word32(t + 0x24), pixels = Word32(t), palette = Word32(t + 0x20), bytes = Word16(t + 0x28) / 2 * Word16(t + 0x2a);
        if (at >= size || size - at < 16 || strncmp((const char*)hmt + at, name, 15) != 0)
            continue;
        return pixels < size && size - pixels >= bytes && palette < size && size - palette >= 16 * 3 ? t : NULL;
    }
    return NULL;
}

void modship_TakePilot(const ModShip* s, u8* hmt, u32 size, const u8* xwing, u32 xwingSize)
{
    static const char* const from[2] = {"pilot_frnt", "pilot_sd"};
    char to[2][16] = {};
    if (sscanf(s->pilot, "%15s %15s", to[0], to[1]) != 2)
        return;
    for (u32 i = 0; i < 2; i++) {
        const u8* a = FindTexture(hmt, size, to[i]);
        const u8* b = FindTexture(xwing, xwingSize, from[i]);
        if (a == NULL || b == NULL || memcmp(a + 0x28, b + 0x28, 12) != 0)     // the same size, format and transparent colour
            continue;
        memcpy(hmt + Word32(a + 0x20), xwing + Word32(b + 0x20), 16 * 3);
        memcpy(hmt + Word32(a), xwing + Word32(b), Word16(a + 0x28) / 2 * Word16(a + 0x2a));
    }
}

const ModShip* modship_ByModel(const char* model)
{
    LoadShips();
    for (u32 i = 0; i < s_numShips; i++)
        if (strcmp(s_ships[i].model, model) == 0)
            return &s_ships[i];
    return NULL;
}

// ---- the model ----

enum { DEF = 8, DEF_SIZE = 0x74, DEF_POINTS = 0x30, DEF_BOX = 0x5c };     // of a .HOB (main/object.c), a ModelDef each

// Points of a model in a package's .HOB (main/object.c): how many of this name, -1 without the model.
static s32 CountPoints(const u8* hob, u32 size, const char* model, const char* point)
{
    enum { NAME = 7, POINT_SIZE = 36 };
    if (size < DEF)
        return -1;
    const u32 count = hob[0] | hob[1] << 8;
    for (u32 i = 0; i < count && DEF + (i + 1) * DEF_SIZE <= size; i++) {
        const u8* def = hob + DEF + i * DEF_SIZE;
        if (strncmp((const char*)def, model, 16) != 0)
            continue;
        u32 at;
        memcpy(&at, def + DEF_POINTS, 4);
        while (at != 0 && at < size && size - at >= NAME + 1 && hob[at] != 0) {
            const u32 n = hob[at + NAME];
            if (strncmp((const char*)hob + at, point, NAME) == 0)
                return (s32)n;
            at += NAME + 1 + n * POINT_SIZE;
        }
        return 0;
    }
    return -1;
}

static void Measure(ModShip* s, const u8* hob, u32 size)
{
    const u32 count = hob[0] | hob[1] << 8;
    for (u32 i = 0; i < count && DEF + (i + 1) * DEF_SIZE <= size; i++) {
        const u8* def = hob + DEF + i * DEF_SIZE;
        if (strncmp((const char*)def, s->model, 16) != 0)
            continue;
        f32 box[6];             // the least x, y and z, the greatest; y points down
        memcpy(box, def + DEF_BOX, sizeof box);
        const f32 side[4] = {-box[0], -box[2], box[3], box[5]};
        s->reach = 0.0f;
        for (u32 k = 0; k < 4; k++)
            if (side[k] > s->reach && side[k] < 1000.0f)
                s->reach = side[k];
        s->above = -box[1];
        s->below = box[4];
        return;
    }
}

static const char* CheckModel(const ModShip* s, const u8* hob, u32 size)
{
    const s32 guns = CountPoints(hob, size, s->model, "a_b");
    if (guns < 0)
        return "its package has no model of this name";
    if (guns < 2)
        return "the model needs two points a_b, for the guns";
    if (s->v.secondary == SECONDARY_BOMB) {
        if (CountPoints(hob, size, s->model, "zb") < 1)
            return "the model needs a point zb, for the bombs";
    } else if (s->v.secondary >= 0 && CountPoints(hob, size, s->model, "scnd") < 1) {
        return "the model needs a point scnd, for the special weapon";
    }
    if (s->throttle.burst > 0.0f && CountPoints(hob, size, s->model, "trl") < 2)
        return "the model needs two points trl, for the streaks of the burst";
    return NULL;
}

bool modship_Usable(u32 i)
{
    ModShip* s = &s_ships[i];
    if (s->checked)
        return s->usable;
    char hmt[48], hob[48];
    snprintf(hmt, sizeof hmt, "%s_HMT", s->package);
    snprintf(hob, sizeof hob, "%s_HOB", s->package);
    const char* wrong = "its package is not there";
    if (modship_ResourceExists(g_LevelResGroup, hmt) == 1 && modship_ResourceExists(g_LevelResGroup, hob) == 1) {
        s->checked = 1;
        const u32 size = modship_ResourceSize(g_LevelResGroup, hob);
        u8* data = malloc(size);
        wrong = "its package cannot be read";
        if (data != NULL) {
            const s32 slot = modship_LoadResource(g_GameThreadId, NULL, g_LevelResGroup, hob, 0);
            if (slot != GSYS_HANDLE_ERROR) {
                if (modship_GetData(g_GameThreadId, NULL, slot, 0, size, data) == 0)
                    wrong = CheckModel(s, data, size);
                if (wrong == NULL) {
                    Measure(s, data, size);
                    s->streaks = CountPoints(data, size, s->model, "glwa") >= 2;
                }
                modship_UnloadResource(g_GameThreadId, slot);
            }
            free(data);
        }
    }
    if (wrong) {
        char left[160];
        snprintf(left, sizeof left, "left out: %s", wrong);
        Problem(s->file, left);
    }
    s->usable = wrong == NULL;
    return s->usable;
}

u32 modship_Here(u32 crafts)
{
    u32 m = 0;
    for (u32 i = 0; i < modship_Count(); i++) {
        const ModShip* s = &s_ships[i];
        if ((crafts & s->missions) && (s->cheat < 0 || CHEAT_ON(s->cheat)) && modship_Usable(i))
            m |= 1u << (TIEV_MOD_FIRST + i);
    }
    return m;
}

#ifdef RE_EDITOR
// ---- for the editor (editor/hangar_info.c) ----

const char* modship_EdRead(ModShip* s, const char* folder, const char* text, u32 size, ModShipTell tell, void* context)
{
    char path[MAX_PATH];
    snprintf(path, sizeof path, "%s\\ship.ini", folder);
    char* copy = malloc(size + 1);
    if (copy == NULL)
        return "there is no memory";
    memcpy(copy, text, size);
    copy[size] = 0;
    s_tell = tell;
    s_tellContext = context;
    ShipScript* script = s->script;         // the editor's own, for the hangar
    const u8 hasScript = s->hasScript;
    const char* wrong = ReadSettings(s, folder, path, copy, size);
    s->script = script;
    s->hasScript = hasScript;
    s_tell = NULL;
    free(copy);
    return wrong;
}

const char* modship_EdCheck(ModShip* s, const u8* hob, u32 size)
{
    const char* wrong = CheckModel(s, hob, size);
    if (CountPoints(hob, size, s->model, "a_b") >= 0)
        Measure(s, hob, size);
    return wrong;
}

u32 modship_EdNumKeys(void) { return NUM_KEYS; }

ModShipKey modship_EdKey(u32 i)
{
    const Key* k = &kKeys[i];
    static const u8 kinds[] = {[K_TEXT] = MODKEY_TEXT, [K_F32] = MODKEY_NUMBER, [K_WHOLE] = MODKEY_WHOLE, [K_WORD] = MODKEY_WORD,
        [K_LINES] = MODKEY_LINES, [K_ICON] = MODKEY_ICON};
    return (ModShipKey){k->name, kinds[k->kind], k->size, k->lo, k->hi};
}

const char* modship_EdWord(u32 i, u32 n)
{
    const Word* w = kKeys[i].words;
    for (u32 j = 0; w != NULL && w[j].name; j++)
        if (j == n)
            return w[j].name;
    return NULL;
}

void modship_EdValue(const ModShip* s, u32 i, char* out, u32 outSize)
{
    const Key* k = &kKeys[i];
    const u8* at = (const u8*)s + k->at;
    out[0] = 0;
    if (k->kind == K_TEXT) {
        snprintf(out, outSize, "%s", (const char*)at);
    } else if (k->kind == K_F32) {
        f32 v[4];
        memcpy(v, at, k->size * sizeof v[0]);
        for (u32 n = 0, used = 0; n < k->size && used < outSize; n++)
            used += (u32)snprintf(out + used, outSize - used, "%s%g", n ? " " : "", (double)v[n]);
    } else if (k->kind == K_WHOLE || k->kind == K_WORD) {
        for (s32 v = k->kind == K_WHOLE ? (s32)k->lo : 0; k->kind == K_WHOLE && v <= (s32)k->hi; v++) {
            u8 b[4];
            PutWhole(b, k->size, v);
            if (memcmp(b, at, k->size) == 0) {
                snprintf(out, outSize, "%d", (int)v);
                break;
            }
        }
        for (const Word* w = k->words; k->kind == K_WORD && w->name; w++) {
            u8 b[4];
            PutWhole(b, k->size, w->value);
            if (memcmp(b, at, k->size) == 0) {
                snprintf(out, outSize, "%s", w->name);
                break;
            }
        }
    }
}

const char* modship_EdPlaceName(u32 place)
{
    for (const Word* w = kPlaces; w->name; w++)
        if ((u32)w->value == place)
            return w->name;
    return "";
}
#endif
#endif
