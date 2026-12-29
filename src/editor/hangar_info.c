// RE_EDITOR: the game's side of the Hangar screen (hangar_info.h).
#ifdef RE_EDITOR
#include <stdio.h>
#include <string.h>
#include "re/hook.h"
#include "craft/mod_ships.h"
#include "craft/ship_script.h"
#include "editor/hangar_info.h"

_Static_assert((int)ED_ICON_W == (int)MOD_ICON_W && (int)ED_ICON_H == (int)MOD_ICON_H, "the icon's size");
_Static_assert((int)ED_PARTS_MAX == (int)SHIP_PARTS_MAX, "the parts of a pose");
_Static_assert((int)EDKEY_TEXT == (int)MODKEY_TEXT && (int)EDKEY_ICON == (int)MODKEY_ICON, "the kinds of settings");

// frontend/select_craft.c
void hangar_EdPlace(u32 place, EdPlace* out);
void hangar_EdFit(const ModShip* const* ships, const u8* usable, u32 n, EdFit* out);
void hangar_EdSky(u32 level, const char** planet, f32* scale, int* right);

static ModShip s_ships[ED_SHIPS_MAX];
static u8 s_usable[ED_SHIPS_MAX];
static char s_folder[ED_SHIPS_MAX][64];     // of the mod, for what its script says

int edhangar_NumPlaces(void) { return HANGAR_PLACES; }
void edhangar_Place(int place, EdPlace* out) { hangar_EdPlace((u32)place, out); }
void edhangar_Sky(int level, const char** planet, float* scale, int* right) { hangar_EdSky((u32)level, planet, scale, right); }

static void Tell(void* context, const char* text)
{
    EdShip* s = context;
    if (s->problems < ED_PROBLEMS)
        snprintf(s->problem[s->problems++], sizeof s->problem[0], "%s", text);
}

void edship_Read(int slot, const char* folder, const char* text, uint32_t size, const uint8_t* hob, uint32_t hobSize, EdShip* out)
{
    ModShip* m = &s_ships[slot];
    memset(out, 0, sizeof *out);
    const char* wrong = modship_EdRead(m, folder, text, size, Tell, out);
    if (hob == NULL) {
        if (wrong == NULL)
            wrong = "its package is not there";
    } else {
        const char* model = modship_EdCheck(m, hob, hobSize);
        if (wrong == NULL)
            wrong = model;
    }
    s_usable[slot] = wrong == NULL;
    snprintf(out->wrong, sizeof out->wrong, "%s", wrong ? wrong : "");
    snprintf(out->title, sizeof out->title, "%s", m->title);
    snprintf(out->package, sizeof out->package, "%s", m->package);
    snprintf(out->model, sizeof out->model, "%s", m->model);
    snprintf(out->code, sizeof out->code, "%s", m->code);
    out->place = m->place;
    out->scale = m->scale;
    out->reach = m->reach;
    out->above = m->above;
    out->below = m->below;
    out->hasIcon = m->hasIcon;
    out->hasShieldIcon = m->hasShieldIcon;
    memcpy(out->icon, m->icon, sizeof out->icon);
}

void edship_Fit(int count, EdFit* out)
{
    const ModShip* list[ED_SHIPS_MAX];
    for (int i = 0; i < count; i++)
        list[i] = &s_ships[i];
    hangar_EdFit(list, s_usable, (u32)count, out);
}

void edship_TakePilot(int slot, uint8_t* hmt, uint32_t size, const uint8_t* xwing, uint32_t xwingSize)
{
    if (s_ships[slot].pilot[0])
        modship_TakePilot(&s_ships[slot], hmt, size, xwing, xwingSize);
}

static void ScriptTell(void* folder, bool error, const char* text)
{
    re_LogAt(error ? RE_LOG_ERROR : RE_LOG_INFO, "mods/%s/ship.lua: %s\n", (const char*)folder, text);
}

void edship_SetScript(int slot, const char* folder, const char* text, uint32_t size)
{
    ModShip* m = &s_ships[slot];
    shipscript_Free(m->script);
    snprintf(s_folder[slot], sizeof s_folder[0], "%s", folder);
    m->hasScript = text != NULL;
    m->script = text ? shipscript_Load(text, size, ScriptTell, s_folder[slot]) : NULL;
}

int edship_ScriptWorks(int slot) { return shipscript_Works(s_ships[slot].script); }
void edship_BeginScript(int slot) { shipscript_Begin(s_ships[slot].script); }

int edship_Pose(int slot, float t, float scale, float y, EdPose* out)
{
    const ModShip* m = &s_ships[slot];
    const ShipState st = {.t = t, .shields = 1.0f, .speedMin = m->throttle.minSpeed, .speedCruise = m->throttle.cruise,
        .speedMax = m->throttle.maxSpeed, .scale = scale, .floor = 29.35f - y, .bottom = m->below};
    ShipPose p;
    shipscript_Call(m->script, SHIPCALL_HANGAR, &st, &p);
    *out = (EdPose){.parts = (int)p.numParts, .thrust = p.thrust, .tilt = p.tilt, .turn = p.turn, .lift = p.lift, .hover = p.hover,
        .shadow = {p.shadowW, p.shadowL}};
    for (unsigned i = 0; i < p.numParts; i++) {
        memcpy(out->part[i].name, p.parts[i].name, sizeof out->part[i].name);
        out->part[i].turn[0] = p.parts[i].x;
        out->part[i].turn[1] = p.parts[i].y;
        out->part[i].turn[2] = p.parts[i].z;
    }
    return m->hasScript;
}

int edship_NumKeys(void) { return (int)modship_EdNumKeys(); }

EdKey edship_Key(int key)
{
    const ModShipKey k = modship_EdKey((u32)key);
    return (EdKey){k.name, (int)k.kind, (int)k.size, k.lo, k.hi};
}

const char* edship_Word(int key, int n) { return modship_EdWord((u32)key, (u32)n); }
void edship_Value(int slot, int key, char* out, uint32_t size) { modship_EdValue(&s_ships[slot], (u32)key, out, size); }
#endif
