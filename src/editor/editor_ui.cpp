// RE_EDITOR: the editor's windows (Dear ImGui), laid out like Unity's: menu and tool bar at the top, the hierarchy of the
// level's records on the left, the inspector on the right, the game's picture in the middle (the scene, with markers,
// picking and a gizmo) and a status bar. Runs on the game thread, between edui_BeginFrame and edui_EndFrame.
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#include <dear-imgui/imgui.h>
#include <dear-imgui/imgui_internal.h>

#include "editor/console.h"
#include "editor/editor.h"
extern "C" void re_Log(const char* fmt, ...);   // re/hook.h (C)
#include "editor/level_dat.h"
#include "editor/editor_terrain.h"
#include "editor/asset_ui.h"
#include "editor/hangar_ui.h"
#include "editor/edui.h"
#include <memory>

namespace {

const int kKinds[] = {0, 2, 3, 6, 7};
const ImU32 kKindColor[8] = {IM_COL32(90, 200, 255, 255), 0, IM_COL32(255, 220, 90, 255), IM_COL32(180, 140, 255, 255),
                             0, 0, IM_COL32(120, 255, 140, 255), IM_COL32(255, 140, 90, 255)};

// A step back: the level's records, and the terrain (shared by the steps between which it did not change).
struct UndoEntry {
    std::vector<uint8_t> doc;
    std::shared_ptr<std::vector<uint8_t>> terrain;
};

// the terrain tool (s_ui.gizmo == GIZMO_TERRAIN)
enum { GIZMO_TERRAIN = 3 };
struct TerrainTool {
    int mode = 0;                     // 0 raise/lower, 1 smooth, 2 flatten, 3 paint
    float radius = 4.0f;
    float strength = 2.0f;
    float target = 0.0f;              // flatten: world y
    int code = 0;                     // paint: tile code
    bool stroking = false;
    bool full = false;                // the map ran out of records
} s_ter;

struct Ui {
    bool layoutDone = false;
    bool showKind[8] = {true, false, true, true, false, false, true, true};
    bool showLabels = false;
    bool showDemo = false;
    bool showGizmos = true;           // the scene toolbar's Gizmos: markers, paths, areas, zones, labels, the handles
    int gizmo = 0;                    // 0 move, 1 rotate, 2 scale, -1 the hand (the left button pans)
    bool localSpace = false;          // the handles along the object's axes (Local) or the world's (Global)
    float scene[4] = {0, 0, 0, 0};    // the scene's rectangle under its toolbar
    bool snapGround = false;
    char filter[64] = "";
    int pendingLevel = -1;            // waits for the "unsaved changes" answer
    bool pendingQuit = false;
    std::vector<struct UndoEntry> undo, redo;
    bool gizmoWasUsing = false;
    bool gizmoDrawn = false;          // a handle was drawn this frame: ImGuizmo::IsOver is about it (else it is stale)
} s_ui;

EdState* Ed() { return ed_State(); }

// sizes in pixels at 100 % are multiplied by the desktop's scale
float S() { return edui_Scale(); }

// ---- undo: the whole file before each change (a level's actors are some 100 KB) ----

std::vector<uint8_t> Snapshot()
{
    uint32_t n;
    uint8_t* p = LevelDat_Write(&Ed()->doc, &n);
    std::vector<uint8_t> v(p, p + n);
    free(p);
    return v;
}

// The terrain as it is now, copied only when it changed since the last copy.
std::shared_ptr<std::vector<uint8_t>> s_terSnap;
bool s_terSnapStale = true;
int snapLevel = -1;
unsigned snapVersion = 0;   // ter_Version when s_terSnap was taken

// s_terSnap is the terrain as it is now (an undo has just put it there)
void TerrainSnapshotTaken()
{
    snapLevel = Ed()->docLevel;
    snapVersion = ter_Version();
}
std::shared_ptr<std::vector<uint8_t>> TerrainSnapshot()
{
    if (!ter_Loaded())
        return nullptr;
    if (s_terSnapStale || !s_terSnap || s_terSnap->size() != ter_StateSize() || snapLevel != Ed()->docLevel ||
        snapVersion != ter_Version()) {
        snapLevel = Ed()->docLevel;
        snapVersion = ter_Version();
        s_terSnap = std::make_shared<std::vector<uint8_t>>(ter_StateSize());
        ter_SaveState(s_terSnap->data());
        s_terSnapStale = false;
    }
    return s_terSnap;
}

void PushUndo()
{
    if (Ed()->docLevel < 0)
        return;
    s_ui.undo.push_back({Snapshot(), TerrainSnapshot()});
    if (s_ui.undo.size() > 100)
        s_ui.undo.erase(s_ui.undo.begin());
    s_ui.redo.clear();
    Ed()->dirty = 1;
}

void Restore(std::vector<UndoEntry>& from, std::vector<UndoEntry>& to)
{
    if (from.empty())
        return;
    to.push_back({Snapshot(), TerrainSnapshot()});
    UndoEntry e = from.back();
    from.pop_back();
    LevelDat_Free(&Ed()->doc);
    LevelDat_Parse(&Ed()->doc, e.doc.data(), (uint32_t)e.doc.size());
    if (e.terrain && e.terrain != s_terSnap && e.terrain->size() == ter_StateSize()) {
        ter_LoadState(e.terrain->data());
        s_terSnap = e.terrain;
        s_terSnapStale = false;
        TerrainSnapshotTaken();
    }
    if (Ed()->selIndex >= Ed()->doc.count[Ed()->selKind])
        Ed()->selIndex = -1;
    Ed()->dirty = 1;
    ed_ActorsChanged();
}

// ---- records ----

LevelDatRec* Rec(int kind, int index)
{
    LevelDat* d = &Ed()->doc;
    return index >= 0 && index < d->count[kind] ? &d->recs[kind][index] : nullptr;
}

LevelDatRec* Selected() { return Rec(Ed()->selKind, Ed()->selIndex); }

void Pos(const LevelDatRec* r, float p[3])
{
    p[0] = LevelDat_F32(r, 0x10);
    p[1] = LevelDat_F32(r, 0x14);
    p[2] = LevelDat_F32(r, 0x18);
}

bool NameTaken(const char* name)
{
    for (int k : kKinds)
        for (int i = 0; i < Ed()->doc.count[k]; i++) {
            const char* n = LevelDat_Name(&Ed()->doc.recs[k][i]);
            if (n && strcmp(n, name) == 0)
                return true;
        }
    return false;
}

std::string UniqueName(const char* base)
{
    std::string b = base ? base : "object";
    size_t cut = b.find_last_not_of("0123456789");
    if (cut != std::string::npos && cut + 1 < b.size() && b[cut] == '_')
        b = b.substr(0, cut);
    for (int n = 1;; n++) {
        char buf[96];
        snprintf(buf, sizeof buf, "%s_%02d", b.c_str(), n);
        if (!NameTaken(buf))
            return buf;
    }
}

const char* Label(int kind, int i, char* buf, size_t size)
{
    const LevelDatRec* r = Rec(kind, i);
    const char* name = LevelDat_Name(r);
    snprintf(buf, size, "%s  [%s]", name ? name : "(unnamed)", ed_TypeName(kind, LevelDat_Type(r)));
    return buf;
}

void Select(int kind, int index)
{
    Ed()->selKind = kind;
    Ed()->selIndex = index;
    asset_ui::ClearSelection();         // the Inspector shows the record, not an asset
}

// a copy of rec placed at pos, selected
void AddCopy(int kind, const LevelDatRec* src, const float pos[3])
{
    PushUndo();
    LevelDatRec* r = LevelDat_Insert(&Ed()->doc, kind, -1, src);
    const char* name = LevelDat_Name(src);
    if (name)
        LevelDat_SetString(r, 0x0c, UniqueName(name).c_str());
    LevelDat_SetF32(r, 0x10, pos[0]);
    LevelDat_SetF32(r, 0x14, pos[1]);
    LevelDat_SetF32(r, 0x18, pos[2]);
    Select(kind, Ed()->doc.count[kind] - 1);
    ed_ActorsChanged();
}

void Delete(int kind, int index)
{
    if (!Rec(kind, index))
        return;
    PushUndo();
    LevelDat_Remove(&Ed()->doc, kind, index);
    Ed()->selIndex = -1;
    ed_ActorsChanged();
}

// where a new object goes: the ground in the middle of the picture, or ahead of the camera
void DropPoint(float out[3])
{
    float x, y, w, h, o[3], d[3];
    ed_PictureRect(&x, &y, &w, &h);
    if (ed_ScreenRay(x + w / 2, y + h / 2, o, d) && ed_RayTerrain(o, d, 300.0f, out))
        return;
    float r[3], u[3], f[3];
    ed_CameraBasis(r, u, f);
    for (int i = 0; i < 3; i++)
        out[i] = Ed()->cam.pos[i] + f[i] * 10.0f;
}

// ---- matrices: the game's R = Rz * Ry * Rx (row-major 3x3, degrees) and ImGuizmo's column-major 4x4 ----

const float kDeg = 3.14159265f / 180.0f;

void Compose(const LevelDatRec* r, float m[16])
{
    const float a = LevelDat_F32(r, 0x1c) * kDeg, b = LevelDat_F32(r, 0x20) * kDeg, c = LevelDat_F32(r, 0x24) * kDeg;
    const float ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b), cc = cosf(c), sc = sinf(c);
    float R[9] = {cc * cb, cc * sb * sa - sc * ca, cc * sb * ca + sc * sa,
                  sc * cb, sc * sb * sa + cc * ca, sc * sb * ca - cc * sa,
                  -sb,     cb * sa,                 cb * ca};
    float s[3] = {1, 1, 1};
    if (r->kind == 0) {
        s[0] = LevelDat_F32(r, 0x28);
        s[1] = LevelDat_F32(r, 0x2c);
        s[2] = LevelDat_F32(r, 0x30);
        if (s[0] == 0 && s[1] == 0 && s[2] == 0)
            s[0] = s[1] = s[2] = 1;
    }
    for (int row = 0; row < 3; row++)
        for (int col = 0; col < 3; col++)
            m[col * 4 + row] = R[row * 3 + col] * s[col];
    m[3] = m[7] = m[11] = 0;
    m[12] = LevelDat_F32(r, 0x10);
    m[13] = LevelDat_F32(r, 0x14);
    m[14] = LevelDat_F32(r, 0x18);
    m[15] = 1;
}

