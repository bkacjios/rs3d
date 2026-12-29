// RE_EDITOR: the game's side of the Hangar screen (hangar_info.h).
#ifdef RE_EDITOR
#include <stdio.h>
#include <string.h>
#include "re/hook.h"
#include "craft/mod_ships.h"
#ifdef RE_SLAVE1
#include "craft/slave1.h"
#endif
#include "editor/hangar_info.h"

_Static_assert((int)ED_ICON_W == (int)MOD_ICON_W && (int)ED_ICON_H == (int)MOD_ICON_H, "the icon's size");
_Static_assert((int)EDKEY_TEXT == (int)MODKEY_TEXT && (int)EDKEY_ICON == (int)MODKEY_ICON, "the kinds of settings");

// frontend/select_craft.c
void hangar_EdPlace(u32 place, EdPlace* out);
void hangar_EdFit(const ModShip* const* ships, const u8* usable, u32 n, EdFit* out);
void hangar_EdSky(u32 level, const char** planet, f32* scale, int* right);

static ModShip s_ships[ED_SHIPS_MAX];
static u8 s_usable[ED_SHIPS_MAX];

int edhangar_NumPlaces(void) { return HANGAR_PLACES; }
void edhangar_Place(int place, EdPlace* out) { hangar_EdPlace((u32)place, out); }
void edhangar_Sky(int level, const char** planet, float* scale, int* right) { hangar_EdSky((u32)level, planet, scale, right); }

const uint8_t* edhangar_OwnFile(const char* name, uint32_t* size)
{
#ifdef RE_SLAVE1
    u32 n = 0;
    const uint8_t* data = Slave1_File(name, &n);
    *size = n;
    return data;
#else
    (void)name;
    *size = 0;
    return NULL;
#endif
}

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

int edship_NumKeys(void) { return (int)modship_EdNumKeys(); }

EdKey edship_Key(int key)
{
    const ModShipKey k = modship_EdKey((u32)key);
    return (EdKey){k.name, (int)k.kind, (int)k.size, k.lo, k.hi};
}

const char* edship_Word(int key, int n) { return modship_EdWord((u32)key, (u32)n); }
void edship_Value(int slot, int key, char* out, uint32_t size) { modship_EdValue(&s_ships[slot], (u32)key, out, size); }
#endif
