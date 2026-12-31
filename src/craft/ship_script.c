// Not original: a mod's ship.lua in a sandbox (ship_script.h).
#ifdef RE_ENHANCEMENTS
#include "craft/ship_script.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const ShipPose k_shipPose = {.thrust = -1.0f, .hover = 1.0f, .shadowW = 1.0f, .shadowL = 1.0f};

#ifdef RE_SCRIPTS
#ifdef RE_STANDALONE
#include "re/hook.h"
#endif
#include <time.h>
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#include "script_files.h"           // assets/scripts

enum {
    MEMORY_MAX = 16 << 20,
    HOOK_STEPS = 1000,              // instructions of Lua from one look at the limits to the next
    CALL_HOOKS = 1000,              // of a call: a million instructions, some 10 ms
    LOAD_HOOKS = 5000,
    SECONDS_MAX = 2,                // for what takes long without many instructions
    STACK_MAX = 256 << 10,          // of the C functions that a script calls: string.gsub in string.gsub and so on
    LINES_MAX = 200                 // of print, in the log
};

struct ShipScript {
    lua_State* L;
    lua_Alloc alloc;                // LuaJIT's own
    void* allocData;
    size_t memory;
    ShipScriptTell tell;
    void* context;
    bool works;
    unsigned hooks, lines;
    clock_t start;
    const char* stack;
    enum { RUN_LOAD, RUN_BEGIN, RUN_CALL } what;
    const char* text;               // RUN_LOAD
    unsigned size;
    enum ShipCall call;             // RUN_CALL
    const ShipState* state;
    ShipPose* pose;
    ShipCamera cameras[SHIP_CAMERAS];
};

static void* Alloc(void* data, void* p, size_t old, size_t size)
{
    ShipScript* s = data;
    if (size > old && s->memory + (size - old) > MEMORY_MAX)
        return NULL;                // "not enough memory"
    void* q = s->alloc(s->allocData, p, old, size);
    if (q != NULL || size == 0)
        s->memory += size - old;
    return q;
}

static ShipScript* Self(lua_State* L)
{
    void* s = NULL;
    lua_getallocf(L, &s);
    return s;
}

static void Hook(lua_State* L, lua_Debug* ar)
{
    ShipScript* s = Self(L);
    const char here = 0;
    const ptrdiff_t deep = s->stack - &here;
    (void)ar;
    // An overflow of Lua's own stack leaves a count of 1 (third_party/patches/luajit-barebones.patch).
    if (deep > STACK_MAX || deep < -STACK_MAX || (s->hooks != 0 && lua_gethookcount(L) == 1)) {
        lua_sethook(L, Hook, LUA_MASKCOUNT, 1);
        luaL_error(L, "it calls itself too deep");
    } else if (s->hooks == 0 || --s->hooks == 0 || clock() - s->start > SECONDS_MAX * CLOCKS_PER_SEC) {
        s->hooks = 0;
        lua_sethook(L, Hook, LUA_MASKCOUNT, 1);     // from here on nothing runs: pcall cannot keep it going
        luaL_error(L, "it takes too long");
    }
}

// ---- what a script has of the game ----

static float Number(lua_State* L, int arg)
{
    const double v = luaL_checknumber(L, arg);
    luaL_argcheck(L, v > -1e6 && v < 1e6, arg, "this is no sensible number");     // also not a number at all
    return (float)v;
}

static int Game_Print(lua_State* L)
{
    ShipScript* s = Self(L);
    char line[256];
    size_t used = 0;
    const int n = lua_gettop(L);
    if (s->lines >= LINES_MAX)
        return 0;
    s->lines++;
    line[0] = 0;
    for (int i = 1; i <= n && used < sizeof line - 1; i++) {
        lua_getglobal(L, "tostring");
        lua_pushvalue(L, i);
        lua_call(L, 1, 1);
        const char* text = lua_tostring(L, -1);
        const int len = snprintf(line + used, sizeof line - used, "%s%s", i > 1 ? " " : "", text ? text : "?");
        used += len > 0 ? (size_t)len : 0;
        lua_pop(L, 1);
    }
    for (char* c = line; *c; c++)
        if ((unsigned char)*c < ' ')
            *c = ' ';
    s->tell(s->context, false, line);
    if (s->lines == LINES_MAX)
        s->tell(s->context, false, "(it prints too much: no more of it until it begins again)");
    return 0;
}