void Decompose(const float m[16], LevelDatRec* r, bool rot, bool scale)
{
    LevelDat_SetF32(r, 0x10, m[12]);
    LevelDat_SetF32(r, 0x14, m[13]);
    LevelDat_SetF32(r, 0x18, m[14]);
    if (r->kind != 0)
        return;
    float s[3], R[9];
    for (int col = 0; col < 3; col++) {
        s[col] = sqrtf(m[col * 4] * m[col * 4] + m[col * 4 + 1] * m[col * 4 + 1] + m[col * 4 + 2] * m[col * 4 + 2]);
        for (int row = 0; row < 3; row++)
            R[row * 3 + col] = s[col] > 0 ? m[col * 4 + row] / s[col] : 0;
    }
    if (rot) {
        const float sb = -R[6] < -1 ? -1 : (-R[6] > 1 ? 1 : -R[6]);
        LevelDat_SetF32(r, 0x1c, atan2f(R[7], R[8]) / kDeg);
        LevelDat_SetF32(r, 0x20, asinf(sb) / kDeg);
        LevelDat_SetF32(r, 0x24, atan2f(R[3], R[0]) / kDeg);
    }
    if (scale) {
        LevelDat_SetF32(r, 0x28, s[0]);
        LevelDat_SetF32(r, 0x2c, s[1]);
        LevelDat_SetF32(r, 0x30, s[2]);
    }
}

// world to window pixels; false behind the camera
// The camera of this frame (ProjectBegin): Project runs for every point of every marker and path.
struct ProjectCache { float view[16], proj[16], x, y, w, h; int frame = -1; } s_proj;

bool Project(const float p[3], ImVec2* out)
{
    if (s_proj.frame != ImGui::GetFrameCount()) {
        s_proj.frame = ImGui::GetFrameCount();
        ed_ViewMatrices(s_proj.view, s_proj.proj);
        ed_PictureRect(&s_proj.x, &s_proj.y, &s_proj.w, &s_proj.h);
    }
    const float* view = s_proj.view;
    const float* proj = s_proj.proj;
    float v[4] = {0, 0, 0, 0};
    for (int row = 0; row < 4; row++)
        v[row] = view[row] * p[0] + view[4 + row] * p[1] + view[8 + row] * p[2] + view[12 + row];
    if (v[2] < 0.1f)
        return false;
    const float cx = proj[0] * v[0] / v[2], cy = proj[5] * v[1] / v[2];
    out->x = s_proj.x + (cx * 0.5f + 0.5f) * s_proj.w;
    out->y = s_proj.y + (0.5f - cy * 0.5f) * s_proj.h;
    return true;
}

float RaySphere(const float o[3], const float d[3], const float c[3], float radius)
{
    float oc[3] = {c[0] - o[0], c[1] - o[1], c[2] - o[2]};
    const float t = oc[0] * d[0] + oc[1] * d[1] + oc[2] * d[2];
    if (t < 0)
        return -1;
    float d2 = 0;
    for (int i = 0; i < 3; i++) {
        const float q = oc[i] - d[i] * t;
        d2 += q * q;
    }
    return d2 <= radius * radius ? t : -1;
}

// A path's spline as the AI follows it (ai_movement.c): +0x1c keys, +0x20 the keys (relative to the path's position) and
// after them keys - 2 times from 0 to 1, evaluated by the game's hal_SplineEval.
extern "C" void __fastcall hal_SplineEval(void* keys, float* out, float t);   // hal/hal_misc.c

void DrawPath(ImDrawList* dl, const LevelDatRec* r, const float origin[3], bool sel)
{
    const int n = (int)LevelDat_U32(r, 0x1c);
    const float* keys = (const float*)LevelDat_String(r, 0x20);
    if (keys == nullptr || n < 4 || n > 4096)
        return;
    const float* times = keys + n * 3;
    if (times[0] != 0.0f || times[n - 3] != 1.0f)
        return;                                         // not a spline the game could follow
    struct { int32_t n; const float* keys; const float* times; } hdr = {n, keys, times};
    const ImU32 col = sel ? IM_COL32(255, 255, 0, 230) : IM_COL32(180, 140, 255, 170);
    const int steps = 16 * (n - 3);
    ImVec2 prev;
    bool havePrev = false;
    for (int a = 0; a <= steps; a++) {
        float q[3];
        hal_SplineEval(&hdr, q, a < steps ? (float)a / steps : 0.99999f);
        for (int c = 0; c < 3; c++)
            q[c] += origin[c];
        ImVec2 sq;
        const bool ok = Project(q, &sq);
        if (ok && havePrev)
            dl->AddLine(prev, sq, col, sel ? 2.5f : 1.5f);
        prev = sq;
        havePrev = ok;
    }
    if (sel)                                            // the keys of the selected path
        for (int a = 0; a < n; a++) {
            const float q[3] = {origin[0] + keys[a * 3], origin[1] + keys[a * 3 + 1], origin[2] + keys[a * 3 + 2]};
            ImVec2 sq;
            if (Project(q, &sq))
                dl->AddCircleFilled(sq, 3.0f * S(), IM_COL32(255, 255, 255, 220));
        }
}

float PickRadius(int kind, int i)
{
    float radius;
    if (ed_ActorRadius(kind, i, &radius) && radius > 0)
        return radius;
    if (kind == 7) {
        const float zr = LevelDat_F32(Rec(kind, i), 0x1c);
        if (zr > 0 && zr < 4)
            return zr;
    }
    return 1.0f;
}

// A ray against a model's box (ed_ActorBounds): into the model's space (m: R with its scale, then the place), slab test.
// Returns t along d (world units of d), or -1.
float RayModelBox(const float o[3], const float d[3], const float m[12], const float lo[3], const float hi[3])
{
    const float a = m[0], b = m[1], c = m[2], e = m[3], f = m[4], g = m[5], h = m[6], i = m[7], j = m[8];
    const float det = a * (f * j - g * i) - b * (e * j - g * h) + c * (e * i - f * h);
    if (fabsf(det) < 1e-12f)
        return -1;
    const float inv[9] = {(f * j - g * i) / det, (c * i - b * j) / det, (b * g - c * f) / det,
                          (g * h - e * j) / det, (a * j - c * h) / det, (c * e - a * g) / det,
                          (e * i - f * h) / det, (b * h - a * i) / det, (a * f - b * e) / det};
    const float rel[3] = {o[0] - m[9], o[1] - m[10], o[2] - m[11]};
    float lo3[3], ld[3];
    for (int k = 0; k < 3; k++) {
        lo3[k] = inv[k * 3] * rel[0] + inv[k * 3 + 1] * rel[1] + inv[k * 3 + 2] * rel[2];
        ld[k] = inv[k * 3] * d[0] + inv[k * 3 + 1] * d[1] + inv[k * 3 + 2] * d[2];
    }
    float t0 = 0.0f, t1 = 1e30f;
    for (int k = 0; k < 3; k++) {
        if (fabsf(ld[k]) < 1e-12f) {
            if (lo3[k] < lo[k] || lo3[k] > hi[k])
                return -1;
            continue;
        }
        float ta = (lo[k] - lo3[k]) / ld[k], tb = (hi[k] - lo3[k]) / ld[k];
        if (ta > tb)
            std::swap(ta, tb);
        t0 = ta > t0 ? ta : t0;
        t1 = tb < t1 ? tb : t1;
        if (t0 > t1)
            return -1;
    }
    return t0;
}

// Everything under the screen point, nearest first: a model by its box (its sphere if it has no shapes), the rest by its
// marker. Clicked again at the same place, the next one along the ray is taken, as Unity cycles through what overlaps.
void Pick(float sx, float sy)
{
    float o[3], d[3];
    if (!ed_ScreenRay(sx, sy, o, d))
        return;
    struct Hit { float t; int kind, index; };
    std::vector<Hit> hits;
    for (int k : kKinds) {
        if (!s_ui.showKind[k])
            continue;
        for (int i = 0; i < Ed()->doc.count[k]; i++) {
            float m[12], lo[3], hi[3], t;
            if (ed_ActorBounds(k, i, m, lo, hi))
                t = RayModelBox(o, d, m, lo, hi);
            else {
                float p[3];
                Pos(Rec(k, i), p);
                t = RaySphere(o, d, p, PickRadius(k, i));
            }
            if (t >= 0)
                hits.push_back({t, k, i});
        }
    }
    re_Log("editor: pick at %.0f,%.0f ray (%.1f %.1f %.1f) dir (%.2f %.2f %.2f): %d hits\n", sx, sy, o[0], o[1], o[2],
           d[0], d[1], d[2], (int)hits.size());
    {   // the 3 models whose centres pass nearest to the ray, and what their boxes say
        struct Near { float miss; int i; };
        std::vector<Near> nears;
        for (int i = 0; i < Ed()->doc.count[0]; i++) {
            float p[3];
            Pos(Rec(0, i), p);
            const float oc[3] = {p[0] - o[0], p[1] - o[1], p[2] - o[2]};
            const float t = oc[0] * d[0] + oc[1] * d[1] + oc[2] * d[2];
            float m2 = 0;
            for (int k = 0; k < 3; k++)
                m2 += (oc[k] - d[k] * t) * (oc[k] - d[k] * t);
            if (t > 0)
                nears.push_back({sqrtf(m2), i});
        }
        std::sort(nears.begin(), nears.end(), [](const Near& a, const Near& b) { return a.miss < b.miss; });
        for (size_t n = 0; n < nears.size() && n < 3; n++) {
            float m[12], lo[3], hi[3], radius = 0;
            const int i = nears[n].i;
            const int box = ed_ActorBounds(0, i, m, lo, hi);
            ed_ActorRadius(0, i, &radius);
            re_Log("editor:   %s misses by %.2f, sphere %.2f, box %d [%.2f %.2f %.2f .. %.2f %.2f %.2f] scale %.2f -> %.2f\n",
                   LevelDat_Name(Rec(0, i)) ? LevelDat_Name(Rec(0, i)) : "?", nears[n].miss, radius, box,
                   box ? lo[0] : 0, box ? lo[1] : 0, box ? lo[2] : 0, box ? hi[0] : 0, box ? hi[1] : 0, box ? hi[2] : 0,
                   box ? m[0] : 0, box ? RayModelBox(o, d, m, lo, hi) : -2.0f);
        }
    }
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.t < b.t; });
    static ImVec2 lastAt(-1e9f, -1e9f);
    const bool again = fabsf(sx - lastAt.x) < 4 && fabsf(sy - lastAt.y) < 4;
    lastAt = ImVec2(sx, sy);
    if (hits.empty()) {
        Select(0, -1);
        return;
    }
    size_t next = 0;
    if (again)
        for (size_t h = 0; h < hits.size(); h++)
            if (hits[h].kind == Ed()->selKind && hits[h].index == Ed()->selIndex) {
                next = (h + 1) % hits.size();
                break;
            }
    Select(hits[next].kind, hits[next].index);
}

