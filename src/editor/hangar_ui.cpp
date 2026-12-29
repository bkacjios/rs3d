// RE_EDITOR: the Hangar screen and the package dialogs (see hangar_ui.h).
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include <dear-imgui/imgui.h>

#include "editor/asset_db.h"
#include "editor/asset_ui.h"
#include "editor/console.h"
#include "editor/editor.h"
#include "editor/edui.h"
#include "editor/hangar_scene.h"
#include "editor/hangar_ui.h"
#include "editor/hangar_gpu.h"
#include "editor/mod_package.h"

extern "C" void re_LogAt(int level, const char* fmt, ...);       // re/hook.h (C)
enum { LOG_WARNING = 1, LOG_ERROR = 2 };

namespace hangar_ui {
namespace {

using hangar::V3;

float S() { return edui_Scale(); }

const ImVec4 kRed(1.0f, 0.5f, 0.4f, 1), kAmber(0.95f, 0.75f, 0.4f, 1), kGreen(0.5f, 0.9f, 0.5f, 1);
const ImU32 kCamCol = IM_COL32(90, 190, 255, 255), kLookCol = IM_COL32(150, 130, 255, 200), kWayCol = IM_COL32(255, 190, 70, 255),
            kFreeCol = IM_COL32(110, 230, 120, 255), kTakenCol = IM_COL32(190, 190, 195, 255), kStandCol = IM_COL32(255, 110, 150, 255);

struct State {
    bool shown = false, loaded = false;
    hangar::Scene scene;
    hangar::Director dir;
    int place = 1, ship = -1;           // chosen; ship -1: nothing stands there
    bool playing = false;               // a take-off
    float clock = 0;
    bool freeCam = false;
    V3 pivot;                           // of the free camera
    float yaw = 0, pitch = 0, dist = 10;    // degrees, pitch > 0 looks down
    bool camWay = true, waysOut = true, spots = true, names = true, stands = false, live = true;
    bool gpu = false;                   // the game's renderer draws it, in the hole of the window
    ImVec2 hole[2];
    unsigned long long picture = 0;
    int pw = 0, ph = 0;
    std::string drawn;
    std::map<std::string, unsigned long long> icons;
    std::string iconText;
    unsigned long long icon = 0;
    ImVec2 pressed;
    std::map<int, std::string> noPart;  // by mod: the parts, each with a space, that its script turns and its model has not
    // Play: the hangar as the game has it, with its keys
    bool play = false, picked = false;  // picked: it takes off as soon as the camera is there
    int playPlace = 1;                  // where it began, and what stood at the places
    std::vector<int> playOn;
    // what is said about a ship: the files still to come, the one that is heard
    std::vector<std::string> say;
    std::string said;
} u;

void Wrapped(const ImVec4& c, const char* text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, c);
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}
void Note(const char* text) { Wrapped(ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled), text); }

const ImGuiWindowFlags kDialog = ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_AlwaysAutoResize;

// ---- what is said about the ships ----

const int kSayKey = 90000;              // of assets::Play

// The sounds of the ship as the game finds them (main/speech_files.c); ship -1: none.
std::vector<std::string> SoundsOf(int ship)
{
    std::vector<std::string> out;
    if (ship < 0)
        return out;
    const int mod = u.scene.ships[(size_t)ship].mod;
    const bool naboo = mod < 0 && u.scene.ships[(size_t)ship].title.compare(0, 5, "NABOO") == 0;
    if (mod < 0 && !naboo)
        return out;
    const std::string folder = mod >= 0 ? "mods/" + u.scene.mods[(size_t)mod].folder + "/hangar/" : "";
    auto low = [](std::string t) {
        for (char& c : t)
            c = (char)tolower((unsigned char)c);
        return t;
    };
    for (const assets::File& f : assets::Files()) {
        const std::string path = low(f.path);
        if (f.group != "mods" || path.size() < 5 || path.compare(path.size() - 4, 4, ".wav") != 0)
            continue;
        const size_t slash = f.path.rfind('/');
        if (naboo ? path.find("/speech/naboo_") != std::string::npos : slash + 1 == folder.size() && path.compare(0, slash + 1, low(folder)) == 0)
            out.push_back(f.path);
    }
    std::sort(out.begin(), out.end(), [&](const std::string& a, const std::string& b) { return low(a) < low(b); });
    if (out.size() > 4)
        out.resize(4);
    return out;
}

void Hush()
{
    u.say.clear();
    if (assets::Playing() == kSayKey)
        assets::Stop();
    u.said.clear();
}

// One after the other. Called again every frame.
void Say()
{
    if (assets::Playing() == kSayKey)
        return;
    u.said.clear();
    while (!u.say.empty() && u.said.empty()) {
        const std::string path = u.say.front();
        u.say.erase(u.say.begin());
        std::vector<int16_t> pcm;
        int rate = 0;
        const std::string wrong = assets::ReadWav(path, pcm, rate);
        if (!wrong.empty()) {
            re_LogAt(LOG_WARNING, "%s: %s\n", path.c_str(), wrong.c_str());
            continue;
        }
        assets::Play(pcm, rate, -1, kSayKey);
        if (assets::Playing() == kSayKey)
            u.said = path;
    }
}

// ---- choosing ----

void SelectShip(int ship, bool go = true)
{
    if (ship != u.ship)
        Hush();
    u.ship = ship;
    if (ship >= 0) {
        u.place = u.scene.ships[(size_t)ship].place;
        u.scene.onPlace[(size_t)u.place] = ship;
    }
    u.playing = false;
    if (go)
        u.dir.Go(u.scene, u.place);
}

void SelectPlace(int place)
{
    if (place != u.place)
        Hush();
    u.place = place;
    u.ship = u.scene.onPlace[(size_t)place];
    u.playing = false;
    u.dir.Go(u.scene, place);
}

int ModIndex(const std::string& folder)
{
    for (size_t i = 0; i < u.scene.mods.size(); i++)
        if (u.scene.mods[i].folder == folder)
            return (int)i;
    return -1;
}

// What the game would say about a mod's ship.ini.
void Report(int mod)
{
    const hangar::Mod& m = u.scene.mods[(size_t)mod];
    if (m.off)
        return;
    const std::string file = "mods/" + m.folder + "/ship.ini";
    if (m.ship.wrong[0])
        re_LogAt(LOG_ERROR, "%s: the game leaves the ship out: %s\n", file.c_str(), m.ship.wrong);
    for (int i = 0; i < m.ship.problems; i++)
        re_LogAt(LOG_WARNING, "%s: %s\n", file.c_str(), m.ship.problem[i]);
}

void LoadMods()
{
    u.noPart.clear();
    edgpu_Reset();
    u.scene.LoadMods();
    for (int i = 0; i < (int)u.scene.mods.size(); i++)
        Report(i);
}

// A package for the renderer; false: it has to do without.
bool LoadGpu(const std::string& path)
{
    if (edgpu_Has(path.c_str()))
        return true;
    std::vector<uint8_t> hmt, hob, xwing;
    if (!assets::ReadPath(path + "_HMT", hmt) || !assets::ReadPath(path + "_HOB", hob))
        hmt.clear();
    bool mods = false;
    for (int i = 0; i < (int)u.scene.mods.size(); i++)
        if (u.scene.mods[(size_t)i].package == path) {
            mods = true;
            if (!hmt.empty() && assets::ReadPath("pl_crafts/xwing_HMT", xwing))
                edship_TakePilot(i, hmt.data(), (uint32_t)hmt.size(), xwing.data(), (uint32_t)xwing.size());
        }
    const bool metal = mods || path.compare(0, 10, "imp_stuff/") == 0 || path.compare(0, 10, "pl_crafts/") == 0;
    return edgpu_Load(path.c_str(), hmt.empty() ? nullptr : hmt.data(), (uint32_t)hmt.size(), hob.data(), (uint32_t)hob.size(), metal) != 0;
}

// The frame to the renderer. rect: where it goes, in window pixels.
void DrawGpu(const hangar::Camera& cam, std::vector<hangar::Instance>& things, const std::map<int, EdPose>& poses, ImVec2 p0, ImVec2 size)
{
    ed_SetSceneRect((int)p0.x, (int)p0.y, (int)size.x, (int)size.y);
    V3 f = {cam.target.x - cam.eye.x, cam.target.y - cam.eye.y, cam.target.z - cam.eye.z};
    const float l = std::max(1e-6f, sqrtf(f.x * f.x + f.y * f.y + f.z * f.z));
    f = {f.x / l, f.y / l, f.z / l};
    const float flat = std::max(1e-6f, sqrtf(f.x * f.x + f.z * f.z));
    const V3 right = {f.z / flat, 0, -f.x / flat};
    const V3 down = {f.y * right.z - f.z * right.y, f.z * right.x - f.x * right.z, f.x * right.y - f.y * right.x};
    edgpu_Begin(&cam.eye.x, &right.x, &down.x, &f.x, cam.fov, u.freeCam ? 400.0f : 93.75f);
    std::stable_sort(things.begin(), things.end(), [](const hangar::Instance& a, const hangar::Instance& b) { return a.order < b.order; });
    for (const hangar::Instance& in : things) {
        EdGpuThing t = {};
        memcpy(t.turn, in.turn.m, sizeof t.turn);
        memcpy(t.pos, &in.pos.x, sizeof t.pos);
        t.shape = in.shadow;
        t.alpha = in.alpha;
        if (in.shadow < 0) {
            if (!LoadGpu(in.pkg->path))
                continue;
            t.package = in.pkg->path.c_str();
            t.model = in.pkg->models[(size_t)in.model].name.c_str();
            t.layer = in.layer == hangar::Instance::FIRST ? EDGPU_FIRST : in.layer == hangar::Instance::FAR ? EDGPU_FAR : EDGPU_NEAR;
            t.ship = in.ship >= 0;
            const auto p = poses.find(in.ship);
            t.pose = in.ship >= 0 && p != poses.end() ? &p->second : nullptr;
            t.flames = in.flames;
        }
        edgpu_Add(&t);
    }
    edgpu_End();
}