static int Game_Part(lua_State* L)      // name, pitch, yaw, roll
{
    ShipPose* p = Self(L)->pose;
    const char* name = luaL_checkstring(L, 1);
    const float x = Number(L, 2), y = Number(L, 3), z = Number(L, 4);
    if (p == NULL)
        return luaL_error(L, "a part can only be turned while the ship is shown, not in the constructor");
    luaL_argcheck(L, strlen(name) < sizeof p->parts[0].name, 1, "a part's name has up to 8 letters");
    unsigned i = 0;
    while (i < p->numParts && strcmp(p->parts[i].name, name) != 0)
        i++;
    if (i == SHIP_PARTS_MAX)
        return luaL_error(L, "there are too many parts");
    if (i == p->numParts)
        strcpy(p->parts[p->numParts++].name, name);
    p->parts[i].x = x;
    p->parts[i].y = y;
    p->parts[i].z = z;
    return 0;
}

static int Game_Set(lua_State* L)       // name, value
{
    static const char* const names[] = {"thrust", "tilt", "turn", "lift", "hover", "shadow_width", "shadow_length", NULL};
    ShipPose* p = Self(L)->pose;
    const int i = luaL_checkoption(L, 1, NULL, names);
    float v = Number(L, 2);
    if (p == NULL)
        return luaL_error(L, "this can only be set while the ship is shown, not in the constructor");
    if (i == 0)
        v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    if (i >= 4)
        v = v < 0.0f ? 0.0f : v > 10.0f ? 10.0f : v;
    float* const to[] = {&p->thrust, &p->tilt, &p->turn, &p->lift, &p->hover, &p->shadowW, &p->shadowL};
    *to[i] = v;
    return 0;
}

static int Game_Camera(lua_State* L)    // camera, name, value
{
    static const char* const names[] = {"x", "y", "z", "target_x", "target_y", "target_z", NULL};
    const int camera = luaL_checkint(L, 1), i = luaL_checkoption(L, 2, NULL, names);
    const float v = Number(L, 3);
    luaL_argcheck(L, camera >= 0 && camera < SHIP_CAMERAS, 1, "the cameras are 0 to 15");
    ShipCamera* c = &Self(L)->cameras[camera];
    c->set |= 1u << i;
    c->at[i] = v < -100.0f ? -100.0f : v > 100.0f ? 100.0f : v;
    return 0;
}

// Only the modules that are part of the program.
static int Game_Require(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    lua_getfield(L, LUA_REGISTRYINDEX, "rs3d.modules");
    lua_getfield(L, -1, name);
    if (lua_isnil(L, -1))
        return luaL_error(L, "there is no module '%s': a script can only use 'game', 'class' and 'class.object'", name);
    return 1;
}

// ---- running it, inside lua_cpcall: no error gets out of there ----

static void Chunk(lua_State* L, const char* text, size_t size, const char* name)
{
    if (luaL_loadbufferx(L, text, size, name, "t") != 0)        // "t": no compiled code, that is not checked by anything
        lua_error(L);
}

static void Module(lua_State* L, const unsigned char* text, size_t size, const char* chunk, const char* name, const char* global)
{
    Chunk(L, (const char*)text, size, chunk);
    lua_call(L, 0, 1);
    lua_getfield(L, LUA_REGISTRYINDEX, "rs3d.modules");
    lua_pushvalue(L, -2);
    lua_setfield(L, -2, name);
    lua_pop(L, 1);
    lua_setglobal(L, global);
}

static void Begin(lua_State* L)
{
    lua_getfield(L, LUA_REGISTRYINDEX, "rs3d.modules");
    lua_getfield(L, -1, "class.object");
    lua_getfield(L, -1, "new");
    lua_getfield(L, LUA_REGISTRYINDEX, "rs3d.class");
    lua_call(L, 1, 1);
    lua_setfield(L, LUA_REGISTRYINDEX, "rs3d.ship");
}