// The selected model's box, as the scene shows what is selected.
void DrawSelectedBox()
{
    float m[12], lo[3], hi[3];
    if (!ed_ActorBounds(Ed()->selKind, Ed()->selIndex, m, lo, hi))
        return;
    ImVec2 s[8];
    bool ok[8];
    for (int c = 0; c < 8; c++) {
        const float l[3] = {(c & 1) ? hi[0] : lo[0], (c & 2) ? hi[1] : lo[1], (c & 4) ? hi[2] : lo[2]};
        float w[3];
        for (int k = 0; k < 3; k++)
            w[k] = m[k * 3] * l[0] + m[k * 3 + 1] * l[1] + m[k * 3 + 2] * l[2] + m[9 + k];
        ok[c] = Project(w, &s[c]);
    }
    float px, py, pw, ph;
    ed_PictureRect(&px, &py, &pw, &ph);
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->PushClipRect(ImVec2(px, py), ImVec2(px + pw, py + ph), true);
    for (int a = 0; a < 8; a++)
        for (int bit = 1; bit < 8; bit <<= 1) {
            const int b = a | bit;
            if (b != a && ok[a] && ok[b])
                dl->AddLine(s[a], s[b], IM_COL32(255, 200, 40, 200), 1.5f);
        }
    dl->PopClipRect();
}

void FocusSelected()
{
    LevelDatRec* r = Selected();
    if (!r)
        return;
    float p[3], rr[3], u[3], f[3];
    Pos(r, p);
    ed_CameraBasis(rr, u, f);
    const float dist = PickRadius(Ed()->selKind, Ed()->selIndex) * 3.0f + 4.0f;
    for (int i = 0; i < 3; i++)
        Ed()->cam.pos[i] = p[i] - f[i] * dist;
}

// ---- scene: camera, markers, picking, gizmo ----

static float s_speedShown = -10.0f;   // when the wheel last set the camera's speed (CameraControl)

void CameraControl(float dt)
{
    ImGuiIO& io = ImGui::GetIO();
    EdCamera& c = Ed()->cam;
    const bool overScene = !io.WantCaptureMouse;
    static bool looking = false, panning = false;
    if (overScene && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
        looking = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Right))
        looking = false;
    // the middle button pans; the left one too with the hand
    if (overScene && (ImGui::IsMouseClicked(ImGuiMouseButton_Middle) ||
                      (s_ui.gizmo < 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Left))))
        panning = true;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Middle) && !ImGui::IsMouseDown(ImGuiMouseButton_Left))
        panning = false;

    float r[3], u[3], f[3];
    ed_CameraBasis(r, u, f);
    if (looking) {
        c.yaw -= io.MouseDelta.x * 0.15f;       // the game's cameras: yaw > 0 turns left, pitch > 0 looks down
        c.pitch += io.MouseDelta.y * 0.15f;
        c.pitch = c.pitch > 89 ? 89 : (c.pitch < -89 ? -89 : c.pitch);
        float mv[3] = {0, 0, 0};
        const float axes[][2] = {{(float)ImGui::IsKeyDown(ImGuiKey_D) - ImGui::IsKeyDown(ImGuiKey_A), 0},
                                 {(float)ImGui::IsKeyDown(ImGuiKey_W) - ImGui::IsKeyDown(ImGuiKey_S), 0},
                                 {(float)ImGui::IsKeyDown(ImGuiKey_E) - ImGui::IsKeyDown(ImGuiKey_Q), 0}};
        for (int i = 0; i < 3; i++)
            mv[i] = r[i] * axes[0][0] + f[i] * axes[1][0];
        mv[1] -= axes[2][0];                    // +y is down
        const float speed = c.speed * (io.KeyShift ? 4.0f : 1.0f) * dt;
        for (int i = 0; i < 3; i++)
            c.pos[i] += mv[i] * speed;
        if (io.MouseWheel != 0) {   // flying: the wheel sets the speed, shown a moment by the pointer (as Unity's)
            c.speed *= io.MouseWheel > 0 ? 1.25f : 0.8f;
            c.speed = c.speed < 0.5f ? 0.5f : (c.speed > 200 ? 200 : c.speed);
            s_speedShown = (float)ImGui::GetTime();
        }
    } else if (overScene && io.MouseWheel != 0) {
        for (int i = 0; i < 3; i++)
            c.pos[i] += f[i] * io.MouseWheel * c.speed * 0.25f;
    }
    if (ImGui::GetTime() - s_speedShown < 1.0) {
        char text[32];
        snprintf(text, sizeof text, "Speed %.1f", c.speed);
        const ImVec2 at(io.MousePos.x + 18, io.MousePos.y + 18), size = ImGui::CalcTextSize(text);
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        dl->AddRectFilled(ImVec2(at.x - 6 * S(), at.y - 3 * S()), ImVec2(at.x + size.x + 6 * S(), at.y + size.y + 3 * S()), IM_COL32(20, 20, 20, 200), 4 * S());
        dl->AddText(at, IM_COL32(255, 255, 255, 255), text);
    }
    if (panning) {
        const float k = c.speed * 0.004f;
        for (int i = 0; i < 3; i++)
            c.pos[i] += -r[i] * io.MouseDelta.x * k + u[i] * io.MouseDelta.y * k;
    }
}

void DrawMarkers()
{
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    float px, py, pw, ph;
    ed_PictureRect(&px, &py, &pw, &ph);
    dl->PushClipRect(ImVec2(px, py), ImVec2(px + pw, py + ph), true);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    for (int k : kKinds) {
        if (!s_ui.showKind[k])
            continue;
        for (int i = 0; i < Ed()->doc.count[k]; i++) {
            const LevelDatRec* r = Rec(k, i);
            if (LevelDat_Type(r) == 0xffff)
                continue;
            float p[3];
            Pos(r, p);
            if (k == 3)
                DrawPath(dl, r, p, Ed()->selKind == k && Ed()->selIndex == i);
            ImVec2 s;
            if (!Project(p, &s))
                continue;
            const bool sel = Ed()->selKind == k && Ed()->selIndex == i;
            const ImU32 col = sel ? IM_COL32(255, 255, 0, 255) : kKindColor[k];
            float radius;
            const bool model = ed_ActorRadius(k, i, &radius);
            if (k == 7 && LevelDat_F32(r, 0x1c) > 0) {        // zone: its circle on the ground
                const float zr = LevelDat_F32(r, 0x1c);
                ImVec2 prev;
                bool havePrev = false;
                for (int a = 0; a <= 32; a++) {
                    const float t = a * 6.2831853f / 32;
                    float q[3] = {p[0] + cosf(t) * zr, p[1], p[2] + sinf(t) * zr};
                    ImVec2 sq;
                    const bool ok = Project(q, &sq);
                    if (ok && havePrev)
                        dl->AddLine(prev, sq, (col & 0x00ffffff) | 0xa0000000, sel ? 2.0f : 1.0f);
                    prev = sq;
                    havePrev = ok;
                }
            }
            if (k == 6) {                                     // area: its box on the ground
                const float sx = LevelDat_F32(r, 0x28), sz = LevelDat_F32(r, 0x30);
                const float c[4][3] = {{p[0], p[1], p[2]}, {p[0] + sx, p[1], p[2]}, {p[0] + sx, p[1], p[2] + sz},
                                       {p[0], p[1], p[2] + sz}};
                for (int a = 0; a < 4; a++) {
                    ImVec2 s0, s1;
                    if (Project(c[a], &s0) && Project(c[(a + 1) & 3], &s1))
                        dl->AddLine(s0, s1, (col & 0x00ffffff) | 0xa0000000, sel ? 2.0f : 1.0f);
                }
            }
            if (!model || sel) {
                const float m = sel ? 6.0f : 4.0f;
                dl->AddQuadFilled(ImVec2(s.x, s.y - m), ImVec2(s.x + m, s.y), ImVec2(s.x, s.y + m), ImVec2(s.x - m, s.y),
                                  col);
            }
            const bool hover = fabsf(mouse.x - s.x) < 6 && fabsf(mouse.y - s.y) < 6;
            if (s_ui.showLabels || sel || hover) {
                const char* name = LevelDat_Name(r);
                char buf[96];
                snprintf(buf, sizeof buf, "%s", name ? name : ed_TypeName(k, LevelDat_Type(r)));
                dl->AddText(ImVec2(s.x + 8, s.y - 7), IM_COL32(0, 0, 0, 200), buf);
                dl->AddText(ImVec2(s.x + 7, s.y - 8), sel ? IM_COL32(255, 255, 0, 255) : IM_COL32(255, 255, 255, 230), buf);
            }
        }
    }
    dl->PopClipRect();
}