void ReloadScript(int mod);

int SelectedMod() { return u.ship >= 0 ? u.scene.ships[(size_t)u.ship].mod : -1; }

void LoadScene()
{
    if (u.loaded)
        return;
    u.loaded = true;
    u.scene.Load();
    if (!u.scene.error.empty())
        return;
    LoadMods();
    u.place = 1;
    for (const hangar::Ship& s : u.scene.ships)     // a mod's ship first: that is what this is for
        if (s.mod >= 0) {
            u.place = s.place;
            break;
        }
    u.ship = u.scene.onPlace[(size_t)u.place];
    u.dir.Start(u.scene, u.place);
}

// ---- playing ----

// To the beginning: every ship is parked, the camera is where it was.
void ResetPlay()
{
    Hush();
    u.playing = u.picked = u.freeCam = false;
    u.scene.onPlace = u.playOn;
    u.place = u.playPlace;
    u.ship = u.scene.onPlace[(size_t)u.place];
    u.scene.Begin();
    u.dir.Start(u.scene, u.place);
}

void Play(bool play)
{
    if (play == u.play || !u.scene.error.empty())
        return;
    if (play) {
        if (u.ship < 0)                 // the camera does not stop at a free spot
            for (int p = 1; p < (int)u.scene.places.size() && u.ship < 0; p++)
                if (u.scene.onPlace[(size_t)p] >= 0)
                    SelectPlace(p);
        if (u.ship < 0)
            return;
        u.playPlace = u.place;
        u.playOn = u.scene.onPlace;
    }
    u.play = play;
    ResetPlay();
}

void TakeOff()
{
    Hush();
    if (u.dir.ship >= 0)
        u.dir.Start(u.scene, u.place);
    u.dir.TakeOff(u.scene, u.ship);
    u.playing = true;
    u.picked = false;
}

// The next ship that shares the spot.
void TakeTurn(int step)
{
    const std::vector<int> on = u.scene.ShipsOn(u.place);
    const size_t at = (size_t)(std::find(on.begin(), on.end(), u.ship) - on.begin());
    if (on.size() > 1)
        SelectShip(on[(at + on.size() + (size_t)step) % on.size()]);
}

// The TIE Interceptor's place and those beside it, in the order of the left arrow. step 0: the first where a ship is.
int NextTie(int step)
{
    std::vector<int> row;
    size_t at = 0;
    for (int p = 1; p < (int)u.scene.places.size(); p++)
        if (u.scene.places[(size_t)p].behindFalcon && u.scene.onPlace[(size_t)p] >= 0) {
            if (p == u.place)
                at = row.size();
            row.push_back(p);
        }
    return row.empty() ? 0 : row[step ? (at + row.size() + (size_t)step) % row.size() : 0];
}

int FalconPlace()
{
    for (int p = 1; p < (int)u.scene.places.size(); p++)
        if (u.scene.places[(size_t)p].like == 6 && u.scene.places[(size_t)p].actor[0])
            return p;
    return 1;
}

enum PlayKey { PLAY_LEFT, PLAY_RIGHT, PLAY_UP, PLAY_DOWN, PLAY_SELECT, PLAY_CANCEL, PLAY_SPEAK };

void NextShip(int dir);

// As Hangar_Draw (frontend/select_craft.c) takes them.
void PlayPressed(PlayKey k)
{
    if (k == PLAY_SPEAK) {
        if (!u.playing && u.say.empty() && u.said.empty())
            u.say = SoundsOf(u.ship);
        return;
    }
    if (u.playing) {
        if (k == PLAY_SELECT || k == PLAY_CANCEL)
            ResetPlay();
        return;
    }
    if (k == PLAY_CANCEL) {
        Play(false);
        return;
    }
    u.freeCam = false;
    if (k == PLAY_SELECT) {
        u.picked = true;
        return;
    }
    u.picked = false;
    const bool ties = u.scene.places[(size_t)u.place].behindFalcon;
    if (k == PLAY_LEFT || k == PLAY_RIGHT) {
        const int dir = k == PLAY_LEFT ? 1 : -1;
        if (!ties)
            NextShip(dir);
        else if (NextTie(dir) != u.place)
            SelectPlace(NextTie(dir));
    } else if (k == PLAY_DOWN && ties) {
        SelectPlace(FalconPlace());
    } else if (k == PLAY_UP && u.place == FalconPlace() && NextTie(0)) {
        SelectPlace(NextTie(0));
    } else {
        TakeTurn(k == PLAY_UP && !ties ? -1 : 1);
    }
}

// The folders of the mods have changed.
void Reload()
{
    Hush();
    Play(false);
    std::string was = SelectedMod() >= 0 ? u.scene.mods[(size_t)SelectedMod()].folder : "";
    assets::RefreshMods();
    asset_ui::ModsChanged();
    u.iconText.clear();
    if (!u.loaded || !u.scene.error.empty())
        return;
    u.playing = false;
    LoadMods();
    const int ship = was.empty() ? -1 : u.scene.ShipOfMod(was);
    if (ship >= 0)
        SelectShip(ship);
    else
        SelectPlace(u.place);
}

// Its text has changed.
void Changed(int mod)
{
    const std::string folder = u.scene.mods[(size_t)mod].folder;
    const int was = u.place;
    u.scene.ReadMod(mod);
    u.scene.Place();
    u.playing = false;
    const int ship = u.scene.ShipOfMod(folder);
    u.ship = ship;
    if (ship >= 0) {
        u.place = u.scene.ships[(size_t)ship].place;
        u.scene.onPlace[(size_t)u.place] = ship;
    }
    if (u.place != was)
        u.dir.Go(u.scene, u.place);
}

bool SaveMod(int mod)
{
    hangar::Mod& m = u.scene.mods[(size_t)mod];
    const std::string path = "mods/" + m.folder + "/ship.ini";
    if (!modpack::WriteFile(path, modpack::Bytes(m.text.begin(), m.text.end()))) {
        ed_SetProblem("cannot write %s", path.c_str());
        return false;
    }
    m.saved = m.text;
    ed_SetStatus("saved %s; the game reads it at its next start", path.c_str());
    Report(mod);
    return true;
}

void ReloadScript(int mod)
{
    u.noPart.erase(mod);
    u.scene.ReadScript(mod);
    Changed(mod);                       // a script may stand where another ship would not
    if (edship_ScriptWorks(mod))
        ed_SetStatus("read mods/%s/ship.lua again", u.scene.mods[(size_t)mod].folder.c_str());
}

// The next ship to the left (1) or right (-1), as the arrow keys go in the game.
void NextShip(int dir)
{
    const float at = u.scene.places[(size_t)u.place].behindFalcon ? 0.3f : u.scene.places[(size_t)u.place].tab;
    int best = -1;
    float least = 2;
    for (int p = 1; p < (int)u.scene.places.size(); p++) {
        const EdPlace& pl = u.scene.places[(size_t)p];
        if (p == u.place || pl.behindFalcon || u.scene.onPlace[(size_t)p] < 0)
            continue;
        float d = (pl.tab - at) * dir;
        if (d <= 0)
            d += 1;
        if (d < least) {
            least = d;
            best = p;
        }
    }
    if (best > 0)
        SelectPlace(best);
}

// ---- the view ----

V3 Add(V3 a, V3 b, float k) { return {a.x + b.x * k, a.y + b.y * k, a.z + b.z * k}; }
V3 FreeDir()
{
    const float y = u.yaw / 57.29578f, p = u.pitch / 57.29578f;
    return {sinf(y) * cosf(p), sinf(p), cosf(y) * cosf(p)};
}

void SetFree(V3 eye, V3 target)
{
    const V3 d = Add(target, eye, -1);
    u.dist = std::max(0.5f, sqrtf(d.x * d.x + d.y * d.y + d.z * d.z));
    u.yaw = atan2f(d.x, d.z) * 57.29578f;
    u.pitch = asinf(std::max(-1.0f, std::min(1.0f, d.y / u.dist))) * 57.29578f;
    u.pivot = target;
}

hangar::Camera Cam()
{
    if (!u.freeCam)
        return u.dir.cam;
    hangar::Camera c;
    c.target = u.pivot;
    c.eye = Add(u.pivot, FreeDir(), -u.dist);
    return c;
}

struct Overlay {
    ImDrawList* dl;
    hangar::Camera cam;
    ImVec2 at;
    int w, h;

    bool Point(V3 p, ImVec2& out) const
    {
        float x, y, z;
        if (!hangar::Project(cam, w, h, p, x, y, z) || fabsf(x) > 20000 || fabsf(y) > 20000)
            return false;
        out = ImVec2(at.x + x, at.y + y);
        return true;
    }
    void Line(const std::vector<V3>& pts, ImU32 col, float width, bool closed = false) const
    {
        std::vector<ImVec2> run;
        auto flush = [&] {
            if (run.size() > 1)
                dl->AddPolyline(run.data(), (int)run.size(), col, width * S(), 0);
            run.clear();
        };
        for (size_t i = 0; i < pts.size() + (closed ? 1 : 0); i++) {
            ImVec2 q;
            if (Point(pts[i % pts.size()], q))
                run.push_back(q);
            else
                flush();
        }
        flush();
    }
    void Way(const hangar::Route& r, ImU32 col, float width, float from = 0, float to = 1) const
    {
        if (r.Empty())
            return;
        std::vector<V3> pts;
        for (int i = 0; i <= 160; i++)
            pts.push_back(r.At(from + (to - from) * i / 160));
        Line(pts, col, width);
    }
    void Dot(V3 p, ImU32 col, float size) const
    {
        ImVec2 q;
        if (Point(p, q))
            dl->AddCircleFilled(q, size * S(), col);
    }
    void Ring(V3 c, float r, ImU32 col, float width) const
    {
        std::vector<V3> pts;
        for (int i = 0; i < 48; i++)
            pts.push_back({c.x + r * cosf(i * 6.2831853f / 48), c.y, c.z + r * sinf(i * 6.2831853f / 48)});
        Line(pts, col, width, true);
    }
    // a small camera: where it stands and what it sees
    void Camera(const hangar::Camera& c, ImU32 col, float size) const
    {
        V3 f = Add(c.target, c.eye, -1);
        const float l = std::max(1e-4f, sqrtf(f.x * f.x + f.y * f.y + f.z * f.z));
        f = {f.x / l, f.y / l, f.z / l};
        const float s = std::max(1e-4f, sqrtf(f.x * f.x + f.z * f.z));
        const V3 r = {f.z / s, 0, -f.x / s}, d = {f.y * r.z - f.z * r.y, f.z * r.x - f.x * r.z, f.x * r.y - f.y * r.x};
        V3 corner[4];
        for (int i = 0; i < 4; i++)
            corner[i] = Add(Add(Add(c.eye, f, size), r, (i == 0 || i == 3 ? -0.55f : 0.55f) * size), d, (i < 2 ? -0.41f : 0.41f) * size);
        Line({corner[0], corner[1], corner[2], corner[3]}, col, 1.5f, true);
        for (V3 k : corner)
            Line({c.eye, k}, col, 1.5f);
    }
};