static void LoadAll(lua_State* L, const ShipScript* s)
{
    static const luaL_Reg libs[] = {{"", luaopen_base}, {"math", luaopen_math}, {"string", luaopen_string}, {"table", luaopen_table},
        {"bit", luaopen_bit}};
    // What makes code out of text or bytes, reaches into other functions, or has the collector run code. (The functions that read files
    // are not in the program at all: third_party/patches/luajit-barebones.patch.) And xpcall: what handles its errors would run inside of
    // Hook, where nothing stops it.
    static const char* const without[] = {"load", "loadstring", "loadfile", "dofile", "getfenv", "setfenv", "newproxy", "gcinfo",
        "collectgarbage", "module", "require", "coroutine", "print", "xpcall"};
    static const luaL_Reg game[] = {{"part", Game_Part}, {"set", Game_Set}, {"camera", Game_Camera}};
    for (size_t i = 0; i < sizeof libs / sizeof libs[0]; i++) {
        lua_pushcfunction(L, libs[i].func);
        lua_pushstring(L, libs[i].name);
        lua_call(L, 1, 0);
    }
    for (size_t i = 0; i < sizeof without / sizeof without[0]; i++) {
        lua_pushnil(L);
        lua_setglobal(L, without[i]);
    }
    lua_getglobal(L, "string");
    lua_pushnil(L);
    lua_setfield(L, -2, "dump");
    lua_pushnil(L);
    lua_setfield(L, LUA_REGISTRYINDEX, "_LOADED");
    lua_pushcfunction(L, Game_Print);
    lua_setglobal(L, "print");
    lua_pushcfunction(L, Game_Require);
    lua_setglobal(L, "require");
    lua_newtable(L);
    lua_setfield(L, LUA_REGISTRYINDEX, "rs3d.modules");
    Module(L, k_classLua, sizeof k_classLua, "@class.lua", "class", "class");
    Module(L, k_objectLua, sizeof k_objectLua, "@object.lua", "class.object", "object");
    lua_getfield(L, LUA_REGISTRYINDEX, "rs3d.modules");
    lua_newtable(L);
    for (size_t i = 0; i < sizeof game / sizeof game[0]; i++) {
        lua_pushcfunction(L, game[i].func);
        lua_setfield(L, -2, game[i].name);
    }
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, "rs3d.state");
    lua_setfield(L, -2, "state");
    lua_setfield(L, -2, "game");
    lua_pop(L, 1);
    Chunk(L, (const char*)k_shipLua, sizeof k_shipLua, "@Ship");
    lua_call(L, 0, 0);

    const char* text = s->text;
    unsigned size = s->size;
    if (size >= 3 && memcmp(text, "\xef\xbb\xbf", 3) == 0) {
        text += 3;                  // Notepad's mark for UTF-8
        size -= 3;
    }
    Chunk(L, text, size, "@ship.lua");
    lua_call(L, 0, 1);
    if (!lua_istable(L, -1))
        luaL_error(L, "it has to return the ship's class at its end");
    lua_getfield(L, -1, "classname");
    if (lua_type(L, -1) != LUA_TSTRING)
        luaL_error(L, "what it returns is no class of class.create");
    lua_setfield(L, LUA_REGISTRYINDEX, "rs3d.class");
}

static void Call(lua_State* L, const ShipScript* s)
{
    static const char* const names[] = {[SHIPCALL_FLY] = "OnFly", [SHIPCALL_ENGINES] = "OnEngines", [SHIPCALL_HANGAR] = "OnHangar"};
    const ShipState* st = s->state;
    const struct { const char* name; float value; } fields[] = {{"speed", st->speed}, {"speed_min", st->speedMin},
        {"speed_cruise", st->speedCruise}, {"speed_max", st->speedMax}, {"pitch", st->pitch}, {"roll", st->roll},
        {"shields", st->shields}, {"scale", st->scale}, {"floor", st->floor}, {"bottom", st->bottom}};
    lua_getfield(L, LUA_REGISTRYINDEX, "rs3d.state");
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; i++) {
        lua_pushnumber(L, fields[i].value);
        lua_setfield(L, -2, fields[i].name);
    }
    lua_getfield(L, LUA_REGISTRYINDEX, "rs3d.ship");
    lua_getfield(L, -1, names[s->call]);
    if (!lua_isfunction(L, -1))
        luaL_error(L, "%s is no function", names[s->call]);
    lua_pushvalue(L, -2);
    lua_pushnumber(L, s->call == SHIPCALL_FLY ? st->dt : s->call == SHIPCALL_ENGINES ? st->speed : st->t);
    lua_call(L, 2, 0);
}