void Gizmo()
{
    LevelDatRec* r = Selected();
    if (!r) {
        s_ui.gizmoWasUsing = false;
        return;
    }
    float view[16], proj[16], m[16];
    ed_ViewMatrices(view, proj);
    Compose(r, m);
    float px, py, pw, ph;
    ed_PictureRect(&px, &py, &pw, &ph);
    ImGuizmo::SetDrawlist(ImGui::GetBackgroundDrawList());
    ImGuizmo::SetRect(px, py, pw, ph);
    const ImGuizmo::OPERATION op = s_ui.gizmo == 0 ? ImGuizmo::TRANSLATE
                                 : s_ui.gizmo == 1 ? ImGuizmo::ROTATE : ImGuizmo::SCALE;
    if (s_ui.gizmo < 0 || s_ui.gizmo == GIZMO_TERRAIN || (r->kind != 0 && s_ui.gizmo != 0))
        return;     // the hand, the terrain; only actors turn and scale
    s_ui.gizmoDrawn = true;
    const bool changed =
        ImGuizmo::Manipulate(view, proj, op, s_ui.localSpace && r->kind == 0 ? ImGuizmo::LOCAL : ImGuizmo::WORLD, m);
    const bool using_ = ImGuizmo::IsUsing();
    if (using_ && !s_ui.gizmoWasUsing)
        PushUndo();
    s_ui.gizmoWasUsing = using_;
    if (changed) {
        Decompose(m, r, s_ui.gizmo == 1, s_ui.gizmo == 2);
        if (s_ui.snapGround && s_ui.gizmo == 0)
            LevelDat_SetF32(r, 0x14, ed_GroundHeight(m[12], m[14]));
        ed_ActorChanged(Ed()->selKind, Ed()->selIndex);
    }
}

void ToolPalette();
void ViewAxes();
bool OverViewAxes();
void DrawSelectedBox();

// ---- the terrain tool ----

const char* const kTerModes[] = {"Raise / Lower", "Smooth", "Flatten", "Paint"};
const ImU32 kTerColor[] = {IM_COL32(90, 200, 255, 255), IM_COL32(140, 255, 140, 255), IM_COL32(255, 220, 90, 255),
                           IM_COL32(255, 120, 220, 255)};

// The ground under the pointer; false: none
bool TerrainUnderMouse(float hit[3])
{
    ImGuiIO& io = ImGui::GetIO();
    float o[3], d[3];
    return ed_ScreenRay(io.MousePos.x, io.MousePos.y, o, d) && ed_RayTerrain(o, d, 2000.0f, hit);
}

// The brush's rim on the ground.
void DrawBrush(const float c[3])
{
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const ImU32 col = kTerColor[s_ter.mode];
    const int n = 48;
    ImVec2 prev;
    bool havePrev = false;
    for (int i = 0; i <= n; i++) {
        const float a = (float)i / n * 6.2831853f;
        float p[3] = {c[0] + cosf(a) * s_ter.radius, 0, c[2] + sinf(a) * s_ter.radius};
        p[1] = ed_GroundHeight(p[0], p[2]);
        ImVec2 q;
        const bool ok = Project(p, &q);
        if (ok && havePrev)
            dl->AddLine(prev, q, col, 2.0f * S());
        prev = q;
        havePrev = ok;
    }
    ImVec2 q;
    if (Project(c, &q))
        dl->AddCircleFilled(q, 3.0f * S(), col);
}

void TerrainScene(float dt)
{
    ImGuiIO& io = ImGui::GetIO();
    if (!ter_Loaded())
        return;
    if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
        s_ter.stroking = false;
    float hit[3];
    const bool overScene = !io.WantCaptureMouse && !OverViewAxes();
    if (!TerrainUnderMouse(hit))
        return;
    if (overScene || s_ter.stroking)
        DrawBrush(hit);
    if (overScene && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        if (io.KeyCtrl) {   // pick: the height to flatten to, the code to paint
            s_ter.target = hit[1];
            int cx, cz;
            if (ter_CellAt(hit[0], hit[2], &cx, &cz) && ter_Code(cx, cz) != 0xffff)
                s_ter.code = ter_Code(cx, cz);
            ed_SetStatus("terrain: height %.2f, tile code %d", s_ter.target, s_ter.code);
            return;
        }
        PushUndo();
        s_ter.stroking = true;
        if (s_ter.mode == 2 && !io.KeyShift)   // flatten to where the stroke starts, as Unity's
            s_ter.target = hit[1];
    }
    if (!s_ter.stroking)
        return;
    bool ok = true;
    if (s_ter.mode == 3) {
        ok = ter_Paint(hit[0], hit[2], s_ter.radius, s_ter.code);
    } else {
        TerBrush b;
        b.mode = s_ter.mode == 0 ? TER_RAISE : s_ter.mode == 1 ? TER_SMOOTH : TER_FLATTEN;
        b.lower = io.KeyShift;
        b.x = hit[0];
        b.z = hit[2];
        b.radius = s_ter.radius;
        b.strength = s_ter.strength;
        b.target = s_ter.target;
        ok = ter_Brush(&b, dt > 0.1f ? 0.1f : dt);
    }
    s_terSnapStale = true;
    Ed()->dirty = 1;
    if (!ok && !s_ter.full)
        ed_SetStatus("terrain: the map has no room for more different tiles (%d); some cells kept theirs",
                     ter_RecordsMax());
    s_ter.full = !ok;
}

void TerrainInspector()
{
    if (ImGui::Button("Done (Esc)"))
        s_ui.gizmo = 0;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Back to moving objects (W); Q, E, R or the tool buttons too");
    ImGui::SeparatorText("Terrain");
    if (!ter_Loaded()) {
        ImGui::TextDisabled("This level's terrain could not be read for editing.");
        return;
    }
    for (int m = 0; m < 4; m++) {
        if (m)
            ImGui::SameLine();
        const bool on = s_ter.mode == m;
        if (on)
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button(kTerModes[m]))
            s_ter.mode = m;
        if (on)
            ImGui::PopStyleColor();
    }
    ImGui::SliderFloat("Brush size", &s_ter.radius, 0.5f, 40.0f, "%.1f", ImGuiSliderFlags_Logarithmic);
    if (s_ter.mode != 3)
        ImGui::SliderFloat("Strength", &s_ter.strength, 0.1f, 20.0f, "%.1f", ImGuiSliderFlags_Logarithmic);
    switch (s_ter.mode) {
    case 0:
        ImGui::TextWrapped("Hold the left button to raise the ground, with Shift to lower it.");
        break;
    case 1:
        ImGui::TextWrapped("Hold the left button to even out the ground.");
        break;
    case 2:
        ImGui::DragFloat("Height", &s_ter.target, 0.05f);
        ImGui::TextWrapped("The ground goes to the height where the stroke starts (with Shift: to the height above). "
                           "Ctrl+click picks a height.");
        break;
    case 3:
        ImGui::InputInt("Tile code", &s_ter.code);
        s_ter.code = s_ter.code < 0 ? 0 : s_ter.code >= ter_NumCodes() ? ter_NumCodes() - 1 : s_ter.code;
        ImGui::TextWrapped("Hold the left button to give the cells under the brush this tile. Ctrl+click picks the "
                           "tile of a cell. (%d tiles in this level)", ter_NumCodes());
        break;
    }
    ImGui::Separator();
    ImGui::TextDisabled("%d x %d cells, %d of %d different tiles in use", ter_Width(), ter_Height(), ter_RecordsUsed(),
                        ter_RecordsMax());
    ImGui::TextDisabled("[ and ] change the brush size");
}

void Scene(float dt)
{
    ImGuiIO& io = ImGui::GetIO();
    CameraControl(dt);
    if (s_ui.showGizmos) {
        DrawMarkers();
        DrawSelectedBox();
    }
    ImGuizmo::BeginFrame();
    s_ui.gizmoDrawn = false;
    if (s_ui.showGizmos)
        Gizmo();
    else
        s_ui.gizmoWasUsing = false;
    ToolPalette();
    ViewAxes();
    if (s_ui.gizmo == GIZMO_TERRAIN) {
        TerrainScene(dt);
        return;
    }
    const bool onHandle = s_ui.gizmoDrawn && (ImGuizmo::IsOver() || ImGuizmo::IsUsing());
    if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
        (io.WantCaptureMouse || onHandle || s_ui.gizmo < 0 || OverViewAxes())) {
        ImGuiWindow* hw = ImGui::GetCurrentContext()->HoveredWindow;
        re_Log("editor: click not a pick: ui %d (%s) on handle %d hand %d axes %d\n", io.WantCaptureMouse,
               hw ? hw->Name : "-", onHandle, s_ui.gizmo < 0, OverViewAxes());
    }
    if (!io.WantCaptureMouse && !onHandle && s_ui.gizmo >= 0 && !OverViewAxes() &&
        ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        Pick(io.MousePos.x, io.MousePos.y);
}

// ---- windows ----