void DrawOverlay(const Overlay& o, int& hoverPlace)
{
    const hangar::Scene& sc = u.scene;
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    if (u.spots)
        for (int p = 1; p < (int)sc.places.size(); p++) {
            const bool taken = sc.onPlace[(size_t)p] >= 0;
            o.Ring(sc.PlacePos(p), sc.places[(size_t)p].reach, p == u.place ? IM_COL32_WHITE : taken ? kTakenCol : kFreeCol, p == u.place ? 2.5f : 1.5f);
        }
    if (u.camWay) {
        o.Way(sc.cam[0], kCamCol, 2);
        o.Way(sc.cam[1], kLookCol, 1);
        o.Way(sc.cam[4], kCamCol, 2);
        o.Way(sc.cam[5], kLookCol, 1);
        for (int p = 1; p < (int)sc.places.size(); p++) {
            const EdPlace& pl = sc.places[(size_t)p];
            if (p != u.place && sc.onPlace[(size_t)p] < 0)
                continue;
            const V3 off = {pl.camPos[0], pl.camPos[1], pl.camPos[2]};
            const V3 stop = pl.behindFalcon ? sc.cam[4].At(1) : sc.cam[0].At(pl.tab);
            const V3 look = pl.offRound ? V3{pl.camTarget[0], pl.camTarget[1], pl.camTarget[2]} : pl.behindFalcon ? sc.cam[5].At(1) : sc.cam[1].At(pl.tabTarget);
            const V3 eye = pl.offRound ? off : stop;
            o.Dot(stop, kCamCol, p == u.place ? 5.0f : 3.5f);
            if (pl.offRound)
                o.Line({stop, off}, kCamCol, 1.5f);
            if (p == u.place) {
                o.Line({eye, look}, kLookCol, 1.5f);
                o.Dot(look, kLookCol, 4);
                if (u.freeCam)
                    o.Camera({eye, look}, kCamCol, 1.2f);
            }
        }
    }
    if (u.waysOut) {
        for (int p = 1; p < (int)sc.places.size(); p++)
            if (sc.onPlace[(size_t)p] >= 0) {
                hangar::Route w = sc.ships[(size_t)sc.onPlace[(size_t)p]].way;
                w.origin.y += 26 - w.At(0).y;           // where it flies, after it has lifted off
                o.Way(w, p == u.place ? kWayCol : IM_COL32(255, 190, 70, 90), p == u.place ? 2.5f : 1.2f);
            }
        o.Way(sc.cam[sc.outRight ? 3 : 2], kWayCol, 2);
    }
    if (u.stands)
        for (int i = 0; i < 9; i++) {
            const bool mine = i == sc.places[(size_t)u.place].like - 1;
            o.Dot(sc.watch[i], kStandCol, mine ? 6.0f : 3.5f);
            ImVec2 q;
            if (o.Point(sc.watch[i], q)) {
                char t[40];
                snprintf(t, sizeof t, "take-off camera %d%s", i + 1, mine ? " (this one's)" : "");
                o.dl->AddText(ImVec2(q.x + 8 * S(), q.y - 8 * S()), kStandCol, t);
            }
        }
    if (u.freeCam && (u.playing || u.camWay))
        o.Camera(u.dir.cam, IM_COL32(255, 255, 255, 230), 1.6f);
    // names, and what a click would choose
    hoverPlace = 0;
    float nearest = 1e9f;
    for (int p = 1; p < (int)sc.places.size(); p++) {
        const int ship = sc.onPlace[(size_t)p];
        V3 top = sc.PlacePos(p);
        top.y = ship >= 0 ? sc.ships[(size_t)ship].rest.y - 2.2f : hangar::FLOOR;
        ImVec2 q;
        float x, y, z;
        if (!hangar::Project(o.cam, o.w, o.h, {top.x, top.y + (ship >= 0 ? 1.6f : 0.0f), top.z}, x, y, z))
            continue;
        const float reach = sc.places[(size_t)p].reach * 0.6f * o.h / z, dx = mouse.x - o.at.x - x, dy = mouse.y - o.at.y - y;
        if (dx * dx + dy * dy < reach * reach && z < nearest) {
            nearest = z;
            hoverPlace = p;
        }
        if (!u.names || (ship < 0 && !u.spots) || !o.Point(top, q))
            continue;
        const std::string text = ship >= 0 ? sc.ships[(size_t)ship].title : sc.places[(size_t)p].name;
        const ImVec2 ts = ImGui::CalcTextSize(text.c_str());
        const ImVec2 a(q.x - ts.x * 0.5f - 4 * S(), q.y - ts.y - 4 * S()), b(q.x + ts.x * 0.5f + 4 * S(), q.y);
        const bool over = mouse.x >= a.x && mouse.x < b.x && mouse.y >= a.y && mouse.y < b.y;
        if (over) {
            nearest = 0;
            hoverPlace = p;
        }
        o.dl->AddRectFilled(a, b, IM_COL32(20, 22, 26, over ? 230 : 150), 3 * S());
        o.dl->AddText(ImVec2(a.x + 4 * S(), a.y + 2 * S()),
                      p == u.place ? IM_COL32_WHITE : ship < 0 ? kFreeCol : sc.ships[(size_t)ship].mod >= 0 ? kWayCol : kTakenCol, text.c_str());
    }
}

// The place whose ship is under the mouse, 0 none.
int ShipUnder(const Overlay& o)
{
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int best = 0;
    float nearest = 1e9f;
    for (int p = 1; p < (int)u.scene.places.size(); p++) {
        const int s = u.scene.onPlace[(size_t)p];
        float x, y, z;
        if (s < 0 || !hangar::Project(o.cam, o.w, o.h, u.scene.ships[(size_t)s].rest, x, y, z) || z >= nearest)
            continue;
        const float reach = u.scene.ships[(size_t)s].reach * 0.8f * o.h / z, dx = mouse.x - o.at.x - x, dy = mouse.y - o.at.y - y;
        if (dx * dx + dy * dy < reach * reach) {
            nearest = z;
            best = p;
        }
    }
    return best;
}

// While playing: the ship's name as the game has it, and the keys.
void PlayText(ImDrawList* dl, ImVec2 p0, ImVec2 p1)
{
    ImFont* font = ImGui::GetFont();
    const float big = ImGui::GetFontSize() * 2;
    auto line = [&](const std::string& t, float size, float y, ImU32 col) {
        const float x = (p0.x + p1.x - font->CalcTextSizeA(size, FLT_MAX, 0, t.c_str()).x) * 0.5f;
        dl->AddText(font, size, ImVec2(x + S(), y + S()), IM_COL32(0, 0, 0, 200), t.c_str());
        dl->AddText(font, size, ImVec2(x, y), col, t.c_str());
    };
    const char* keys = "Enter or Esc: back to the beginning";
    if (!u.playing) {
        const std::vector<int> on = u.scene.ShipsOn(u.place);
        std::string name = u.ship >= 0 ? u.scene.ships[(size_t)u.ship].title : "";
        if (on.size() > 1)
            name += " " + std::to_string(std::find(on.begin(), on.end(), u.ship) - on.begin() + 1) + "/" + std::to_string(on.size());
        line(name, big, p1.y - big * 2.1f, IM_COL32(255, 220, 90, 255));
        keys = SoundsOf(u.ship).empty() ? "Left, Right, Up, Down: the other ships   Enter or a click on it: take off   drag: look round   Esc: stop"
                                        : "Left, Right, Up, Down: the other ships   Space: about it   Enter or a click on it: take off   drag: look round   Esc: stop";
    }
    line(keys, ImGui::GetFontSize(), p1.y - ImGui::GetFontSize() * 1.6f, IM_COL32(220, 220, 220, 220));
}