static int Run(lua_State* L)
{
    ShipScript* s = lua_touserdata(L, 1);
    if (s->what == RUN_LOAD)
        LoadAll(L, s);
    if (s->what == RUN_BEGIN)
        Begin(L);
    if (s->what == RUN_CALL)
        Call(L, s);
    return 0;
}

static bool Try(ShipScript* s, unsigned hooks)
{
    const char here = 0;
    s->stack = &here;
    s->hooks = hooks;
    s->start = clock();
    lua_sethook(s->L, Hook, LUA_MASKCOUNT, HOOK_STEPS);
    s->works = lua_cpcall(s->L, Run, s) == 0;
    if (!s->works) {
        const char* why = lua_type(s->L, -1) == LUA_TSTRING ? lua_tostring(s->L, -1) : NULL;
        char text[200];
        snprintf(text, sizeof text, "its script is off: %s", why ? why : "it ended with an error");
        for (char* c = text; *c; c++)
            if ((unsigned char)*c < ' ')
                *c = ' ';
        s->tell(s->context, true, text);
    }
    lua_settop(s->L, 0);
    s->stack = NULL;
    return s->works;
}

ShipScript* shipscript_Load(const char* text, unsigned size, ShipScriptTell tell, void* context)
{
    ShipScript* s = calloc(1, sizeof *s);
    if (s != NULL)
        s->L = luaL_newstate();
    if (s == NULL || s->L == NULL) {
        free(s);
        tell(context, true, "its script is off: Lua does not start");
        return NULL;
    }
    s->alloc = lua_getallocf(s->L, &s->allocData);
    lua_setallocf(s->L, Alloc, s);
    lua_gc(s->L, LUA_GCSETPAUSE, 120);
    s->tell = tell;
    s->context = context;
    s->what = RUN_LOAD;
    s->text = text;
    s->size = size;
    const bool ok = Try(s, LOAD_HOOKS);
    s->text = NULL;
    if (ok)
        shipscript_Begin(s);
    if (!s->works) {
        shipscript_Free(s);
        return NULL;
    }
    return s;
}

void shipscript_Free(ShipScript* s)
{
    if (s == NULL)
        return;
    lua_setallocf(s->L, s->alloc, s->allocData);        // it gives back all of its memory at once
    lua_close(s->L);
    free(s);
}

bool shipscript_Works(const ShipScript* s) { return s != NULL && s->works; }

void shipscript_Begin(ShipScript* s)
{
    if (!shipscript_Works(s))
        return;
    memset(s->cameras, 0, sizeof s->cameras);
    s->lines = 0;
    s->what = RUN_BEGIN;
    if (!Try(s, CALL_HOOKS))
        memset(s->cameras, 0, sizeof s->cameras);
}

void shipscript_Call(ShipScript* s, enum ShipCall call, const ShipState* state, ShipPose* pose)
{
    *pose = k_shipPose;
    if (!shipscript_Works(s))
        return;
    s->what = RUN_CALL;
    s->call = call;
    s->state = state;
    s->pose = pose;
    if (!Try(s, CALL_HOOKS))
        *pose = k_shipPose;
    s->pose = NULL;
}

const ShipCamera* shipscript_Cameras(const ShipScript* s) { return s->cameras; }

#else
ShipScript* shipscript_Load(const char* text, unsigned size, ShipScriptTell tell, void* context)
{
    (void)text;
    (void)size;
    tell(context, true, "its script is off: this build of the game has no Lua (RE_SCRIPTS)");
    return NULL;
}
void shipscript_Free(ShipScript* s) { (void)s; }
bool shipscript_Works(const ShipScript* s) { (void)s; return false; }
void shipscript_Begin(ShipScript* s) { (void)s; }
void shipscript_Call(ShipScript* s, enum ShipCall call, const ShipState* state, ShipPose* pose)
{
    (void)s;
    (void)call;
    (void)state;
    *pose = k_shipPose;
}
const ShipCamera* shipscript_Cameras(const ShipScript* s)
{
    static const ShipCamera none[SHIP_CAMERAS];
    (void)s;
    return none;
}
#endif
#endif