void Hierarchy()
{
    ImGui::Begin("Hierarchy");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##filter", "Filter", s_ui.filter, sizeof s_ui.filter);
    ImGui::BeginChild("list");
    for (int k : kKinds) {
        char head[64];
        snprintf(head, sizeof head, "%s (%d)###kind%d", ed_KindName(k), Ed()->doc.count[k], k);
        if (!ImGui::CollapsingHeader(head, k == 0 ? ImGuiTreeNodeFlags_DefaultOpen : 0))
            continue;
        for (int i = 0; i < Ed()->doc.count[k]; i++) {
            char buf[128];
            Label(k, i, buf, sizeof buf);
            if (s_ui.filter[0] && !ImStristr(buf, nullptr, s_ui.filter, nullptr))
                continue;
            ImGui::PushID(k * 100000 + i);
            const bool sel = Ed()->selKind == k && Ed()->selIndex == i;
            if (ImGui::Selectable(buf, sel))
                Select(k, i);
            if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                Select(k, i);
                FocusSelected();
            }
            if (ImGui::BeginPopupContextItem()) {
                Select(k, i);
                if (ImGui::MenuItem("Focus", "F"))
                    FocusSelected();
                if (ImGui::MenuItem("Duplicate", "Ctrl+D")) {
                    float p[3];
                    Pos(Rec(k, i), p);
                    p[0] += 2.0f;
                    AddCopy(k, Rec(k, i), p);
                }
                if (ImGui::MenuItem("Delete", "Del"))
                    Delete(k, i);
                ImGui::EndPopup();
            }
            if (sel && ImGui::IsWindowAppearing())
                ImGui::SetScrollHereY();
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::End();
}

bool DragF(const char* label, LevelDatRec* r, uint32_t ofs, int n, float speed)
{
    float v[3];
    for (int i = 0; i < n; i++)
        v[i] = LevelDat_F32(r, ofs + 4 * i);
    const bool changed = ImGui::DragScalarN(label, ImGuiDataType_Float, v, n, speed, nullptr, nullptr, "%.3f");
    if (ImGui::IsItemActivated())
        PushUndo();
    if (changed)
        for (int i = 0; i < n; i++)
            LevelDat_SetF32(r, ofs + 4 * i, v[i]);
    return changed;
}

bool InputI(const char* label, LevelDatRec* r, uint32_t ofs)
{
    int v = (int)LevelDat_U32(r, ofs);
    const bool changed = ImGui::InputInt(label, &v);
    if (ImGui::IsItemActivated())
        PushUndo();
    if (changed)
        LevelDat_SetU32(r, ofs, (uint32_t)v);
    return changed;
}

bool StringField(const char* label, LevelDatRec* r, uint32_t field)
{
    char buf[128];
    const char* s = LevelDat_String(r, field);
    snprintf(buf, sizeof buf, "%s", s ? s : "");
    if (ImGui::InputText(label, buf, sizeof buf, ImGuiInputTextFlags_EnterReturnsTrue)) {
        PushUndo();
        LevelDat_SetString(r, field, buf);
        return true;
    }
    return false;
}

// models named by the level's plain actors
std::vector<std::string> LevelModels()
{
    std::vector<std::string> out;
    for (int i = 0; i < Ed()->doc.count[0]; i++) {
        const LevelDatRec* r = Rec(0, i);
        const char* m = (LevelDat_U32(r, 0x4c) & 2) ? nullptr : LevelDat_String(r, 0x5c);
        if (m && m[0]) {
            bool have = false;
            for (auto& s : out)
                have |= s == m;
            if (!have)
                out.push_back(m);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool HasSpawnGate(uint16_t type)
{
    return type != 0x00 && type != 0x01 && type != 0x02 && type != 0x14 && type != 0x18 && type != 0x52;
}

void Inspector()
{
    ImGui::Begin("Inspector");
    if (s_ui.gizmo == GIZMO_TERRAIN) {
        TerrainInspector();
        ImGui::End();
        return;
    }
    if (asset_ui::InspectorActive()) {
        asset_ui::Inspector();
        ImGui::End();
        return;
    }
    LevelDatRec* r = Selected();
    if (!r) {
        ImGui::TextDisabled("Nothing selected.");
        ImGui::TextDisabled("Click an object in the scene or the hierarchy.");
        ImGui::End();
        return;
    }
    const int kind = Ed()->selKind, index = Ed()->selIndex;
    const uint16_t type = LevelDat_Type(r);
    bool changed = false;
    ImGui::Text("%s #%d", ed_KindName(kind), index);
    ImGui::SameLine();
    ImGui::TextDisabled("type 0x%02x  %s", type, ed_TypeName(kind, type));
    char shown[64] = "";
    const bool preview = ed_ActorModel(kind, index, shown, sizeof shown) != 0;
    asset_ui::BeginDetails(preview);

    char name[128];
    const char* n = LevelDat_Name(r);
    snprintf(name, sizeof name, "%s", n ? n : "");
    if (ImGui::InputText("Name", name, sizeof name, ImGuiInputTextFlags_EnterReturnsTrue)) {
        if (name[0] && strcmp(name, n ? n : "") != 0 && NameTaken(name)) {
            ed_SetStatus("the name %s is taken", name);
        } else {
            PushUndo();
            LevelDat_SetString(r, 0x0c, name);
        }
    }

    if (ImGui::CollapsingHeader("Transform", ImGuiTreeNodeFlags_DefaultOpen)) {
        changed |= DragF("Position", r, 0x10, 3, 0.05f);
        if (ImGui::Button("Drop to ground")) {
            PushUndo();
            LevelDat_SetF32(r, 0x14, ed_GroundHeight(LevelDat_F32(r, 0x10), LevelDat_F32(r, 0x18)));
            changed = true;
        }
        if (kind == 0) {
            changed |= DragF("Rotation", r, 0x1c, 3, 0.5f);
            changed |= DragF("Scale", r, 0x28, 3, 0.01f);
        } else if (kind == 6) {
            changed |= DragF("Size", r, 0x28, 3, 0.05f);
        } else if (kind == 7) {
            changed |= DragF("Radius", r, 0x1c, 1, 0.05f);
        }
    }

    if (kind == 0 && ImGui::CollapsingHeader("Actor", ImGuiTreeNodeFlags_DefaultOpen)) {
        uint32_t flags = LevelDat_U32(r, 0x4c);
        bool noModel = flags & 2, noSpawn = flags & 4;
        if (ImGui::Checkbox("Spawned by an ObjGen zone", &noSpawn)) {
            PushUndo();
            LevelDat_SetU32(r, 0x4c, noSpawn ? flags | 4 : flags & ~4u);
        }
        if (!noModel && r->fixedSize >= 0x60) {
            std::string chosen;
            if (asset_ui::ModelField("Model", LevelDat_String(r, 0x5c), chosen)) {
                PushUndo();
                LevelDat_SetString(r, 0x5c, chosen.c_str());
                changed = true;
            }
            if (ImGui::TreeNode("Model name as text")) {
                changed |= StringField("##modelname", r, 0x5c);
                ImGui::TreePop();
            }
        } else if (shown[0]) {
            std::string unused;
            ImGui::BeginDisabled();
            asset_ui::ModelField("Model", shown, unused);
            ImGui::EndDisabled();
            ImGui::TextDisabled("chosen by its type, in the game's code");
        }
        if (HasSpawnGate(type) && r->fixedSize >= 0x6c) {
            ImGui::SeparatorText("Appears when");
            ImGui::TextDisabled("game flag set, and counter >= minimum (0: no condition)");
            changed |= InputI("Flag", r, 0x60);
            changed |= InputI("Counter", r, 0x64);
            changed |= InputI("Minimum", r, 0x68);
        }
    }

    if (ImGui::CollapsingHeader("Strings")) {
        for (int f = 0; f < r->numFields; f++) {
            if (r->field[f] == 0x0c)
                continue;
            const char* s = LevelDat_String(r, r->field[f]);
            if (!s)
                continue;
            char label[32];
            snprintf(label, sizeof label, "+0x%02x", r->field[f]);
            changed |= StringField(label, r, r->field[f]);
        }
    }

    if (ImGui::CollapsingHeader("Raw fields")) {
        ImGui::TextDisabled("%u bytes before the strings", r->fixedSize);
        if (ImGui::BeginTable("raw", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
            for (uint32_t o = 0x1c; o + 4 <= r->fixedSize; o += 4) {
                bool ptr = false;
                for (int f = 0; f < r->numFields; f++)
                    ptr |= r->field[f] == o;
                ImGui::PushID((int)o);
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::Text("+%02x", o);
                ImGui::TableNextColumn();
                uint32_t u = LevelDat_U32(r, o);
                ImGui::SetNextItemWidth(-1);
                if (ptr) {
                    ImGui::TextDisabled("string");
                } else {
                    if (ImGui::InputScalar("##u", ImGuiDataType_U32, &u, nullptr, nullptr, "%08X",
                                           ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_EnterReturnsTrue)) {
                        PushUndo();
                        LevelDat_SetU32(r, o, u);
                        changed = true;
                    }
                }
                ImGui::TableNextColumn();
                float f = LevelDat_F32(r, o);
                ImGui::SetNextItemWidth(-1);
                if (!ptr && ImGui::InputFloat("##f", &f, 0, 0, "%.4g", ImGuiInputTextFlags_EnterReturnsTrue)) {
                    PushUndo();
                    LevelDat_SetF32(r, o, f);
                    changed = true;
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    if (changed)
        ed_ActorChanged(kind, index);
    asset_ui::EndDetails(preview, "Preview");
    if (preview) {
        char model[64] = "";
        if (ed_ActorModel(kind, index, model, sizeof model))      // again: a change above may have replaced it
            asset_ui::ModelPreview(model, 0);
    }
    ImGui::End();
}

void AddMenu()
{
    // copies of what the level has: every type once, and every model of the plain actors
    float at[3];
    if (ImGui::BeginMenu("World object")) {
        for (auto& m : LevelModels()) {
            if (!ImGui::MenuItem(m.c_str()))
                continue;
            for (int i = 0; i < Ed()->doc.count[0]; i++) {
                const LevelDatRec* r = Rec(0, i);
                const char* mm = (LevelDat_U32(r, 0x4c) & 2) ? nullptr : LevelDat_String(r, 0x5c);
                if (mm && m == mm) {
                    DropPoint(at);
                    AddCopy(0, r, at);
                    break;
                }
            }
        }
        ImGui::EndMenu();
    }
    for (int k : kKinds) {
        if (Ed()->doc.count[k] == 0 || !ImGui::BeginMenu(ed_KindName(k)))
            continue;
        std::vector<uint16_t> seen;
        for (int i = 0; i < Ed()->doc.count[k]; i++) {
            const uint16_t t = LevelDat_Type(Rec(k, i));
            if (t == 0xffff || std::find(seen.begin(), seen.end(), t) != seen.end())
                continue;
            seen.push_back(t);
            char label[96];
            snprintf(label, sizeof label, "%s (0x%02x)##%d", ed_TypeName(k, t), t, t);
            if (ImGui::MenuItem(label)) {
                DropPoint(at);
                AddCopy(k, Rec(k, i), at);
            }
        }
        ImGui::EndMenu();
    }
}

void RequestLevel(int level)
{
    if (Ed()->dirty) {
        s_ui.pendingLevel = level;      // Popups() asks
    } else {
        s_ui.undo.clear();
        s_ui.redo.clear();
        ed_RequestLevel(level);
    }
}

extern "C" volatile int modern_rtDebug, modern_noFog;   // bgfx_glue/modern_dev.c
extern "C" struct EdModernOptions { unsigned char samples, filter, lighting, ao, fog, reflections; } g_modernOptions;   // bgfx_glue/modern.h
extern "C" void modern_SetOptionValue(int what, unsigned v);
extern "C" int windowed_Display(void);
extern "C" int windowed_CanSwitchMode(void);

// The renderer's options, as on the game's video page (saved there too).
void SettingsMenu()
{
    if (!ImGui::BeginMenu("Settings"))
        return;
    static const struct { const char* name; unsigned value; } lights[] = {   // MODERN_LIGHT_* (bgfx_glue/modern.h)
        {"Original (CPU)", 0}, {"Per vertex", 1}, {"Per pixel", 2}, {"Dynamic shadows", 5}, {"Ray traced shadows", 3}};
    if (ImGui::BeginMenu("Lighting")) {
        for (const auto& l : lights)
            if (ImGui::MenuItem(l.name, nullptr, g_modernOptions.lighting == l.value))
                modern_SetOptionValue(8, l.value);     // OPTION_LIGHTING
        ImGui::Separator();
        ImGui::TextDisabled("Ray traced is the slowest: it gathers every\nvisible model's triangles each frame.");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Antialiasing")) {
        static const unsigned samples[] = {0, 2, 4, 8};
        for (unsigned s2 : samples) {
            char label[16];
            snprintf(label, sizeof label, s2 ? "%ux" : "Off", s2);
            if (ImGui::MenuItem(label, nullptr, g_modernOptions.samples == s2))
                modern_SetOptionValue(1, s2);
        }
        ImGui::Separator();
        ImGui::TextDisabled("Used when a level loads (Level menu, or Play).");
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem("Reflections", nullptr, g_modernOptions.reflections != 0))   // needs lighting per pixel or finer
        modern_SetOptionValue(17, !g_modernOptions.reflections);                     // OPTION_REFLECTIONS
    if (ImGui::BeginMenu("Texture filtering")) {
        static const char* filters[] = {"Original", "Smooth (mipmaps)", "Anisotropic 16x"};
        for (unsigned i = 0; i < 3; i++)
            if (ImGui::MenuItem(filters[i], nullptr, g_modernOptions.filter == i))
                modern_SetOptionValue(2, i);
        ImGui::Separator();
        ImGui::TextDisabled("Used by the textures loaded after (the next level).");
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Display")) {
        static const char* displays[] = {"Windowed", "Borderless", "Fullscreen"};
        for (int i = 0; i < 3; i++)
            if (ImGui::MenuItem(displays[i], nullptr, windowed_Display() == i, i < 2 || windowed_CanSwitchMode()))
                modern_SetOptionValue(3, (unsigned)i);
        ImGui::EndMenu();
    }
    ImGui::EndMenu();
}

// The editor's screens as tabs in the middle of the menu bar: Editor (the level's windows and scene), Animator
// (asset_ui's animation editor) and Hangar (hangar_ui). Switching keeps each one as it was, the clip's unsaved edits included.
void WorkspaceTabs()
{
    const char* names[3] = {"Editor", "Animator", "Hangar"};
    const int shown = hangar_ui::Shown() ? 2 : asset_ui::AnimationShown() ? 1 : 0;
    const ImGuiStyle& st = ImGui::GetStyle();
    float w = 0;
    for (const char* n : names)
        w += ImGui::CalcTextSize(n).x + st.FramePadding.x * 4 + st.ItemSpacing.x;
    const float x = std::max(ImGui::GetCursorPosX() + 16 * S(), (ImGui::GetWindowWidth() - w) * 0.5f);
    ImGui::SetCursorPosX(x);
    for (int i = 0; i < 3; i++) {
        const bool on = i == shown;
        ImGui::PushStyleColor(ImGuiCol_Button, on ? st.Colors[ImGuiCol_TabSelected] : ImVec4(0, 0, 0, 0));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? st.Colors[ImGuiCol_TabSelected] : st.Colors[ImGuiCol_TabHovered]);
        ImGui::PushStyleColor(ImGuiCol_Text, on ? st.Colors[ImGuiCol_Text] : st.Colors[ImGuiCol_TextDisabled]);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(st.FramePadding.x * 2, st.FramePadding.y));
        if (ImGui::Button(names[i]) && !on) {
            asset_ui::ShowAnimation(i == 1);
            hangar_ui::Show(i == 2);
        }
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
        if (on) {                               // the selected tab underlined, as a tab bar's
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            ImGui::GetWindowDrawList()->AddLine(ImVec2(a.x, b.y - 1), ImVec2(b.x, b.y - 1),
                                                ImGui::GetColorU32(ImGuiCol_TabSelectedOverline), 2.0f * S());
        }
    }
}

void MenuBar()
{
    if (!ImGui::BeginMainMenuBar())
        return;
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Save", "Ctrl+S"))
            ed_Save();
        if (ImGui::MenuItem("Export archive (DATA.HDR / DATA.DAT)"))
            ed_ExportArchive();
        if (ImGui::MenuItem("Import mod package..."))
            hangar_ui::ImportPackage();
        ImGui::Separator();
        ImGui::TextDisabled("Mod folder: mods\\%s", Ed()->mod);
        ImGui::SetNextItemWidth(160);
        static char mod[64];
        if (ImGui::IsWindowAppearing())
            snprintf(mod, sizeof mod, "%s", Ed()->mod);
        if (ImGui::InputText("##mod", mod, sizeof mod, ImGuiInputTextFlags_EnterReturnsTrue) && mod[0]) {
            snprintf(Ed()->mod, sizeof Ed()->mod, "%s", mod);
            ed_SetStatus("mod folder mods\\%s (reload the level to see its files)", mod);
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Exit")) {
            if (Ed()->dirty || hangar_ui::Dirty())
                s_ui.pendingQuit = true;
            else
                ed_RequestQuit();
        }
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo", "Ctrl+Z", false, !s_ui.undo.empty()))
            Restore(s_ui.undo, s_ui.redo);
        if (ImGui::MenuItem("Redo", "Ctrl+Y", false, !s_ui.redo.empty()))
            Restore(s_ui.redo, s_ui.undo);
        ImGui::Separator();
        if (ImGui::MenuItem("Duplicate", "Ctrl+D", false, Selected() != nullptr)) {
            float p[3];
            Pos(Selected(), p);
            p[0] += 2.0f;
            AddCopy(Ed()->selKind, Selected(), p);
        }
        if (ImGui::MenuItem("Delete", "Del", false, Selected() != nullptr))
            Delete(Ed()->selKind, Ed()->selIndex);
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Add")) {
        AddMenu();
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu("Level")) {
        for (int l = 0; l < ED_LEVELS; l++) {
            char label[64];
            snprintf(label, sizeof label, "%2d  %s", l, ed_LevelName(l));
            if (ImGui::MenuItem(label, nullptr, l == Ed()->level))
                RequestLevel(l);
        }
        ImGui::EndMenu();
    }
    SettingsMenu();
    if (ImGui::BeginMenu("View")) {
        ImGui::MenuItem("Gizmos", nullptr, &s_ui.showGizmos);   // the rest of the scene's view: its toolbar
        const bool docked = !asset_ui::AnimationShown() && !hangar_ui::Shown();
        if (ImGui::MenuItem("Console", nullptr, console::Open(docked)))
            console::Open(docked) ? console::Hide(docked) : console::Show(docked);
        ImGui::MenuItem("ImGui demo", nullptr, &s_ui.showDemo);
        ImGui::EndMenu();
    }
    WorkspaceTabs();
    ImGui::EndMainMenuBar();
}

void Toolbar()
{
    ImGui::Begin("Toolbar", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoScrollbar);
    const float playW = ImGui::CalcTextSize("Play (F5)").x + ImGui::GetStyle().FramePadding.x * 4;   // as Unity's: in the middle
    ImGui::SetCursorPosX((ImGui::GetWindowWidth() - playW) * 0.5f);
    if (ImGui::Button("Play (F5)", ImVec2(playW, 0)))
        ed_RequestPlay();
    char level[96];
    snprintf(level, sizeof level, "%s%s", ed_LevelName(Ed()->level), Ed()->dirty ? "  *" : "");
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::CalcTextSize(level).x - 12);
    ImGui::TextDisabled("%s", level);
    ImGui::End();
}

// A button that stays down while *on.
bool ToggleButton(const char* label, bool* on, const ImVec2& size = ImVec2(0, 0))
{
    if (*on)
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
    const bool pressed = ImGui::Button(label, size);
    if (*on)
        ImGui::PopStyleColor();
    if (pressed)
        *on = !*on;
    return pressed;
}

// The scene's own toolbar, along the top of the scene as Unity's Scene view: on the left how the handles work, on the
// right what is drawn and how, and the camera.
void SceneToolbar(float x, float y, float w, float h)
{
    ImGui::SetNextWindowPos(ImVec2(x, y));
    ImGui::SetNextWindowSize(ImVec2(w, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(6 * S(), 3 * S()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4 * S(), 4 * S()));
    ImGui::Begin("##scenebar", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
                                            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
                                            ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav);
    // left
    if (ImGui::Button(s_ui.localSpace ? "Local" : "Global", ImVec2(60 * S(), 0)))
        s_ui.localSpace = !s_ui.localSpace;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The handles along the object's own axes (Local) or the world's (Global)");
    ImGui::SameLine();
    ToggleButton("Snap to ground", &s_ui.snapGround);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Moved objects stay on the ground");
    ImGui::SameLine();
    bool fog = !modern_noFog;
    if (ToggleButton("Fog", &fog))
        modern_noFog = !fog;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The level's fog in the scene (Play always has it)");
    ImGui::SameLine();
    bool far = ed_farView != 0;
    if (ToggleButton("Far view", &far))
        ed_farView = far;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("The terrain as far as the engine can draw it (about three times the game's distance), the fog "
                          "moved out with it (Play keeps the game's)");

    // right: from the right edge leftwards
    static const char* shading[] = {"Final image", "Light sources", "Light sources (no terrain)", "Shadows and AO",
                                    "Shadow mask"};
    static const char* shadingHelp[] = {"The picture as the game draws it",
                                        "What lights each surface:\n  red: terrain lit by the sun\n  green: lighting "
                                        "painted into the model\n  blue: the game's lights",
                                        "Light sources, with the terrain hidden",
                                        "  blue: in a cast shadow\n  yellow: facing away from the sun\n  green: ambient "
                                        "occlusion",
                                        "Everything white, darkened only by the sun shadows (after their blur)"};
    const float shadingW = 190 * S(), gizmosW = ImGui::CalcTextSize("Gizmos").x + 16, arrowW = ImGui::GetFrameHeight();
    const float cameraW = ImGui::CalcTextSize("Camera").x + 16;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    ImGui::SameLine(w - 6 - (shadingW + spacing + gizmosW + arrowW + spacing + 8 + cameraW + arrowW));
    const int mode = modern_rtDebug >= 0 && modern_rtDebug < 5 ? modern_rtDebug : 0;
    ImGui::SetNextItemWidth(shadingW);
    if (ImGui::BeginCombo("##shading", shading[mode])) {
        for (int m = 0; m < 5; m++) {
            if (ImGui::Selectable(shading[m], m == mode))
                modern_rtDebug = m;
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("%s", shadingHelp[m]);
        }
        ImGui::EndCombo();
    } else if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Debug views of the lighting (all but Final image need Lighting: ray traced in the options)");
    ImGui::SameLine();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
    ToggleButton("Gizmos", &s_ui.showGizmos, ImVec2(gizmosW, 0));
    ImGui::SameLine();
    if (ImGui::ArrowButton("##gizmosmenu", ImGuiDir_Down))
        ImGui::OpenPopup("##gizmos");
    ImGui::PopStyleVar();
    if (ImGui::BeginPopup("##gizmos")) {
        ImGui::TextDisabled("Show");
        for (int k : kKinds)
            ImGui::Checkbox(ed_KindName(k), &s_ui.showKind[k]);
        ImGui::Separator();
        ImGui::Checkbox("Labels", &s_ui.showLabels);
        ImGui::EndPopup();
    }
    ImGui::SameLine(0, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 4));
    if (ImGui::Button("Camera", ImVec2(cameraW, 0)))
        ImGui::OpenPopup("##camera");
    ImGui::SameLine();
    if (ImGui::ArrowButton("##cameramenu", ImGuiDir_Down))
        ImGui::OpenPopup("##camera");
    ImGui::PopStyleVar();
    if (ImGui::BeginPopup("##camera")) {
        ImGui::TextDisabled("Scene camera");
        ImGui::SetNextItemWidth(160);
        ImGui::SliderFloat("Speed", &Ed()->cam.speed, 0.5f, 200.0f, "%.1f", ImGuiSliderFlags_Logarithmic);
        ImGui::SetNextItemWidth(160);
        ImGui::SliderFloat("Field of view", &Ed()->cam.fovDeg, 30.0f, 110.0f, "%.0f");
        ImGui::EndPopup();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
}

// The tools, floating at the scene's top left as Unity's: hand, move, rotate, scale (Q W E R).
void ToolPalette()
{
    const float b = 28 * S();
    ImGui::SetNextWindowPos(ImVec2(s_ui.scene[0] + 8, s_ui.scene[1] + 8));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(3 * S(), 3 * S()));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 2 * S()));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 4.0f);
    ImGui::Begin("##tools", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
                                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove |
                                         ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing |
                                         ImGuiWindowFlags_NoNav);
    static const char* tips[] = {"Hand (Q): the left button pans", "Move (W)", "Rotate (E)", "Scale (R)",
                                 "Terrain (T): raise, smooth, flatten, paint"};
    for (int t = -1; t <= GIZMO_TERRAIN; t++) {
        ImGui::PushID(t);
        const bool on = s_ui.gizmo == t;
        if (on)
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
        if (ImGui::Button("##tool", ImVec2(b, b)))
            s_ui.gizmo = t;
        if (on)
            ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", tips[t + 1]);
        // the icon
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 lo = ImGui::GetItemRectMin();
        const ImVec2 c(lo.x + b * 0.5f, lo.y + b * 0.5f);
        const ImU32 col = IM_COL32(225, 225, 225, 255);
        const float r = b * 0.3f;
        if (t == -1) {                                  // a hand: palm and four fingers
            dl->AddRectFilled(ImVec2(c.x - r * 0.7f, c.y - r * 0.1f), ImVec2(c.x + r * 0.7f, c.y + r), col, 2.0f);
            for (int f = 0; f < 4; f++) {
                const float fx = c.x - r * 0.7f + f * r * 0.47f;
                dl->AddRectFilled(ImVec2(fx, c.y - r * (f == 0 || f == 3 ? 0.6f : 0.9f)), ImVec2(fx + r * 0.3f, c.y), col,
                                  1.0f);
            }
        } else if (t == 0) {                            // four arrows
            dl->AddLine(ImVec2(c.x - r, c.y), ImVec2(c.x + r, c.y), col, 1.5f);
            dl->AddLine(ImVec2(c.x, c.y - r), ImVec2(c.x, c.y + r), col, 1.5f);
            const float a = r * 0.35f;
            dl->AddTriangleFilled(ImVec2(c.x + r + 2, c.y), ImVec2(c.x + r - a, c.y - a), ImVec2(c.x + r - a, c.y + a), col);
            dl->AddTriangleFilled(ImVec2(c.x - r - 2, c.y), ImVec2(c.x - r + a, c.y + a), ImVec2(c.x - r + a, c.y - a), col);
            dl->AddTriangleFilled(ImVec2(c.x, c.y - r - 2), ImVec2(c.x + a, c.y - r + a), ImVec2(c.x - a, c.y - r + a), col);
            dl->AddTriangleFilled(ImVec2(c.x, c.y + r + 2), ImVec2(c.x - a, c.y + r - a), ImVec2(c.x + a, c.y + r - a), col);
        } else if (t == 1) {                            // a circle with an arrow head
            dl->PathArcTo(c, r, 0.6f, 5.6f, 20);
            dl->PathStroke(col, 1.5f);
            const ImVec2 e(c.x + r * cosf(0.6f), c.y + r * sinf(0.6f));
            dl->AddTriangleFilled(ImVec2(e.x - 4, e.y - 1), ImVec2(e.x + 3, e.y - 3), ImVec2(e.x + 1, e.y + 4), col);
        } else if (t == GIZMO_TERRAIN) {                // two hills
            dl->AddTriangleFilled(ImVec2(c.x - r, c.y + r * 0.8f), ImVec2(c.x - r * 0.25f, c.y - r * 0.6f),
                                  ImVec2(c.x + r * 0.5f, c.y + r * 0.8f), col);
            dl->AddTriangleFilled(ImVec2(c.x, c.y + r * 0.8f), ImVec2(c.x + r * 0.55f, c.y - r * 0.05f),
                                  ImVec2(c.x + r * 1.1f, c.y + r * 0.8f), col);
        } else {                                        // a box from a corner
            dl->AddRect(ImVec2(c.x - r, c.y - r), ImVec2(c.x + r, c.y + r), col, 0.0f, 1.5f);
            dl->AddRectFilled(ImVec2(c.x - r, c.y + r * 0.1f), ImVec2(c.x - r * 0.1f, c.y + r), col);
            dl->AddLine(ImVec2(c.x - r * 0.1f, c.y + r * 0.1f), ImVec2(c.x + r * 0.7f, c.y - r * 0.7f), col, 1.5f);
        }
        ImGui::PopID();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
}

// The way the camera looks, at the scene's top right as Unity's: the world's axes (y up on the screen is -y, the game's
// world being y down) seen from the camera; a click on one looks along it towards the middle.
void ViewAxes()
{
    const float rad = 34 * S();
    const ImVec2 c(s_ui.scene[0] + s_ui.scene[2] - rad - 18 * S(), s_ui.scene[1] + rad + 14 * S());
    float r[3], u[3], f[3];
    ed_CameraBasis(r, u, f);
    struct Arm { float dir[3]; const char* name; ImU32 col; float depth; ImVec2 end; bool positive; };
    Arm arms[6] = {{{1, 0, 0}, "x", IM_COL32(230, 70, 60, 255)}, {{0, -1, 0}, "y", IM_COL32(130, 210, 60, 255)},
                   {{0, 0, 1}, "z", IM_COL32(60, 120, 230, 255)}};
    for (int a = 0; a < 3; a++) {
        arms[a].positive = true;
        arms[a + 3] = arms[a];
        arms[a + 3].positive = false;
        for (int k = 0; k < 3; k++)
            arms[a + 3].dir[k] = -arms[a].dir[k];
    }
    for (Arm& a : arms) {
        const float sx = a.dir[0] * r[0] + a.dir[1] * r[1] + a.dir[2] * r[2];
        const float sy = a.dir[0] * u[0] + a.dir[1] * u[1] + a.dir[2] * u[2];
        a.depth = a.dir[0] * f[0] + a.dir[1] * f[1] + a.dir[2] * f[2];
        a.end = ImVec2(c.x + sx * rad, c.y - sy * rad);
    }
    std::sort(arms, arms + 6, [](const Arm& p, const Arm& q) { return p.depth > q.depth; });   // the far ones first
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    dl->AddCircleFilled(c, rad + 12 * S(), IM_COL32(30, 30, 30, 90));
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const Arm* hit = nullptr;
    for (const Arm& a : arms) {
        const float d2 = (mouse.x - a.end.x) * (mouse.x - a.end.x) + (mouse.y - a.end.y) * (mouse.y - a.end.y);
        if (d2 < 100 * S() * S())
            hit = &a;                                   // the nearest to the camera wins: drawn last
    }
    for (const Arm& a : arms) {
        const ImU32 col = a.positive ? a.col : IM_COL32(170, 170, 170, 255);
        if (a.positive)
            dl->AddLine(c, a.end, col, 3.0f * S());
        dl->AddCircleFilled(a.end, (a.positive ? 8.0f : 6.0f) * S(), col);
        if (&a == hit)
            dl->AddCircle(a.end, 10.0f * S(), IM_COL32(255, 255, 255, 255), 0, 2.0f * S());
        if (a.positive) {
            const ImVec2 ts = ImGui::CalcTextSize(a.name);
            dl->AddText(ImVec2(a.end.x - ts.x * 0.5f, a.end.y - ts.y * 0.5f), IM_COL32(20, 20, 20, 255), a.name);
        }
    }
    dl->AddText(ImVec2(c.x - ImGui::CalcTextSize("Persp").x * 0.5f, c.y + rad + 10 * S()), IM_COL32(200, 200, 200, 220), "Persp");
    if (hit && !ImGui::GetIO().WantCaptureMouse && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
        // look along -dir: forward (-sin h cos e, sin e, cos h cos e)
        const float fx = -hit->dir[0], fy = -hit->dir[1], fz = -hit->dir[2];
        EdCamera& cam = Ed()->cam;
        cam.pitch = asinf(fy > 1 ? 1 : (fy < -1 ? -1 : fy)) * 57.29578f;
        cam.pitch = cam.pitch > 89 ? 89 : (cam.pitch < -89 ? -89 : cam.pitch);
        if (fx != 0 || fz != 0)
            cam.yaw = atan2f(-fx, fz) * 57.29578f;
    }
}

bool OverViewAxes()
{
    const float rad = 34 * S();
    const ImVec2 c(s_ui.scene[0] + s_ui.scene[2] - rad - 18 * S(), s_ui.scene[1] + rad + 14 * S());
    const ImVec2 m = ImGui::GetIO().MousePos;
    return (m.x - c.x) * (m.x - c.x) + (m.y - c.y) * (m.y - c.y) < (rad + 12) * (rad + 12);
}

void StatusBar()
{
    ImGuiViewport* vp = ImGui::GetMainViewport();
    const float h = ImGui::GetFrameHeight();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + vp->WorkSize.y - h));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, h));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8 * S(), 2 * S()));
    ImGui::Begin("##status", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
                                         ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
    const EdCamera& c = Ed()->cam;
    const bool docked = !asset_ui::AnimationShown() && !hangar_ui::Shown();
    console::Status(Ed()->status, docked);
    if (!docked) {                          // the level's camera is not on these screens
        ImGui::End();
        ImGui::PopStyleVar();
        return;
    }
    ImGui::SameLine(ImGui::GetWindowWidth() - 360);
    ImGui::TextDisabled("cam %.1f %.1f %.1f  yaw %.1f pitch %.1f   RMB look + WASD/QE, MMB pan, wheel", c.pos[0], c.pos[1],
                        c.pos[2], c.yaw, c.pitch);
    ImGui::End();
    ImGui::PopStyleVar();
}