void View(ImVec2 size)
{
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##view", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight | ImGuiButtonFlags_MouseButtonMiddle);
    const bool hovered = ImGui::IsItemHovered(), active = ImGui::IsItemActive();
    const ImGuiIO& io = ImGui::GetIO();
    const float dt = std::min(0.1f, io.DeltaTime);

    // the game's camera and the ship that flies out, in the steps of a 60th of a second
    static float left;
    bool moving = false;
    for (left += dt; left >= 1 / 60.0f; left -= 1 / 60.0f)
        moving = u.dir.Step(u.scene, 1 / 60.0f);
    static bool wasMoving;
    if (moving)
        wasMoving = true;
    else if (wasMoving && left < 1 / 60.0f)
        wasMoving = false;
    if (u.playing && u.dir.ship >= 0 && !moving && u.dir.progress > 0.99f) {
        u.playing = false;
        if (u.play)
            ResetPlay();
        else
            u.dir.Start(u.scene, u.place);
    } else if (u.picked && !moving && left < 1 / 60.0f && u.ship >= 0) {
        TakeOff();
    }
    if (u.live)
        u.clock += dt;

    // the free camera
    if (hovered && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) || ImGui::IsMouseClicked(ImGuiMouseButton_Right) || ImGui::IsMouseClicked(ImGuiMouseButton_Middle)))
        u.pressed = io.MousePos;
    const bool drag = active && (fabsf(io.MousePos.x - u.pressed.x) + fabsf(io.MousePos.y - u.pressed.y) > 4 * S() ||
                                 ImGui::IsMouseDragging(ImGuiMouseButton_Left) || ImGui::IsMouseDragging(ImGuiMouseButton_Right));
    if ((drag || (hovered && io.MouseWheel != 0)) && !u.freeCam) {
        SetFree(u.dir.cam.eye, u.dir.cam.target);
        u.freeCam = true;
    }
    if (u.freeCam && drag) {
        const ImVec2 d = io.MouseDelta;
        if (ImGui::IsMouseDown(ImGuiMouseButton_Right)) {           // look round from where it is
            const V3 eye = Cam().eye;
            u.yaw += d.x * 0.25f / S();
            u.pitch = std::max(-89.0f, std::min(89.0f, u.pitch + d.y * 0.25f / S()));
            u.pivot = Add(eye, FreeDir(), u.dist);
        } else if (ImGui::IsMouseDown(ImGuiMouseButton_Middle)) {   // move across
            const float k = u.dist * 0.83f / std::max(1.0f, size.y), y = u.yaw / 57.29578f;
            const V3 right = {cosf(y), 0, -sinf(y)}, f = FreeDir();
            const V3 down = {f.y * right.z - f.z * right.y, f.z * right.x - f.x * right.z, f.x * right.y - f.y * right.x};
            u.pivot = Add(Add(u.pivot, right, -d.x * k), down, -d.y * k);
        } else {                                                    // round what it looks at
            u.yaw += d.x * 0.4f / S();
            u.pitch = std::max(-89.0f, std::min(89.0f, u.pitch + d.y * 0.4f / S()));
        }
    }
    if (hovered && io.MouseWheel != 0)
        u.dist = std::max(0.5f, std::min(150.0f, u.dist * powf(0.87f, io.MouseWheel)));

    // the picture: drawn again when something in it has changed; smaller while it moves on a large screen
    const hangar::Camera cam = Cam();
    const bool busy = moving || drag || u.live;
    const int fw = std::max(16, (int)size.x), fh = std::max(16, (int)size.y);
    const float k = std::min(1.0f, (busy ? 1280.0f : 2560.0f) / fw);
    const int w = std::max(16, (int)(fw * k)), h = std::max(16, (int)(fh * k));
    char key[400];
    int n = snprintf(key, sizeof key, "%dx%d %.3f %.3f %.3f %.3f %.3f %.3f %.2f %d %d %.2f %.2f %.2f", w, h, cam.eye.x, cam.eye.y, cam.eye.z,
                     cam.target.x, cam.target.y, cam.target.z, u.clock, u.scene.level, u.playing, u.dir.shipPos.x, u.dir.shipPos.y, u.dir.shipPos.z);
    std::string all(key, (size_t)n);
    for (int s : u.scene.onPlace)
        if (s >= 0) {
            const hangar::Ship& sh = u.scene.ships[(size_t)s];
            snprintf(key, sizeof key, "|%d %.3f %.2f %.2f", s, sh.scale, sh.rest.x, sh.rest.y);
            all += key;
        }
    std::map<int, EdPose> poses;            // of those that have a script
    for (int s : u.scene.onPlace) {
        const bool flies = u.playing && u.dir.ship == s;
        EdPose pose;
        if (s < 0 || !u.scene.Pose(u.scene.ships[(size_t)s], flies ? u.dir.shipPos : u.scene.ships[(size_t)s].rest, flies ? u.dir.Out() : 0, pose))
            continue;
        poses[s] = pose;
        const hangar::Ship& sh = u.scene.ships[(size_t)s];
        n = snprintf(key, sizeof key, "|%.2f %.2f %.2f %.3f %.2f %.2f", pose.thrust, pose.tilt, pose.turn, pose.lift, pose.shadow[0], pose.shadow[1]);
        all.append(key, (size_t)n);
        for (int i = 0; i < pose.parts; i++) {
            const auto& p = pose.part[i];
            n = snprintf(key, sizeof key, " %s %.2f %.2f %.2f", p.name, p.turn[0], p.turn[1], p.turn[2]);
            all.append(key, (size_t)n);
            bool there = false;
            for (const assets::Bone& b : sh.pkg->models[(size_t)sh.model].bones)
                there |= b.name == p.name;
            std::string& told = u.noPart[sh.mod];
            const std::string name = p.name + std::string(" ");
            if (!there && (" " + told).find(" " + name) == std::string::npos) {
                told += name;
                re_LogAt(LOG_WARNING, "mods/%s/ship.lua: its model has no part %s\n", u.scene.mods[(size_t)sh.mod].folder.c_str(), p.name);
            }
        }
    }
    u.gpu = edgpu_Can() != 0;
    if (u.gpu || all != u.drawn) {
        u.drawn = u.gpu ? "" : all;
        std::vector<hangar::Instance> things;
        u.scene.Instances(u.clock, things);
        if (u.gpu)
            u.scene.RoomShadows(things, things);
        for (int s : u.scene.onPlace) {
            if (s < 0)
                continue;
            const hangar::Ship& sh = u.scene.ships[(size_t)s];
            const bool flies = u.playing && u.dir.ship == s;
            const V3 pos = flies ? u.dir.shipPos : sh.rest, turn = flies ? u.dir.shipTurn : sh.turn;
            const EdPose* pose = poses.count(s) ? &poses[s] : nullptr;
            const size_t at = things.size();
            u.scene.ShipInstances(sh, pos, turn, pose, !u.gpu && pos.z < 24, things);
            if (sh.mod < 0 && sh.like != 7)         // Hangar_Init: the interceptor has none
                things[at].flames = flies && u.dir.Out() >= 1 ? 8.0f : 3.0f;
            if (u.gpu && pos.z < 24)
                u.scene.ShipShadow(sh, pos, turn, pose, things);
        }
        if (u.gpu) {
            DrawGpu(cam, things, poses, p0, size);
        } else {
            std::vector<uint8_t> px;
            hangar::Draw(things, cam, w, h, 0xff1c1612, px);
            if (u.picture)
                edui_SetImage(u.picture, w, h, px.data());
            else
                u.picture = edui_NewImage(w, h, px.data());
        }
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p1(p0.x + size.x, p0.y + size.y);
    if (u.gpu) {
        u.hole[0] = p0;
        u.hole[1] = p1;
    } else {
        dl->AddImage(ImTextureRef((ImTextureID)u.picture), p0, p1);
    }
    dl->PushClipRect(p0, p1, true);
    int over = 0;
    const Overlay o = {dl, cam, p0, fw, fh};
    if (u.play)
        over = u.playing ? 0 : ShipUnder(o);
    else
        DrawOverlay(o, over);
    if (hovered && over && !drag)
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    if (hovered && over && ImGui::IsMouseReleased(ImGuiMouseButton_Left) && fabsf(io.MousePos.x - u.pressed.x) + fabsf(io.MousePos.y - u.pressed.y) <= 4 * S()) {
        if (!u.play) {
            SelectPlace(over);
        } else {
            u.freeCam = false;
            u.picked = over == u.place;     // the one in front of the camera: it takes off
            if (!u.picked)
                SelectPlace(over);
        }
    }
    if (u.play) {
        PlayText(dl, p0, p1);
        dl->PopClipRect();
        return;
    }
    // what it shows, at the bottom
    char text[160];
    snprintf(text, sizeof text, "%s", u.freeCam ? "free camera   drag: round   right: look   middle: move   wheel: nearer"
                                                 : "the game's camera   drag or wheel: a free one");
    dl->AddText(ImVec2(p0.x + 8 * S(), p1.y - ImGui::GetTextLineHeight() - 6 * S()), IM_COL32(200, 200, 200, 180), text);
    // the lines' colours
    float x = p0.x + 8 * S();
    auto legend = [&](bool on, ImU32 col, const char* t) {
        if (!on)
            return;
        const float y = p0.y + 8 * S() + ImGui::GetTextLineHeight() * 0.5f;
        dl->AddLine(ImVec2(x, y), ImVec2(x + 16 * S(), y), col, 3 * S());
        dl->AddText(ImVec2(x + 20 * S(), p0.y + 8 * S()), IM_COL32(220, 220, 220, 230), t);
        x += 32 * S() + ImGui::CalcTextSize(t).x;
    };
    legend(u.camWay, kCamCol, "camera");
    legend(u.camWay, kLookCol, "looks at");
    legend(u.waysOut, kWayCol, "way out");
    legend(u.spots, kFreeCol, "free spot");
    if (u.playing)
        dl->AddRectFilled(ImVec2(p0.x, p1.y - 3 * S()), ImVec2(p0.x + size.x * u.dir.progress, p1.y), kWayCol);
    dl->PopClipRect();
}

// ---- the list ----

void List()
{
    const hangar::Scene& sc = u.scene;
    auto entry = [&](int s) {
        const hangar::Ship& sh = sc.ships[(size_t)s];
        ImGui::PushID(s);
        const bool dirty = sh.mod >= 0 && sc.mods[(size_t)sh.mod].text != sc.mods[(size_t)sh.mod].saved;
        const std::string label = sh.title + (dirty ? " *" : "");
        if (ImGui::Selectable(label.c_str(), s == u.ship))
            SelectShip(s);
        if (sh.mod >= 0 && ImGui::BeginPopupContextItem("##ship")) {
            const std::string folder = sc.mods[(size_t)sh.mod].folder;
            if (ImGui::MenuItem("Export as mod package..."))
                ExportMod(folder);
            ImGui::EndPopup();
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s\nspot: %s", sh.mod >= 0 ? ("mods/" + sc.mods[(size_t)sh.mod].folder).c_str() : "the game's", sc.places[(size_t)sh.place].name);
        ImGui::PopID();
    };
    if (ImGui::CollapsingHeader("Mods", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (size_t s = 0; s < sc.ships.size(); s++)
            if (sc.ships[s].mod >= 0)
                entry((int)s);
        for (size_t i = 0; i < sc.mods.size(); i++) {       // those that cannot be shown
            const hangar::Mod& m = sc.mods[i];
            if (sc.ShipOfMod(m.folder) >= 0)
                continue;
            ImGui::PushStyleColor(ImGuiCol_Text, kRed);
            ImGui::TextUnformatted(m.folder.c_str());
            ImGui::PopStyleColor();
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Left out: %s", m.ship.wrong);
        }
        if (sc.mods.empty())
            Note("No mod in \"mods\" has a ship.ini. Right-click a model in the Project window (Editor tab) to make a ship of it.");
    }
    if (ImGui::CollapsingHeader("The game's ships", ImGuiTreeNodeFlags_DefaultOpen))
        for (size_t s = 0; s < sc.ships.size(); s++)
            if (sc.ships[s].mod < 0)
                entry((int)s);
    if (ImGui::CollapsingHeader("Free spots", ImGuiTreeNodeFlags_DefaultOpen))
        for (int p = 1; p < (int)sc.places.size(); p++)
            if (sc.onPlace[(size_t)p] < 0) {
                ImGui::PushStyleColor(ImGuiCol_Text, p == u.place ? ImVec4(1, 1, 1, 1) : ImColor(kFreeCol).Value);
                if (ImGui::Selectable(sc.places[(size_t)p].name, p == u.place))
                    SelectPlace(p);
                ImGui::PopStyleColor();
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("room for a reach of %.1f", sc.places[(size_t)p].reach);
            }
}

// ---- the settings of a ship ----

std::string Pretty(const std::string& key)      // "speed_min": "Speed min"
{
    std::string s = key;
    std::replace(s.begin(), s.end(), '_', ' ');
    if (!s.empty())
        s[0] = (char)toupper((unsigned char)s[0]);
    return s;
}

const char* Hint(const std::string& name)
{
    static const std::map<std::string, const char*> hints = {
        {"ship.name", "Shown in the hangar, in capitals"},
        {"ship.package", "The model's two files, without _HMT and _HOB"},
        {"ship.model", "The model's name in the package"},
        {"ship.code", "The passcode that unlocks it, up to 10 letters and spaces. Empty: it is always there"},
        {"ship.missions", "It goes where this one may"},
        {"ship.cutscene_like", "The model of the game whose sound and shadow it has in the cutscenes"},
        {"flight.shields", "The TIE Fighter has 75, the Y-wing 350"},
        {"flight.turn", "How nimble it is, the TIE Fighter has 1.45"},
        {"flight.burst", "Speed of a burst on the special button, 0: none. The model needs two points trl"},
        {"guns.damage", "Times that of a normal laser"},
        {"guns.delay_single", "Seconds between shots, the guns in turn"},
        {"guns.delay_both", "Seconds between shots, the guns together"},
        {"hangar.spot", "Ships that name the same spot share it: down and up go through them"},
        {"hangar.height", "A larger number is lower, the floor is at 29.35. 0: as high above the floor as the TIEs"},
        {"hangar.scale", "The game's ships have 0.175"},
        {"hangar.shadow", "Width and length of its shadow on the floor"},
        {"icon.file", "A .tga of 64 x 80 pixels in the mod's folder"},
        {"icon.shield_file", "Another picture for the shield"},
    };
    const auto it = hints.find(name);
    return it == hints.end() ? nullptr : it->second;
}

// One setting. True: it was changed.
bool Setting(int mod, int key)
{
    hangar::Mod& m = u.scene.mods[(size_t)mod];
    const EdKey k = edship_Key(key);
    const std::string name = k.name;
    bool said = false;
    std::string text = modpack::IniGet(m.text, name, &said), now = text;
    char value[128];
    edship_Value(mod, key, value, sizeof value);
    if (!said && k.kind != EDKEY_TEXT && k.kind != EDKEY_ICON)
        now = value;
    ImGui::PushID(key);
    ImGui::AlignTextToFramePadding();
    if (said)
        ImGui::TextUnformatted(Pretty(name.substr(name.find('.') + 1)).c_str());
    else
        ImGui::TextDisabled("%s", Pretty(name.substr(name.find('.') + 1)).c_str());
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip)) {
        const char* hint = Hint(name);
        ImGui::SetTooltip("%s%s%s%s", hint ? hint : name.c_str(), said ? "" : "\nNot in the ship.ini: as with the TIE Fighter", said ? "\nRight-click: take it out of the ship.ini" : "", "");
    }
    bool remove = false;
    if (said && ImGui::BeginPopupContextItem("##key")) {
        remove = ImGui::MenuItem("Take it out");
        ImGui::EndPopup();
    }
    ImGui::SameLine(ImGui::GetContentRegionAvail().x * 0.42f);
    ImGui::SetNextItemWidth(-1);
    bool changed = false;
    switch (k.kind) {
    case EDKEY_WORD: {
        const std::string shown = name == "hangar.spot" && !said ? "a free one that it fits" : now;
        if (ImGui::BeginCombo("##v", shown.c_str())) {
            for (int i = 0; const char* w = edship_Word(key, i); i++) {
                std::string label = w;
                if (name == "hangar.spot")
                    for (const EdPlace& p : u.scene.places)
                        if (p.name && label == p.name) {
                            char room[48];
                            snprintf(room, sizeof room, "%s   (reach %.1f%s)", w, p.reach, p.free ? ", free" : "");
                            label = room;
                        }
                if (ImGui::Selectable(label.c_str(), now == w) && now != w) {
                    now = w;
                    changed = true;
                }
            }
            ImGui::EndCombo();
        }
        break;
    }
    case EDKEY_NUMBER:
    case EDKEY_WHOLE: {
        float v[4] = {0, 0, 0, 0};
        const char* p = now.c_str();
        for (int i = 0; i < 4; i++) {
            char* end;
            v[i] = strtof(p, &end);
            p = end;
            while (*p == ' ' || *p == ',' || *p == '\t')
                p++;
        }
        const int count = k.kind == EDKEY_WHOLE ? 1 : std::max(1, std::min(4, k.size));
        const float speed = k.kind == EDKEY_WHOLE ? 1 : std::max(0.002f, (k.hi - k.lo) * 0.001f);
        const char* format = k.kind == EDKEY_WHOLE ? "%.0f" : "%.3f";
        // height: 0 is the same as not said, and nothing below its range is allowed
        const bool height = name == "hangar.height";
        if (height && v[0] == 0) {
            if (ImGui::Button("by itself: set", ImVec2(-1, 0))) {
                char t[32];
                snprintf(t, sizeof t, "%.3g", (double)m.fit.y);
                now = t;
                changed = true;
            }
        } else if (ImGui::DragScalarN("##v", ImGuiDataType_Float, v, count, speed, &k.lo, &k.hi, format, ImGuiSliderFlags_AlwaysClamp)) {
            now.clear();
            for (int i = 0; i < count; i++) {
                char t[32];
                snprintf(t, sizeof t, k.kind == EDKEY_WHOLE ? "%s%.0f" : "%s%.4g", i ? " " : "", (double)v[i]);
                now += t;
            }
            changed = true;
        }
        break;
    }
    case EDKEY_TEXT:
    case EDKEY_ICON: {
        char t[128];
        snprintf(t, sizeof t, "%s", now.c_str());
        const size_t room = k.kind == EDKEY_TEXT ? std::min(sizeof t, (size_t)k.size) : sizeof t;
        if (ImGui::InputText("##v", t, room) && !strpbrk(t, ";\r\n")) {
            now = t;
            changed = true;
        }
        break;
    }
    }
    ImGui::PopID();
    if (remove || (changed && now.empty())) {
        modpack::IniRemove(m.text, name);
        return true;
    }
    if (changed)
        modpack::IniSet(m.text, name, now);
    return changed;
}

unsigned long long IconPicture(const hangar::Mod& m)
{
    if (!m.ship.hasIcon)
        return 0;
    std::string text = m.folder;
    for (int y = 0; y < ED_ICON_H; y++)
        text.append(m.ship.icon[y], ED_ICON_W);
    if (text != u.iconText) {
        u.iconText = text;
        std::vector<uint8_t> px;
        for (int y = 0; y < ED_ICON_H; y++)
            for (int x = 0; x < ED_ICON_W; x++) {
                const char c = m.ship.icon[y][x];
                const uint8_t g = (uint8_t)((c >= 'a' ? c - 'a' + 10 : c == '.' ? 0 : c - '0') * 17);
                px.insert(px.end(), {g, g, g, (uint8_t)(c == '.' ? 0 : 255)});
            }
        if (u.icon)
            edui_SetImage(u.icon, ED_ICON_W, ED_ICON_H, px.data());
        else
            u.icon = edui_NewImage(ED_ICON_W, ED_ICON_H, px.data());
    }
    return u.icon;
}

bool FileThere(const std::string& path)
{
    FILE* f = assets::Open(path, "rb");
    if (f)
        fclose(f);
    return f != nullptr;
}

// What is said about the mod's ship, to hear and to add to.
void Sounds(int mod)
{
    const std::string folder = "mods/" + u.scene.mods[(size_t)mod].folder + "/hangar";
    ImGui::TextUnformatted("Said about it");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The .wav files in %s, up to four, in the order of their names.\nThe game plays them on its key for the descriptions.", folder.c_str());
    ImGui::SameLine(ImGui::GetContentRegionAvail().x * 0.42f);
    if (ImGui::Button("Open the folder")) {
        if (assets::ShowFolder(folder))
            ed_SetStatus("put .wav files into %s, then Reload mods", folder.c_str());
        else
            ed_SetProblem("cannot open %s", folder.c_str());
    }
    for (const std::string& path : SoundsOf(u.ship)) {
        ImGui::PushID(path.c_str());
        ImGui::Indent();
        const bool now = u.said == path;
        if (ImGui::Button(now ? "Stop" : "Play", ImVec2(50 * S(), 0))) {
            Hush();
            if (!now)
                u.say = {path};
        }
        ImGui::SameLine();
        ImGui::TextUnformatted(path.c_str() + folder.size() + 1);
        ImGui::Unindent();
        ImGui::PopID();
    }
}