void Dockspace()
{
    ImGuiViewport* vp = ImGui::GetMainViewport();
    const float statusH = ImGui::GetFrameHeight();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, vp->WorkSize.y - statusH));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##dockhost", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking |
                                            ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus |
                                            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNavFocus);
    ImGui::PopStyleVar();
    const ImGuiID id = ImGui::GetID("EditorDock");
    if (!s_ui.layoutDone && vp->WorkSize.x > 200 && vp->WorkSize.y > 200) {
        s_ui.layoutDone = true;
        // a layout saved before the Project window existed is made again, with it
        const bool hasProject = ImGui::FindWindowSettingsByID(ImHashStr("Project")) != nullptr;
        if (ImGui::DockBuilderGetNode(id) == nullptr || ImGui::DockBuilderGetNode(id)->IsLeafNode() || !hasProject) {
            ImGui::DockBuilderRemoveNode(id);
            ImGui::DockBuilderAddNode(id, ImGuiDockNodeFlags_DockSpace);
            ImGui::DockBuilderSetNodeSize(id, ImVec2(vp->WorkSize.x, vp->WorkSize.y - statusH));
            ImGuiID center = id;
            ImGuiID top = ImGui::DockBuilderSplitNode(center, ImGuiDir_Up, 0.05f, nullptr, &center);
            ImGuiID left = ImGui::DockBuilderSplitNode(center, ImGuiDir_Left, 0.20f, nullptr, &center);
            ImGuiID right = ImGui::DockBuilderSplitNode(center, ImGuiDir_Right, 0.27f, nullptr, &center);
            ImGuiID bottom = ImGui::DockBuilderSplitNode(center, ImGuiDir_Down, 0.32f, nullptr, &center);
            ImGui::DockBuilderDockWindow("Toolbar", top);
            ImGui::DockBuilderDockWindow("Hierarchy", left);
            ImGui::DockBuilderDockWindow("Inspector", right);
            ImGui::DockBuilderDockWindow("Project", bottom);
            if (ImGuiDockNode* n = ImGui::DockBuilderGetNode(top))
                n->LocalFlags |= ImGuiDockNodeFlags_NoTabBar | ImGuiDockNodeFlags_NoResizeY;
            ImGui::DockBuilderFinish(id);
        }
        console::DockBesideProject();
    }
    ImGui::DockSpace(id, ImVec2(0, 0), ImGuiDockNodeFlags_PassthruCentralNode);
    ImGuiDockNode* c = ImGui::DockBuilderGetCentralNode(id);
    ImGui::End();
    if (c) {                                // the scene's toolbar on top, the picture under it
        const float barH = ImGui::GetFrameHeight() + 6 * S();
        SceneToolbar(c->Pos.x, c->Pos.y, c->Size.x, barH);
        s_ui.scene[0] = c->Pos.x;
        s_ui.scene[1] = c->Pos.y + barH;
        s_ui.scene[2] = c->Size.x;
        s_ui.scene[3] = c->Size.y - barH;
        ed_SetSceneRect((int)c->Pos.x, (int)(c->Pos.y + barH), (int)c->Size.x, (int)(c->Size.y - barH));
    }
}