// A picture from above, under a name that is not taken; the ship.ini then names it.
void MakeIcon(int mod)
{
    hangar::Mod& m = u.scene.mods[(size_t)mod];
    const int s = u.scene.ShipOfMod(m.folder);
    if (s < 0)
        return;
    const hangar::Ship& sh = u.scene.ships[(size_t)s];
    std::string file = "icon.tga";
    for (int i = 2; FileThere("mods/" + m.folder + "/" + file); i++)
        file = "icon" + std::to_string(i) + ".tga";
    if (!modpack::WriteFile("mods/" + m.folder + "/" + file, modpack::IconFromModel(*sh.pkg, sh.pkg->models[(size_t)sh.model]))) {
        ed_SetProblem("cannot write mods/%s/%s", m.folder.c_str(), file.c_str());
        return;
    }
    modpack::IniSet(m.text, "icon.file", file);
    Changed(mod);
    ed_SetStatus("drew mods/%s/%s", m.folder.c_str(), file.c_str());
}

void Details()
{
    hangar::Scene& sc = u.scene;
    const EdPlace& p = sc.places[(size_t)u.place];
    const int mod = SelectedMod();
    if (u.ship < 0) {
        ImGui::TextColored(ImColor(kFreeCol), "%s", p.name);
        ImGui::Separator();
        ImGui::TextWrapped("A free spot. A ship goes here with");
        ImGui::Text("    [hangar]\n    spot = %s", p.name);
        ImGui::Text("Room for a reach of %.1f", p.reach);
        Note("The camera passes over it until a ship is there.");
        return;
    }
    const hangar::Ship sh = sc.ships[(size_t)u.ship];
    ImGui::TextUnformatted(sh.title.c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("%s", mod >= 0 ? ("mods/" + sc.mods[(size_t)mod].folder).c_str() : "the game's");
    ImGui::Separator();
    const std::vector<int> on = sc.ShipsOn(u.place);
    if (on.size() > 1) {
        const size_t at = (size_t)(std::find(on.begin(), on.end(), u.ship) - on.begin());
        ImGui::Text("Ship %d of %d at this spot", (int)at + 1, (int)on.size());
        ImGui::SameLine();
        if (ImGui::SmallButton("Next"))
            SelectShip(on[(at + 1) % on.size()]);
    }
    ImGui::TextDisabled("Spot %s, reach %.2f of %.1f, height %.2f, scale %.3f", p.name, sh.reach, p.reach, sh.rest.y, sh.scale);
    if (mod < 0) {
        Note("One of the game's own ships: it has no settings. A mod's ship can share its spot.");
        return;
    }
    {
        const hangar::Mod& m = sc.mods[(size_t)mod];
        if (m.off)
            Wrapped(kAmber, "Switched off on the mods page of the game's options.");
        if (m.ship.wrong[0])
            Wrapped(kRed, (std::string("The game leaves it out: ") + m.ship.wrong + ".").c_str());
        for (int i = 0; i < m.ship.problems; i++)
            Wrapped(kAmber, m.ship.problem[i]);
        if (m.ship.scale > 0 && m.fit.scale < m.ship.scale * 0.999f)
            Wrapped(kAmber, "It is too large for this spot and shown smaller.");
        if (m.hasScript) {
            if (ImGui::SmallButton("Reload script")) {
                ReloadScript(mod);
                return;
            }
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Read mods/%s/ship.lua again after you have changed it", m.folder.c_str());
            ImGui::SameLine();
            const bool works = edship_ScriptWorks(mod) != 0;
            if (works && u.noPart[mod].empty()) {
                ImGui::TextColored(kGreen, "ship.lua works");
            } else {
                ImGui::TextColored(works ? kAmber : kRed, works ? "ship.lua: a warning" : "ship.lua is off");
                ImGui::SameLine();
                if (ImGui::SmallButton("Console"))
                    console::Show(false);
            }
        }
        const bool dirty = m.text != m.saved;
        const std::string folder = m.folder;
        ImGui::BeginDisabled(!dirty);
        if (ImGui::Button("Save"))
            SaveMod(mod);
        ImGui::SameLine();
        if (ImGui::Button("Revert")) {
            sc.mods[(size_t)mod].text = m.saved;
            Changed(mod);
            ImGui::EndDisabled();
            return;
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Export package..."))
            ExportMod(folder);
        ImGui::SameLine();
        if (ImGui::Button("Files")) {
            Show(false);
            asset_ui::OpenPath("mods/" + folder);
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Show the mod in the Project window");
    }
    ImGui::BeginChild("##settings");
    std::string section;
    bool open = false;
    for (int k = 0; k < edship_NumKeys(); k++) {
        const std::string name = edship_Key(k).name, sec = name.substr(0, name.find('.'));
        if (sec != section) {
            section = sec;
            open = ImGui::CollapsingHeader(Pretty(sec).c_str(), sec == "ship" || sec == "hangar" || sec == "icon" ? ImGuiTreeNodeFlags_DefaultOpen : 0);
            if (open && sec == "hangar")
                Sounds(mod);
            if (open && sec == "icon") {
                if (const unsigned long long pic = IconPicture(sc.mods[(size_t)mod])) {
                    const ImVec2 a = ImGui::GetCursorScreenPos();
                    const ImVec2 size((float)ED_ICON_W * 1.5f * S(), (float)ED_ICON_H * 1.5f * S());
                    ImGui::GetWindowDrawList()->AddRectFilled(a, ImVec2(a.x + size.x, a.y + size.y), IM_COL32(20, 40, 90, 255));
                    ImGui::Image(ImTextureRef((ImTextureID)pic), size);
                } else {
                    Note("It has none, the game shows the TIE Fighter's.");
                }
                if (ImGui::Button("Draw one from the model")) {
                    MakeIcon(mod);
                    break;
                }
            }
        }
        if (open && Setting(mod, k)) {
            Changed(mod);
            break;                  // the ships are other ones now; the rest next frame
        }
    }
    ImGui::EndChild();
}

// ---- the dialogs ----

struct ExportState {
    bool open = false, done = false;
    modpack::Plan plan;
    std::string result, path;
} s_export;

struct NewState {
    bool open = false;
    std::string package, model;     // the package as assets has it
    std::string name;               // as a ship.ini has it
    char folder[33] = "", title[24] = "";
    int missions = 4;
    bool inMod = false;             // the model is in a mod's folder: that gets the ship.ini
    std::string wrong;
} s_new;

struct ImportState {
    bool open = false;
    std::vector<std::string> files;
    std::string chosen, result;
    char path[260] = "";
    modpack::Import in;
    bool replace = false;
} s_import;

const char* const kMissions[] = {"xwing", "ywing", "awing", "vwing", "tie", "naboo"};
const char* const kMissionNames[] = {"where the X-wing may go", "where the Y-wing may go", "where the A-wing may go", "where the V-wing may go",
                                     "where the TIE Interceptor may go", "where the Naboo Starfighter may go"};

const assets::Model* NewModel(const assets::Package** pkg)
{
    *pkg = assets::GetPackage(s_new.package);
    for (const assets::Model& m : (*pkg)->models)
        if (m.name == s_new.model)
            return &m;
    return nullptr;
}

std::string NewText()
{
    const assets::Package* pkg;
    const assets::Model* m = NewModel(&pkg);
    const float w = m ? m->hi[0] - m->lo[0] : 20, l = m ? m->hi[2] - m->lo[2] : 20;
    auto within = [](float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); };
    std::string t = "; What the settings mean and can be: docs/mods.md.\r\n";
    char v[64];
    auto set = [&](const char* key, const std::string& value) { modpack::IniSet(t, key, value); };
    set("ship.name", s_new.title);
    set("ship.package", s_new.name);
    set("ship.model", s_new.model);
    set("ship.missions", kMissions[s_new.missions]);
    set("flight.shields", "100");
    set("flight.turn", "1.45");
    set("flight.speed_min", "2.25");
    set("flight.speed_cruise", "3.0");
    set("flight.speed_max", "4.125");
    set("guns.laser", "green");
    set("guns.damage", "1.0");
    set("special.weapon", "none");
    set("special.ammo", "8");
    set("sound.engine", "tie");
    set("shadow.shape", "round");
    snprintf(v, sizeof v, "%.2f", within(w / 120, 0.01f, 3));
    set("shadow.width", v);
    snprintf(v, sizeof v, "%.2f", within(l / 120, 0.01f, 3));
    set("shadow.length", v);
    set("hangar.scale", "0.175");
    snprintf(v, sizeof v, "%.1f %.1f", within(w * 0.19f, 0.1f, 20), within(l * 0.19f, 0.1f, 20));
    set("hangar.shadow", v);
    set("icon.file", "icon.tga");
    return t;
}

void CheckNew()
{
    s_new.wrong = modpack::CheckFolderName(s_new.folder);
    if (!s_new.wrong.empty())
        return;
    for (const std::string& f : assets::ModFolders())
        if (!s_new.inMod && f == s_new.folder) {
            s_new.wrong = "there is a mod of this name already";
            return;
        }
    std::string text = NewText();
    modpack::IniRemove(text, "icon.file");          // it is not there yet
    std::vector<uint8_t> hob;
    const bool there = assets::ReadPath(s_new.package + "_HOB", hob);
    static EdShip ship;
    edship_Read(ED_SHIPS_MAX - 1, ("mods\\" + std::string(s_new.folder)).c_str(), text.c_str(), (uint32_t)text.size(), there ? hob.data() : nullptr,
                (uint32_t)hob.size(), &ship);
    s_new.wrong = ship.wrong;
}

std::string CreateNew()
{
    CheckNew();
    if (!s_new.wrong.empty())
        return s_new.wrong;
    const assets::Package* pkg;
    const assets::Model* m = NewModel(&pkg);
    const std::string root = std::string("mods/") + s_new.folder + "/", text = NewText();
    if (FileThere(root + "ship.ini"))
        return "there is a ship.ini already";
    if (m && !FileThere(root + "icon.tga") && !modpack::WriteFile(root + "icon.tga", modpack::IconFromModel(*pkg, *m)))
        return "cannot write into " + root;
    if (!modpack::WriteFile(root + "ship.ini", modpack::Bytes(text.begin(), text.end())))
        return "cannot write into " + root;
    Reload();
    return "";
}

void NewDialog()
{
    if (!s_new.open)
        return;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin("Make a ship of a model", &s_new.open, kDialog)) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 30);
        ImGui::Text("Model %s in %s", s_new.model.c_str(), s_new.name.c_str());
        Note(s_new.inMod ? "The mod has no ship.ini yet. One is made, with an icon drawn from the model."
                         : "This is one of the game's models. The mod is a ship.ini that names it, and an icon drawn from it: the model itself stays out, everyone has it.");
        bool changed = false;
        ImGui::BeginDisabled(s_new.inMod);
        changed |= ImGui::InputText("Mod folder", s_new.folder, sizeof s_new.folder);
        ImGui::EndDisabled();
        changed |= ImGui::InputText("Ship's name", s_new.title, sizeof s_new.title);
        changed |= ImGui::Combo("Missions", &s_new.missions, kMissionNames, 6);
        if (changed)
            CheckNew();
        if (!s_new.wrong.empty())
            Wrapped(kRed, (s_new.wrong + ".").c_str());
        ImGui::PopTextWrapPos();
        ImGui::BeginDisabled(!s_new.wrong.empty());
        if (ImGui::Button("Make it")) {
            const std::string wrong = CreateNew();
            if (wrong.empty()) {
                s_new.open = false;
                ExportMod(s_new.folder);
            } else {
                s_new.wrong = wrong;
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
            s_new.open = false;
    }
    ImGui::End();
}

void DoExport()
{
    s_export.result = modpack::WritePackage(s_export.plan, s_export.path);
    s_export.done = s_export.result.empty();
    if (s_export.done)
        ed_SetStatus("wrote %s", s_export.path.c_str());
}

void ExportDialog()
{
    if (!s_export.open)
        return;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin("Export mod package", &s_export.open, kDialog)) {
        modpack::Plan& p = s_export.plan;
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 34);
        ImGui::Text("mods/%s", p.folder.c_str());
        const int mod = ModIndex(p.folder);
        bool stop = false;
        if (mod >= 0) {
            const hangar::Mod& m = u.scene.mods[(size_t)mod];
            ImGui::SameLine();
            ImGui::TextDisabled("%s", m.ship.title);
            if (m.ship.wrong[0]) {
                Wrapped(kRed, (std::string("The game leaves this ship out: ") + m.ship.wrong + ".").c_str());
                stop = true;
            }
            for (int i = 0; i < m.ship.problems; i++)
                Wrapped(kAmber, m.ship.problem[i]);
            if (m.text != m.saved) {
                Wrapped(kAmber, "Its settings are changed and not saved, the package would have the old ones.");
                if (ImGui::SmallButton("Save them"))
                    SaveMod(mod);
            }
        }
        for (const std::string& w : p.wrong) {
            Wrapped(kRed, w.c_str());
            stop = true;
        }
        size_t total = 0;
        int count = 0;
        if (ImGui::BeginTable("##files", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH)) {
            ImGui::TableSetupColumn("File");
            ImGui::TableSetupColumn("Size", ImGuiTableColumnFlags_WidthFixed, 80 * S());
            ImGui::TableSetupColumn("", ImGuiTableColumnFlags_WidthFixed, 190 * S());
            for (size_t i = 0; i < p.items.size(); i++) {
                modpack::Item& it = p.items[i];
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::PushID((int)i);
                ImGui::BeginDisabled(it.origin == modpack::GAME);
                if (ImGui::Checkbox(it.name.c_str(), &it.take))
                    s_export.done = false;
                ImGui::EndDisabled();
                ImGui::PopID();
                ImGui::TableNextColumn();
                ImGui::Text("%.1f KB", it.size / 1024.0);
                ImGui::TableNextColumn();
                static const char* const origins[] = {"", "changes a file of the game", "the game's own: stays out", "from another mod"};
                ImGui::TextColored(it.origin == modpack::OWN ? kGreen : kAmber, "%s", origins[it.origin]);
                if (it.take) {
                    total += it.size;
                    count++;
                }
            }
            ImGui::EndTable();
        }
        for (const std::string& n : p.notes)
            Note(n.c_str());
        Note("Give away only what you made yourself, or may give away.");
        ImGui::Text("%d files, %.1f KB, into mods/_packages/%s.zip", count, total / 1024.0, p.folder.c_str());
        if (!s_export.result.empty())
            Wrapped(kRed, s_export.result.c_str());
        if (s_export.done)
            Wrapped(kGreen, ("Written to " + s_export.path + ". Who gets it unpacks it into their \"mods\" folder.").c_str());
        ImGui::PopTextWrapPos();
        ImGui::BeginDisabled(stop || count == 0);
        if (ImGui::Button("Export"))
            DoExport();
        ImGui::EndDisabled();
        if (mod >= 0 && !u.shown) {
            ImGui::SameLine();
            if (ImGui::Button("Show in the hangar"))
                OpenMod(p.folder);
        }
        ImGui::SameLine();
        if (ImGui::Button("Close"))
            s_export.open = false;
    }
    ImGui::End();
}

void ChoosePackage(const std::string& path)
{
    s_import.chosen = path;
    s_import.in = modpack::OpenPackage(path);
    s_import.replace = false;
    s_import.result.clear();
}

void ImportDialog()
{
    if (!s_import.open)
        return;
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    if (ImGui::Begin("Import mod package", &s_import.open, kDialog)) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 34);
        if (s_import.files.empty())
            Note("There is no .zip in \"mods\" or \"mods/_packages\". Put one there, or type where it is.");
        for (const std::string& f : s_import.files)
            if (ImGui::Selectable(f.c_str(), f == s_import.chosen))
                ChoosePackage(f);
        ImGui::InputTextWithHint("##path", "path of another .zip", s_import.path, sizeof s_import.path);
        ImGui::SameLine();
        if (ImGui::Button("Look into it")) {
            std::string p = s_import.path;
#ifdef _WIN32
            std::replace(p.begin(), p.end(), '\\', '/');
#endif
            ChoosePackage(p);
        }
        ImGui::SameLine();
        if (ImGui::Button("List again"))
            s_import.files = modpack::FindPackages();
        const modpack::Import& in = s_import.in;
        bool ready = !s_import.chosen.empty() && in.wrong.empty();
        if (!s_import.chosen.empty()) {
            ImGui::Separator();
            if (!in.wrong.empty()) {
                Wrapped(kRed, ("It cannot be used: " + in.wrong + ".").c_str());
            } else {
                ImGui::Text("Goes to mods/%s:", in.folder.c_str());
                for (size_t i = 0; i < in.files.size() && i < 14; i++)
                    ImGui::BulletText("%s  (%.1f KB)", in.files[i].name.c_str(), in.files[i].bytes.size() / 1024.0);
                if (in.files.size() > 14)
                    ImGui::BulletText("and %d more", (int)in.files.size() - 14);
                if (in.there) {
                    ImGui::Checkbox("There is a mod of this name. Write over its files", &s_import.replace);
                    ready &= s_import.replace;
                }
            }
        }
        if (!s_import.result.empty())
            Wrapped(kRed, s_import.result.c_str());
        ImGui::PopTextWrapPos();
        ImGui::BeginDisabled(!ready);
        if (ImGui::Button("Import")) {
            s_import.result = modpack::Install(in);
            if (s_import.result.empty()) {
                const std::string folder = in.folder;
                s_import.open = false;
                const int old = u.loaded ? ModIndex(folder) : -1;
                if (old >= 0)               // what was edited in it is gone with the file
                    u.scene.mods[(size_t)old].text = u.scene.mods[(size_t)old].saved;
                Reload();
                ed_SetStatus("imported mods/%s; the game uses it from its next start", folder.c_str());
                if (HasShip(folder))
                    OpenMod(folder);
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("Close"))
            s_import.open = false;
    }
    ImGui::End();
}

} // namespace

// ---- public ----

bool Shown() { return u.shown; }

void Show(bool show)
{
    if (show)
        LoadScene();
    else {
        Play(false);
        Hush();
    }
    u.shown = show;
}

bool Dirty()
{
    for (const hangar::Mod& m : u.scene.mods)
        if (m.text != m.saved)
            return true;
    return false;
}

bool SaveAll()
{
    bool ok = true;
    for (size_t i = 0; i < u.scene.mods.size(); i++)
        if (u.scene.mods[i].text != u.scene.mods[i].saved)
            ok &= SaveMod((int)i);
    return ok;
}

bool HasShip(const std::string& folder)
{
    for (const assets::File& f : assets::Files())
        if (f.group == "mods" && f.path.size() == folder.size() + 14 && f.path.compare(5, folder.size(), folder) == 0) {
            std::string end = f.path.substr(folder.size() + 5);
            for (char& c : end)
                c = (char)tolower((unsigned char)c);
            if (end == "/ship.ini")
                return true;
        }
    return false;
}

void OpenMod(const std::string& folder)
{
    Show(true);
    Play(false);
    asset_ui::ShowAnimation(false);
    const int s = u.scene.ShipOfMod(folder);
    if (s >= 0)
        SelectShip(s);
}

void ExportMod(const std::string& folder)
{
    LoadScene();
    s_export = ExportState();
    s_export.open = true;
    s_export.plan = modpack::MakePlan(folder);
}

void ExportModel(const std::string& package, const std::string& model)
{
    LoadScene();
    s_new = NewState();
    s_new.package = package;
    s_new.model = model;
    s_new.name = package;
    std::string folder = model;
    if (package.compare(0, 5, "mods/") == 0) {
        const size_t a = package.find('/', 5), b = a == std::string::npos ? a : package.find('/', a + 1);
        folder = package.substr(5, a - 5);
        if (HasShip(folder)) {
            ExportMod(folder);
            return;
        }
        s_new.inMod = true;
        s_new.name = b == std::string::npos ? "" : package.substr(b + 1);
    }
    snprintf(s_new.folder, sizeof s_new.folder, "%s", folder.c_str());
    std::string title = model;
    for (char& c : title)
        c = c == '_' ? ' ' : (char)toupper((unsigned char)c);
    snprintf(s_new.title, sizeof s_new.title, "%s", title.c_str());
    s_new.open = true;
    CheckNew();
}