void Shortcuts()
{
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput || ImGui::IsMouseDown(ImGuiMouseButton_Right))
        return;
    if (asset_ui::AnimationFocused())     // its own undo, delete and save
        return;
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S))
        ed_Save();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z))
        Restore(s_ui.undo, s_ui.redo);
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y))
        Restore(s_ui.redo, s_ui.undo);
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_D) && Selected()) {
        float p[3];
        Pos(Selected(), p);
        p[0] += 2.0f;
        AddCopy(Ed()->selKind, Selected(), p);
    }
    if (io.KeyCtrl)
        return;
    if (ImGui::IsKeyPressed(ImGuiKey_Delete) && Selected())
        Delete(Ed()->selKind, Ed()->selIndex);
    if (ImGui::IsKeyPressed(ImGuiKey_F))
        FocusSelected();
    if (ImGui::IsKeyPressed(ImGuiKey_Q))
        s_ui.gizmo = -1;
    if (ImGui::IsKeyPressed(ImGuiKey_W))
        s_ui.gizmo = 0;
    if (ImGui::IsKeyPressed(ImGuiKey_E))
        s_ui.gizmo = 1;
    if (ImGui::IsKeyPressed(ImGuiKey_R))
        s_ui.gizmo = 2;
    if (ImGui::IsKeyPressed(ImGuiKey_T))
        s_ui.gizmo = GIZMO_TERRAIN;
    if (s_ui.gizmo == GIZMO_TERRAIN && ImGui::IsKeyPressed(ImGuiKey_Escape))
        s_ui.gizmo = 0;
    if (s_ui.gizmo == GIZMO_TERRAIN && ImGui::IsKeyPressed(ImGuiKey_LeftBracket))
        s_ter.radius = std::max(0.5f, s_ter.radius / 1.2f);
    if (s_ui.gizmo == GIZMO_TERRAIN && ImGui::IsKeyPressed(ImGuiKey_RightBracket))
        s_ter.radius = std::min(40.0f, s_ter.radius * 1.2f);
    if (ImGui::IsKeyPressed(ImGuiKey_Escape))
        Ed()->selIndex = -1;
    if (ImGui::IsKeyPressed(ImGuiKey_F5))
        ed_RequestPlay();
}

void Popups()
{
    if ((s_ui.pendingQuit || s_ui.pendingLevel >= 0) && !ImGui::IsPopupOpen("Unsaved changes"))
        ImGui::OpenPopup("Unsaved changes");
    if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const bool ships = s_ui.pendingQuit && hangar_ui::Dirty();
        if (Ed()->dirty)
            ImGui::Text("%s has unsaved changes.", ed_LevelName(Ed()->level));
        if (ships)
            ImGui::Text("The settings of a mod's ship are not saved.");
        bool go = false;
        if (ImGui::Button("Save")) {
            go = (!Ed()->dirty || ed_Save()) && (!ships || hangar_ui::SaveAll());
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard")) {
            Ed()->docLevel = -1;        // read again from the files
            Ed()->dirty = 0;
            go = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel")) {
            s_ui.pendingLevel = -1;
            s_ui.pendingQuit = false;
            ImGui::CloseCurrentPopup();
        }
        if (go) {
            s_ui.undo.clear();
            s_ui.redo.clear();
            if (s_ui.pendingQuit)
                ed_RequestQuit();
            else if (s_ui.pendingLevel >= 0)
                ed_RequestLevel(s_ui.pendingLevel);
            s_ui.pendingLevel = -1;
            s_ui.pendingQuit = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void PlayOverlay()
{
    ImGui::SetWindowFocus(nullptr);       // no window keeps the keyboard from the mission
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x * 0.5f, vp->WorkPos.y + 6), 0, ImVec2(0.5f, 0));
    ImGui::SetNextWindowBgAlpha(0.6f);
    ImGui::Begin("##play", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                                        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                                        ImGuiWindowFlags_NoNav);
    ImGui::Text("Playing %s", ed_LevelName(Ed()->level));
    ImGui::SameLine();
    if (ImGui::SmallButton("Stop"))
        ed_RequestStop();
    ImGui::SameLine();
    ImGui::TextDisabled("(F5)");
    ImGui::End();
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false))
        ed_RequestStop();
    ed_SetSceneRect(0, 0, 0, 0);
}

} // namespace

#include "editor/editor_selftest.inc"

extern "C" void ed_UiFrame(float dt)
{
    selftest::Frame();
    static bool gizmoReady = false;
    if (!gizmoReady) {
        ImGuizmo::Create();
        gizmoReady = true;
    }
    if (Ed()->mode == ED_PLAY) {
        PlayOverlay();
        return;
    }
    asset_ui::Frame();
    MenuBar();
    if (asset_ui::AnimationShown()) {     // a screen of its own: the level's windows and scene wait under it
        asset_ui::AnimationWindow();
        console::Panel();
        StatusBar();
        hangar_ui::Dialogs();
        Popups();
        if (s_ui.showDemo)
            ImGui::ShowDemoWindow(&s_ui.showDemo);
        return;
    }
    if (hangar_ui::Shown()) {
        hangar_ui::Window();
        console::Panel();
        StatusBar();
        hangar_ui::Dialogs();
        Popups();
        if (s_ui.showDemo)
            ImGui::ShowDemoWindow(&s_ui.showDemo);
        return;
    }
    Dockspace();
    Toolbar();
    Hierarchy();
    Inspector();
    asset_ui::ProjectWindow();
    console::Window();
    StatusBar();
    hangar_ui::Dialogs();
    Shortcuts();
    Popups();
    if (Ed()->level >= 0 && editor_Editing())
        Scene(dt);
    if (s_ui.showDemo)
        ImGui::ShowDemoWindow(&s_ui.showDemo);
}