void ImportPackage()
{
    LoadScene();
    s_import = ImportState();
    s_import.open = true;
    s_import.files = modpack::FindPackages();
}

void Dialogs()
{
    NewDialog();
    ExportDialog();
    ImportDialog();
}

void Window()
{
    LoadScene();
    Say();
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, vp->WorkSize.y - ImGui::GetFrameHeight() - console::PanelHeight()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImVec4 bg = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
    bg.w = 1;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, bg);
    // The renderer's picture lies under the windows: the ground is drawn round it, behind this window (the first frame has it whole)
    const ImVec2 w0 = vp->WorkPos, w1(w0.x + vp->WorkSize.x, w0.y + vp->WorkSize.y);
    ImDrawList* ground = ImGui::GetBackgroundDrawList(vp);
    const ImU32 col = ImGui::GetColorU32(bg);
    const ImVec2 h0(std::max(w0.x, floorf(u.hole[0].x)), std::max(w0.y, floorf(u.hole[0].y))), h1(std::min(w1.x, u.hole[1].x), std::min(w1.y, u.hole[1].y));
    if (u.gpu && h1.x > h0.x && h1.y > h0.y) {
        ground->AddRectFilled(w0, ImVec2(w1.x, h0.y), col);
        ground->AddRectFilled(ImVec2(w0.x, h1.y), w1, col);
        ground->AddRectFilled(ImVec2(w0.x, h0.y), ImVec2(h0.x, h1.y), col);
        ground->AddRectFilled(ImVec2(h1.x, h0.y), ImVec2(w1.x, h1.y), col);
    } else {
        ground->AddRectFilled(w0, w1, col);
    }
    ImGui::Begin("Hangar###hangar", nullptr, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove |
                                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    if (!u.scene.error.empty()) {
        Wrapped(kRed, u.scene.error.c_str());
        ImGui::End();
        return;
    }
    const bool keys = !ImGui::GetIO().WantTextInput && !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    if (keys && ImGui::IsKeyPressed(ImGuiKey_F5, false))
        Play(!u.play);
    const char* label = u.play ? "Stop (F5)" : "Play (F5)";     // where the Editor has it
    const float playW = ImGui::CalcTextSize("Play (F5)").x + ImGui::GetStyle().FramePadding.x * 4;
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - playW) * 0.5f);
    if (ImGui::Button(label, ImVec2(playW, 0)))
        Play(!u.play);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Go round the hangar with the game's keys and let a ship take off");
    if (u.play) {
        if (keys) {
            static const struct { ImGuiKey key; PlayKey is; } k[] = {{ImGuiKey_LeftArrow, PLAY_LEFT}, {ImGuiKey_RightArrow, PLAY_RIGHT},
                {ImGuiKey_UpArrow, PLAY_UP}, {ImGuiKey_DownArrow, PLAY_DOWN}, {ImGuiKey_Enter, PLAY_SELECT}, {ImGuiKey_KeypadEnter, PLAY_SELECT},
                {ImGuiKey_Space, PLAY_SPEAK}, {ImGuiKey_Escape, PLAY_CANCEL}};
            for (const auto& one : k)
                if (u.play && ImGui::IsKeyPressed(one.key, false))
                    PlayPressed(one.is);
        }
        View(ImVec2(std::max(100.0f, ImGui::GetContentRegionAvail().x), std::max(60.0f, ImGui::GetContentRegionAvail().y)));
        ImGui::End();
        return;
    }
    // the bar
    if (ImGui::RadioButton("Game's camera", !u.freeCam))
        u.freeCam = false;
    ImGui::SameLine();
    if (ImGui::RadioButton("Free camera", u.freeCam) && !u.freeCam) {
        SetFree(u.dir.cam.eye, u.dir.cam.target);
        u.freeCam = true;
    }
    ImGui::SameLine();
    if (ImGui::Button("From above")) {
        u.freeCam = true;
        SetFree({0, -38, -14}, {0, 29, -2});
    }
    ImGui::SameLine(0, 20 * S());
    if (ImGui::Button("<"))
        NextShip(1);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The next ship on the camera's way round");
    ImGui::SameLine();
    if (ImGui::Button(">"))
        NextShip(-1);
    ImGui::SameLine();
    ImGui::BeginDisabled(u.ship < 0);
    if (ImGui::Button(u.playing ? "Stop" : "Take off")) {
        if (u.playing) {
            u.playing = false;
            u.dir.Start(u.scene, u.place);
        } else {
            TakeOff();
        }
    }
    ImGui::EndDisabled();
    ImGui::SameLine(0, 20 * S());
    ImGui::Checkbox("Camera", &u.camWay);
    ImGui::SameLine();
    ImGui::Checkbox("Ways out", &u.waysOut);
    ImGui::SameLine();
    ImGui::Checkbox("Spots", &u.spots);
    ImGui::SameLine();
    ImGui::Checkbox("Names", &u.names);
    ImGui::SameLine();
    ImGui::Checkbox("Take-off cameras", &u.stands);
    ImGui::SameLine();
    ImGui::Checkbox("People", &u.live);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The pilots and droids move");
    ImGui::SameLine(0, 20 * S());
    ImGui::SetNextItemWidth(170 * S());
    if (ImGui::BeginCombo("##level", ed_LevelName(u.scene.level))) {
        for (int l = 0; l < 19; l++)
            if (ImGui::Selectable(ed_LevelName(l), l == u.scene.level))
                u.scene.SetLevel(l);
        ImGui::EndCombo();
    }
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The mission: the planet outside, and to which side the ships leave");
    ImGui::SameLine();
    if (ImGui::Button("Reload mods"))
        Reload();
    ImGui::SameLine();
    if (ImGui::Button("Import package..."))
        ImportPackage();

    const float left = 210 * S(), right = 350 * S(), gap = ImGui::GetStyle().ItemSpacing.x;
    ImGui::BeginChild("##list", ImVec2(left, 0));
    List();
    ImGui::EndChild();
    ImGui::SameLine();
    View(ImVec2(std::max(100.0f, ImGui::GetContentRegionAvail().x - right - gap), std::max(60.0f, ImGui::GetContentRegionAvail().y)));
    ImGui::SameLine();
    ImGui::BeginChild("##details", ImVec2(0, 0));
    Details();
    ImGui::EndChild();
    if (keys) {                 // unless a text is typed or a dialog is open
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, false))
            NextShip(1);
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, false))
            NextShip(-1);
        if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S, false) && SelectedMod() >= 0)
            SaveMod(SelectedMod());
    }
    ImGui::End();
}

bool Test(const std::string& what)
{
    const size_t sp = what.find(' ');
    const std::string verb = what.substr(0, sp), arg = sp == std::string::npos ? "" : what.substr(sp + 1);
    LoadScene();
    if (verb == "place") {
        for (int p = 1; p < (int)u.scene.places.size(); p++)
            if (arg == u.scene.places[(size_t)p].name) {
                SelectPlace(p);
                u.dir.Start(u.scene, p);
                return true;
            }
        return false;
    }
    if (verb == "mod") {
        OpenMod(arg);
        u.dir.Start(u.scene, u.place);
        return SelectedMod() >= 0 && u.scene.mods[(size_t)SelectedMod()].folder == arg;
    }
    if (verb == "set") {
        const int mod = SelectedMod();
        if (mod < 0)
            return false;
        const size_t b = arg.find(' ');
        modpack::IniSet(u.scene.mods[(size_t)mod].text, arg.substr(0, b), arg.substr(b + 1));
        Changed(mod);
        u.dir.Start(u.scene, u.place);
        return true;
    }
    if (verb == "icon")
        return SelectedMod() >= 0 && (MakeIcon(SelectedMod()), true);
    if (verb == "save")
        return SelectedMod() >= 0 && SaveMod(SelectedMod());
    if (verb == "fly") {
        if (u.ship < 0)
            return false;
        u.dir.TakeOff(u.scene, u.ship);
        return u.playing = true;
    }
    if (verb == "script") {     // the button "Reload script"
        const int mod = u.ship < 0 ? -1 : u.scene.ships[(size_t)u.ship].mod;
        if (mod < 0)
            return false;
        ReloadScript(mod);
        return true;
    }
    if (verb == "play") {       // "play", then "play left" and so on; "play stop"
        static const char* const names[] = {"left", "right", "up", "down", "select", "cancel", "speak"};
        if (arg.empty() || arg == "stop") {
            Play(arg.empty());
            return u.play == arg.empty();
        }
        for (int i = 0; i < 7 && u.play; i++)
            if (arg == names[i])
                return PlayPressed((PlayKey)i), true;
        return false;
    }
    if (verb == "free" || verb == "game") {
        u.freeCam = verb == "free";
        SetFree({0, -38, -14}, {0, 29, -2});
        return true;
    }
    if (verb == "export") {
        if (arg == "go")
            return s_export.open && (DoExport(), s_export.done);
        if (SelectedMod() < 0)
            return false;
        ExportMod(u.scene.mods[(size_t)SelectedMod()].folder);
        return s_export.plan.wrong.empty();
    }
    if (verb == "new") {
        const size_t b = arg.find(' ');
        if (arg == "go") {
            const std::string wrong = CreateNew();
            s_new.open = false;
            return wrong.empty();
        }
        ExportModel(arg.substr(0, b), arg.substr(b + 1));
        return !s_new.open || s_new.wrong.empty();
    }
    if (verb == "import") {
        ImportPackage();
        if (!arg.empty())
            ChoosePackage(arg);
        return arg.empty() || s_import.in.wrong.empty();
    }
    if (verb == "close")
        s_export.open = s_new.open = s_import.open = false;
    return true;
}

} // namespace hangar_ui
