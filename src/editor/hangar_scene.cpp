// RE_EDITOR: the hangar for the editor (see hangar_scene.h).
#include <math.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <thread>

#include "editor/hangar_scene.h"

extern "C" int mods_IsOff(const char* name);    // re/mods.c: switched off on the game's mods page

namespace hangar {

namespace {

const float kDeg = 57.29578f;

V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 Cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
V3 Norm(V3 a) { const float l = sqrtf(Dot(a, a)); return l > 1e-9f ? a * (1 / l) : V3{0, 0, 1}; }
V3 Lerp(V3 a, V3 b, float t) { return a * (1 - t) + b * t; }
V3 Of(const float* f) { return {f[0], f[1], f[2]}; }

// Math_SmoothStep
float Smooth(float t)
{
    t = std::max(0.0f, std::min(1.0f, t));
    return t > 0.5f ? 1 - (1 - t) * (1 - t) * 2 : 2 * t * t;
}

Mat Mul(const Mat& a, const Mat& b)
{
    Mat r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            r.m[i * 3 + j] = a.m[i * 3] * b.m[j] + a.m[i * 3 + 1] * b.m[3 + j] + a.m[i * 3 + 2] * b.m[6 + j];
    return r;
}
V3 Turn(const Mat& m, V3 v)
{
    return {m.m[0] * v.x + m.m[1] * v.y + m.m[2] * v.z, m.m[3] * v.x + m.m[4] * v.y + m.m[5] * v.z, m.m[6] * v.x + m.m[7] * v.y + m.m[8] * v.z};
}
Mat RotX(float d) { const float s = sinf(d / kDeg), c = cosf(d / kDeg); return {{1, 0, 0, 0, c, -s, 0, s, c}}; }
Mat RotY(float d) { const float s = sinf(d / kDeg), c = cosf(d / kDeg); return {{c, 0, s, 0, 1, 0, -s, 0, c}}; }
Mat RotZ(float d) { const float s = sinf(d / kDeg), c = cosf(d / kDeg); return {{c, -s, 0, s, c, 0, 0, 0, 1}}; }
Mat Scale(float k) { return {{k, 0, 0, 0, k, 0, 0, 0, k}}; }

uint32_t U32(const std::vector<uint8_t>& b, size_t o)
{
    return o + 4 <= b.size() ? b[o] | b[o + 1] << 8 | b[o + 2] << 16 | (uint32_t)b[o + 3] << 24 : 0;
}
float F32(const std::vector<uint8_t>& b, size_t o)
{
    const uint32_t u = U32(b, o);
    float f;
    memcpy(&f, &u, 4);
    return f;
}
V3 Vec(const std::vector<uint8_t>& b, size_t o) { return {F32(b, o), F32(b, o + 4), F32(b, o + 8)}; }

int FindModel(const assets::Package* pk, const std::string& name)
{
    for (size_t i = 0; i < pk->models.size(); i++)
        if (pk->models[i].name == name)
            return (int)i;
    return -1;
}

// Where the hangar's own models are (Hangar_Init).
const char* const kPackages[] = {"frontend/hangar/hangar", "pl_crafts/snowspeeder", "pl_crafts/falcon", "pl_crafts/vwing", "pl_crafts/xwing",
                                 "pl_crafts/ywing", "imp_stuff/tieinter", "pl_crafts/awing", "pl_crafts/koelsch", "koelsch", "reb_stuff/r_pilot"};

} // namespace

V3 Route::At(float t) const
{
    if (Empty() || times.size() < 2)
        return origin;
    size_t i = 1;
    while (i + 1 < times.size() && i + 3 < keys.size() && times[i] <= t)
        i++;
    const float a = std::max(0.0f, std::min(1.0f, (t - times[i - 1]) / (times[i] - times[i - 1])));
    const V3 *p = &keys[i - 1];
    const float a2 = a * a, a3 = a2 * a;
    return origin + (p[1] * 2 + (p[2] - p[0]) * a + (p[0] * 2 - p[1] * 5 + p[2] * 4 - p[3]) * a2 + (p[1] * 3 - p[0] - p[2] * 3 + p[3]) * a3) * 0.5f;
}

void LookAlong(const Route& r, float t, float lean, V3& pos, V3& angles)
{
    const float was = angles.y;
    t = t * 0.999f + 0.001f;
    pos = r.At(t);
    const V3 d = pos - r.At(t - 0.0009f);
    angles.y = atan2f(d.x, d.z) * kDeg;
    angles.x = atan2f(-d.y, sqrtf(d.x * d.x + d.z * d.z)) * kDeg;
    float turn = angles.y - was;
    if (turn > 180)
        turn -= 360;
    if (turn < -180)
        turn += 360;
    angles.z = (turn * lean + angles.z) * 0.9375f;
}

// ---- the scene ----

void Scene::Load()
{
    if (!places.empty())
        return;
    places.resize((size_t)edhangar_NumPlaces());
    for (int i = 1; i < (int)places.size(); i++)
        edhangar_Place(i, &places[(size_t)i]);
    onPlace.assign(places.size(), -1);
    std::vector<uint8_t> b;
    if (!assets::ReadPath("frontend/hangar/dat", b) && !assets::ReadPath("frontend/hangar", b)) {
        error = "The game's data has no hangar.";
        return;
    }
    std::map<std::string, Route> routes;
    for (int kind = 0; kind < 8; kind++) {
        const uint32_t count = U32(b, (size_t)kind * 8), table = U32(b, (size_t)kind * 8 + 4);
        for (uint32_t i = 0; i < count && i < 4096; i++) {
            const size_t r = table + (size_t)U32(b, table + (size_t)i * 4);
            if (r + 0x2c > b.size() || !U32(b, r + 0xc))
                continue;
            std::string name;
            for (size_t c = r + U32(b, r + 0xc); c < b.size() && b[c]; c++)
                name.push_back((char)b[c]);
            if (kind == 3) {
                Route p;
                const uint32_t keys = U32(b, r + 0x1c);
                const size_t at = r + U32(b, r + 0x20);
                if (keys < 4 || keys > 1000 || at + keys * 16 > b.size() + 8)
                    continue;
                for (uint32_t k = 0; k < keys; k++)
                    p.keys.push_back(Vec(b, at + k * 12));
                for (uint32_t k = 0; k + 2 < keys; k++)
                    p.times.push_back(F32(b, at + keys * 12 + k * 4));
                p.origin = Vec(b, r + 0x10);
                p.seconds = F32(b, r + 0x40);
                p.lean = F32(b, r + 0x44);
                routes[name] = p;
            } else if (name.compare(0, 9, "camwatch_") == 0 && name[9] >= '0' && name[9] < '9') {
                watch[name[9] - '0'] = Vec(b, r + 0x10);
            } else if (kind == 0) {
                Thing t;
                t.name = name;
                t.model = name.substr(0, name.find_first_of("#*"));
                t.pos = Vec(b, r + 0x10);
                t.rot = Vec(b, r + 0x1c);
                t.scale = F32(b, r + 0x28);
                room.push_back(t);
            }
        }
    }
    for (int i = 0; i < 6; i++)
        cam[i] = routes["camroute_" + std::to_string(i)];
    if (cam[0].Empty() || cam[1].Empty())
        error = "The hangar's level has no way for the camera.";
    // the game's ships out of the room to their places; those that walk to the walkers
    for (size_t i = room.size(); i-- > 0;) {
        const Thing t = room[i];
        const std::map<std::string, Route>::iterator w = routes.find(t.name + "_route");
        int place = 0;
        for (int p = 1; p < (int)places.size(); p++)
            if (t.name == places[(size_t)p].actor)
                place = p;
        if (place) {
            Ship s;
            static const char* const titles[9] = {"", "SNOWSPEEDER", "X-WING", "A-WING", "Y-WING", "V-WING", "MILLENNIUM FALCON", "TIE INTERCEPTOR",
                                                  "NABOO STARFIGHTER"};
            s.place = place;
            s.like = places[(size_t)place].like;
            s.title = titles[s.like];
            s.scale = t.scale;
            s.tieView = s.like == 7;
            for (const char* pk : kPackages)
                if (s.model < 0 && assets::FindFile(std::string(pk) + "_HOB")) {
                    s.pkg = assets::GetPackage(pk);
                    s.model = FindModel(s.pkg, t.model);
                }
            if (w != routes.end())
                s.way = w->second;
            ships.push_back(s);
        } else if (w != routes.end()) {
            walkers.push_back(t);
            walks.push_back(w->second);
        }
        if (place || w != routes.end())
            room.erase(room.begin() + (long)i);
    }
    std::sort(ships.begin(), ships.end(), [](const Ship& a, const Ship& b) { return a.place < b.place; });
    SetLevel(level);
}

void Scene::SetLevel(int l)
{
    level = l;
    const char* name = "";
    edhangar_Sky(l, &name, &planetScale, &outRight);
    planet = name;
}

void Scene::LoadMods()
{
    std::map<std::string, std::string> edited;
    for (const Mod& m : mods)
        if (m.text != m.saved)
            edited[m.folder] = m.text;
    mods.clear();
    for (const std::string& folder : assets::ModFolders()) {
        std::vector<uint8_t> b;
        if (mods.size() == ED_SHIPS_MAX || !assets::ReadPath("mods/" + folder + "/ship.ini", b))
            continue;
        Mod m;
        m.folder = folder;
        m.text = m.saved = std::string(b.begin(), b.end());
        if (edited.count(folder))
            m.text = edited[folder];
        m.off = mods_IsOff(folder.c_str()) != 0;
        mods.push_back(std::move(m));
    }
    for (int i = 0; i < ED_SHIPS_MAX; i++)          // the slots are others now
        ReadScript(i);
    for (int i = 0; i < (int)mods.size(); i++)
        ReadMod(i);
    Place();
}

void Scene::ReadScript(int i)
{
    std::vector<uint8_t> lua;
    const bool there = i < (int)mods.size() && assets::ReadPath("mods/" + mods[(size_t)i].folder + "/ship.lua", lua);
    if (i < (int)mods.size())
        mods[(size_t)i].hasScript = there;
    lua.push_back(0);
    edship_SetScript(i, there ? mods[(size_t)i].folder.c_str() : "", there ? (const char*)lua.data() : nullptr, (uint32_t)lua.size() - 1);
}

void Scene::Begin() const
{
    for (int i = 0; i < (int)mods.size(); i++)
        edship_BeginScript(i);
}

void Scene::ReadMod(int i)
{
    Mod& m = mods[(size_t)i];
    const std::string folder = "mods\\" + m.folder;
    EdShip first;
    // the package's name comes from the text, so it is read twice: without the model, then with it
    edship_Read(i, folder.c_str(), m.text.c_str(), (uint32_t)m.text.size(), nullptr, 0, &first);
    std::string pkg = first.package;
    std::replace(pkg.begin(), pkg.end(), '\\', '/');
    std::vector<uint8_t> hob, hmt;
    m.package.clear();
    // its own, the game's (assets reads that for a file that the folder has not), or another mod's: all are loaded together
    if (!pkg.empty()) {
        std::vector<std::string> folders = {m.folder};
        for (const std::string& f : assets::ModFolders())
            if (f != m.folder)
                folders.push_back(f);
        for (const std::string& f : folders) {
            const std::string path = "mods/" + f + "/data/" + pkg;
            if (assets::ReadPath(path + "_HOB", hob) && assets::ReadPath(path + "_HMT", hmt)) {
                m.package = path;
                break;
            }
        }
    }
    const bool there = !m.package.empty();
    edship_Read(i, folder.c_str(), m.text.c_str(), (uint32_t)m.text.size(), there ? hob.data() : nullptr, there ? (uint32_t)hob.size() : 0, &m.ship);
}

void Scene::Place()
{
    ships.erase(std::remove_if(ships.begin(), ships.end(), [](const Ship& s) { return s.mod >= 0; }), ships.end());
    std::vector<EdFit> fit(mods.size() + 1);
    edship_Fit((int)mods.size(), fit.data());
    for (size_t i = 0; i < mods.size(); i++) {
        Mod& m = mods[i];
        m.fit = fit[i];
        if (m.package.empty())
            continue;
        Ship s;
        s.pkg = assets::GetPackage(m.package);
        s.model = FindModel(s.pkg, m.ship.model);
        if (s.model < 0)
            continue;
        s.title = m.ship.title;
        s.mod = (int)i;
        s.place = fit[i].place;
        s.scale = fit[i].scale;
        s.reach = m.ship.reach * fit[i].scale;
        ships.push_back(s);
    }
    for (Ship& s : ships) {
        const EdPlace& p = places[(size_t)s.place];
        const Ship* game = nullptr;
        for (const Ship& g : ships)
            if (g.mod < 0 && g.place == s.place && p.actor[0])
                game = &g;
        s.like = p.like;
        const float y = s.mod >= 0 ? mods[(size_t)s.mod].fit.y : 28.4f;
        if (game && game != &s) {               // the game's ship comes first in the list: its rest is known
            s.way = game->way;
            s.way.origin.y += y - game->rest.y;
        } else if (!game) {
            s.way = Route();
            for (const float* k : p.keys)
                s.way.keys.push_back(Of(k));
            s.way.times.assign(p.times, p.times + 4);
            s.way.origin = {0, y, 0};
            s.way.seconds = p.seconds;
            s.way.lean = 0.2f;
        }
        s.tieView = s.like == 7;
        s.turn = V3();
        LookAlong(s.way, 0, 0, s.rest, s.turn);
        s.turn.z = 0;
        if (s.pkg && s.model >= 0 && s.reach == 0) {
            const assets::Model& m = s.pkg->models[(size_t)s.model];
            s.reach = std::max({-m.lo[0], m.hi[0], -m.lo[2], m.hi[2]}) * s.scale;
        }
    }
    for (int p = 1; p < (int)places.size(); p++) {
        const std::vector<int> on = ShipsOn(p);
        if (std::find(on.begin(), on.end(), onPlace[(size_t)p]) == on.end())
            onPlace[(size_t)p] = on.empty() ? -1 : on[0];
    }
}

std::vector<int> Scene::ShipsOn(int place) const
{
    std::vector<int> out;
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 0; i < ships.size(); i++)
            if (ships[i].place == place && (ships[i].mod < 0) == (pass == 0))
                out.push_back((int)i);
    return out;
}

V3 Scene::PlacePos(int place) const
{
    for (const Ship& s : ships)
        if (s.place == place)
            return {s.rest.x, FLOOR, s.rest.z};
    const EdPlace& p = places[(size_t)place];
    return {p.keys[1][0], FLOOR, p.keys[1][2]};
}

int Scene::ShipOfMod(const std::string& folder) const
{
    for (size_t i = 0; i < ships.size(); i++)
        if (ships[i].mod >= 0 && mods[(size_t)ships[i].mod].folder == folder)
            return (int)i;
    return -1;
}

static Instance ShipInstance(const Ship& s, V3 pos, V3 turn)
{
    Instance in;
    in.pkg = s.pkg;
    in.model = s.model;
    in.turn = Mul(RotY(turn.y), Mul(RotX(turn.x), Mul(RotZ(turn.z), Scale(s.scale))));
    in.pos = pos;
    in.lit = true;
    return in;
}

// Roughly as the game's, on the floor. fit: of a mod's ship.
static Instance ShadowInstance(const Ship& s, const EdFit* fit, V3 pos, V3 turn)
{
    static assets::Package pkg;         // a square with a round dark patch, 1 x 1
    if (pkg.models.empty()) {
        assets::Image im;
        im.w = im.h = 64;
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) {
                const float dx = (x - 31.5f) / 32, dy = (y - 31.5f) / 32, d = sqrtf(dx * dx + dy * dy);
                const uint8_t a = (uint8_t)(255 * Smooth(std::max(0.0f, 1 - d) * 1.6f));
                for (int k = 0; k < 4; k++)
                    im.rgba.push_back(k < 3 ? 0 : a);
            }
        assets::Batch b;
        b.texture = 0;
        b.cull = false;
        b.translucent = true;
        for (int i : {0, 1, 2, 0, 2, 3}) {
            const float u = i == 1 || i == 2 ? 1.0f : 0.0f, v = i >= 2 ? 1.0f : 0.0f;
            b.verts.push_back({{u - 0.5f, 0, v - 0.5f}, {u, v}, {0, 0, 0, 150}});
        }
        assets::Model m;
        m.name = "shadow";
        m.batches.push_back(b);
        pkg.textures.push_back(im);
        pkg.models.push_back(m);
    }
    float w = s.reach * 2, l = s.reach * 2;
    if (fit) {
        w = fit->shadow[0] * 1.3f;          // the game's picture has less of an edge
        l = fit->shadow[1] * 1.3f;
    } else if (s.pkg && s.model >= 0) {
        const assets::Model& m = s.pkg->models[(size_t)s.model];
        w = (m.hi[0] - m.lo[0]) * s.scale * 1.1f;
        l = (m.hi[2] - m.lo[2]) * s.scale * 1.1f;
    }
    Instance in;
    in.pkg = &pkg;
    in.model = 0;
    in.turn = Mul(RotY(turn.y), {{w, 0, 0, 0, 1, 0, 0, 0, l}});
    in.pos = {pos.x, FLOOR - 0.03f, pos.z};
    return in;
}

// How far the engines burn, as SetThrust does it (craft/scripted_ship.c): the quads of eng_a are halos, those of eng_b flames, whose first
// two corners are at the engine. The reader makes two triangles of a quad: its corners 0 1 2 and 0 2 3.
static void Burn(assets::Model& m, float thrust)
{
    int halo = -1, flame = -1;
    for (size_t i = 0; i < m.bones.size(); i++) {
        if (m.bones[i].name == "eng_a")
            halo = (int)i;
        if (m.bones[i].name == "eng_b")
            flame = (int)i;
    }
    for (assets::Batch& b : m.batches)
        for (size_t i = 0; i + 5 < b.verts.size(); i += 3) {
            const int node = b.verts[i].node;
            if (node != halo && node != flame)
                continue;
            const float size = thrust <= 0 ? 0 : node == halo ? 0.6f + 0.4f * thrust : thrust;
            float q[4][3];
            for (int k = 0; k < 4; k++)
                memcpy(q[k], b.verts[i + (size_t)(k < 3 ? k : 5)].local, sizeof q[k]);
            for (int k = 0; k < 6; k++) {
                const int corner = k < 3 ? k : k == 3 ? 0 : k - 2;
                for (int c = 0; c < 3; c++) {
                    const float from = node == halo ? (q[0][c] + q[2][c]) * 0.5f : q[corner == 3 ? 0 : corner == 2 ? 1 : corner][c];
                    b.verts[i + (size_t)k].local[c] = from + (q[corner][c] - from) * size;
                }
            }
            i += 3;
        }
}

bool Scene::Pose(const Ship& s, V3 pos, float out, EdPose& pose) const
{
    return s.mod >= 0 && edship_Pose(s.mod, out, s.scale, pos.y, &pose);
}

void Scene::ShipInstances(const Ship& s, V3 pos, V3 turn, const EdPose* script, bool shadow, std::vector<Instance>& to) const
{
    EdPose pose = {};
    pose.shadow[0] = pose.shadow[1] = 1;
    if (script)
        pose = *script;
    Instance in = ShipInstance(s, {pos.x, pos.y + pose.lift, pos.z}, turn);
    in.ship = (int)(&s - ships.data());
    if (script && in.pkg && in.model >= 0) {
        // the script's turn comes before the ship's own
        in.turn = Mul(RotY(turn.y), Mul(RotX(turn.x), Mul(RotZ(turn.z), Mul(RotY(pose.turn), Mul(RotX(pose.tilt), Scale(s.scale))))));
        assets::Model m = in.pkg->models[(size_t)in.model];
        if (pose.thrust >= 0)
            Burn(m, pose.thrust);
        std::vector<assets::PartTurn> parts;
        for (int i = 0; i < pose.parts; i++)
            parts.push_back({pose.part[i].name, {pose.part[i].turn[0], pose.part[i].turn[1], pose.part[i].turn[2]}});
        in.posed = std::make_shared<const assets::Model>(assets::TurnParts(m, parts));
    }
    to.push_back(in);
    if (shadow) {
        Instance dark = ShadowInstance(s, s.mod >= 0 ? &mods[(size_t)s.mod].fit : nullptr, pos, turn);
        dark.turn = Mul(RotY(turn.y + pose.turn), Mul(RotY(-turn.y), Mul(dark.turn, {{pose.shadow[0], 0, 0, 0, 1, 0, 0, 0, pose.shadow[1]}})));
        to.push_back(dark);
    }
}

void Scene::ShipShadow(const Ship& s, V3 pos, V3 turn, const EdPose* pose, std::vector<Instance>& to) const
{
    const EdPlace& p = places[(size_t)s.place];
    const float* size = s.mod >= 0 ? mods[(size_t)s.mod].fit.shadow : p.shadow;
    Instance in;
    in.shadow = s.mod >= 0 ? mods[(size_t)s.mod].fit.shape : p.shape;
    in.alpha = std::max(0.0f, std::min(255.0f, (pos.y - 26) / 3.35f * 128 + 130));
    in.turn = Mul(RotY(turn.y + 180 + (pose ? pose->turn : 0)),
                  Mul(RotZ(-turn.z), {{size[0] * (pose ? pose->shadow[0] : 1), 0, 0, 0, 1, 0, 0, 0, size[1] * (pose ? pose->shadow[1] : 1)}}));
    in.pos = {pos.x, FLOOR, pos.z};
    to.push_back(in);
}

void Scene::RoomShadows(const std::vector<Instance>& room, std::vector<Instance>& to) const
{
    static const struct { const char* model; float size; int shape; } kinds[] = {{"r2d2", 2.5f, 10}, {"gt_rprun", 0.35f, 10}, {"platform", 1, 11}};
    std::vector<Instance> out;
    for (const Instance& r : room)
        for (const auto& k : kinds)
            if (r.pkg && r.ship < 0 && r.pkg->models[(size_t)r.model].name == k.model) {
                const assets::Model& m = r.pkg->models[(size_t)r.model];
                Instance in;
                in.shadow = k.shape;
                const float yaw = atan2f(r.turn.m[2], r.turn.m[8]) * kDeg;
                in.turn = Mul(RotY(yaw), {{(m.hi[0] - m.lo[0]) * k.size, 0, 0, 0, 1, 0, 0, 0, (m.hi[2] - m.lo[2]) * k.size}});
                in.pos = {r.pos.x, FLOOR, r.pos.z};
                out.push_back(in);
            }
    to.insert(to.end(), out.begin(), out.end());
}

void Scene::Instances(float seconds, std::vector<Instance>& out) const
{
    static std::map<std::string, std::pair<const assets::Package*, int>> found;
    auto add = [&](const std::string& name, const Mat& turn, V3 pos) {
        auto it = found.find(name);
        if (it == found.end()) {
            std::pair<const assets::Package*, int> f = {nullptr, -1};
            std::vector<std::string> packages(std::begin(kPackages), std::end(kPackages));
            if (name == planet)
                packages.push_back("frontend/" + name + "/" + name);
            for (const std::string& pk : packages)
                if (f.second < 0 && assets::FindFile(pk + "_HOB")) {
                    f.first = assets::GetPackage(pk);
                    f.second = FindModel(f.first, name);
                }
            it = found.emplace(name, f).first;
        }
        if (it->second.second < 0)
            return;
        Instance in;
        in.pkg = it->second.first;
        in.model = it->second.second;
        in.turn = turn;
        in.pos = pos;
        // Hangar_Init: the order of those that are drawn first
        static const char* const first[] = {"hangar_pc", "floor_fl", "floor_fr", "floor_bl", "floor_br", "ceiling", "stars"};
        for (int i = 0; i < 7; i++)
            if (name == first[i]) {
                in.layer = Instance::FIRST;
                in.order = i;
            }
        if (name == planet || name == "transport")
            in.layer = Instance::FAR;
        out.push_back(in);
    };
    for (const Thing& t : room)
        if (t.name != "planet")
            add(t.model, Mul(RotZ(t.rot.z), Mul(RotY(t.rot.y), Mul(RotX(t.rot.x), Scale(t.scale)))), t.pos);
    if (!planet.empty())
        add(planet, Scale(planetScale), {outRight ? 18.0f : -18.0f, 22, 55});
    for (size_t i = 0; i < walkers.size(); i++) {
        V3 pos, turn;
        LookAlong(walks[i], walks[i].seconds > 0 ? fmodf(seconds / walks[i].seconds, 1) : 0, 0, pos, turn);
        add(walkers[i].model, Mul(RotY(turn.y), Mul(RotX(turn.x), Scale(walkers[i].scale))), pos);
    }
}

// ---- the camera ----

V3 Director::RoundPos(const Scene& s) const { return s.cam[0].At(pos); }
V3 Director::RoundTarget(const Scene& s) const { return s.cam[1].At(target); }

void Director::Start(const Scene& s, int p)
{
    *this = Director();
    view.assign(s.places.size(), 0);
    place = p;
    const EdPlace& at = s.places[(size_t)p];
    if (at.behindFalcon) {
        for (const EdPlace& f : s.places)
            if (f.like == 6 && f.actor && f.actor[0]) {
                pos = f.tab;
                target = f.tabTarget;
            }
        backPos = RoundPos(s);
        backTarget = RoundTarget(s);
        state = AT_TIES;
        detour = 1;
        row = p;
        TieWay(s, -1);
        cam.eye = at.offRound ? Of(at.camPos) : s.cam[4].At(1);
        cam.target = at.offRound ? Of(at.camTarget) : s.cam[5].At(1);
        return;
    }
    pos = at.tab;
    target = at.tabTarget;
    view[(size_t)p] = at.offRound ? 1.0f : 0.0f;
    cam.eye = at.offRound ? Of(at.camPos) : RoundPos(s);
    cam.target = at.offRound ? Of(at.camTarget) : RoundTarget(s);
}

void Director::Go(const Scene& s, int p)
{
    if (view.empty() || ship >= 0)
        Start(s, p);
    place = p;
}

void Director::TakeOff(const Scene& s, int which)
{
    if (view.empty())
        Start(s, s.ships[(size_t)which].place);
    ship = which;
    const Ship& sh = s.ships[(size_t)which];
    place = sh.place;
    way = sh.way;
    startY = way.origin.y;
    shipPos = sh.rest;
    shipTurn = sh.turn;
    flyT = routePos = progress = 0;
    From();
    state = FLY_OUT;
}

// Hangar_UpdateCamera: the place in 7.5 s, what is looked at in 5.
bool Director::Blend(V3 toPos, V3 toTarget, float dt)
{
    blend = std::min(1.0f, blend + dt / 7.5f);
    targetBlend = std::min(1.0f, targetBlend + dt / 5);
    cam.eye = Lerp(fromPos, toPos, Smooth(blend));
    cam.target = Lerp(fromTarget, toTarget, Smooth(targetBlend));
    return blend >= 1 && targetBlend >= 1;
}

// Hangar_EaseVelocity, and the step that follows from it
static void Ease(float& cur, float tab, float& vel, float cap, float stepCap, float dt)
{
    float dir = tab - cur, dist = fabsf(dir);
    if (dist > 0.5f) {
        dir = -dir;
        dist = 1 - dist;
    }
    if (dist < 0.0002f) {
        cur = tab;
        vel = 0;
        return;
    }
    const float want = std::min(cap, dist + 0.005f) * (dir >= 0 ? 1.0f : -1.0f), gap = fabsf(want - vel);
    const float step = gap > stepCap ? stepCap : gap / 2;
    vel += vel < want ? step : -step;
    // not past it: the steps here are not the game's to the bit
    const float move = vel * dt;
    if (fabsf(move) >= dist && move * dir > 0) {
        cur = tab;
        vel = 0;
        return;
    }
    cur += move;
    if (cur < 0)
        cur += 1;
    if (cur >= 1)
        cur -= 1;
}

// Hangar_TieWay
void Director::TieWay(const Scene& s, float dt)
{
    const float t = Smooth(detour);
    TiePos = s.cam[4].At(t);
    TieTarget = s.cam[5].At(t);
    const V3 endPos = s.cam[4].At(1), endTarget = s.cam[5].At(1);
    rowWay.resize(s.places.size(), 0);
    V3 bendPos, bendTarget;
    for (size_t p = 1; p < s.places.size(); p++) {
        const bool chosen = (int)p == row;
        rowWay[p] = dt < 0 ? (float)chosen : std::max(0.0f, std::min(1.0f, rowWay[p] + (chosen ? dt : -dt) / 2.2f));
        if (!s.places[p].behindFalcon || !s.places[p].offRound)
            continue;
        bendPos = bendPos + (Of(s.places[p].camPos) - endPos) * (t * Smooth(rowWay[p]));
        bendTarget = bendTarget + (Of(s.places[p].camTarget) - endTarget) * (t * Smooth(rowWay[p]));
    }
    TiePos = TiePos + bendPos;
    TieTarget = TieTarget + bendTarget;
}

bool Director::Step(const Scene& s, float dt)
{
    if (view.empty())
        return false;
    const EdPlace& to = s.places[(size_t)place];
    const EdPlace* stop = &to;                  // on the way round: the TIEs are reached from the Falcon
    for (const EdPlace& f : s.places)
        if (to.behindFalcon && f.like == 6 && f.actor && f.actor[0])
            stop = &f;
    switch (state) {
    case ROUND: {
        Ease(pos, stop->tab, posVel, 0.13f, 0.004f, dt);
        Ease(target, stop->tabTarget, targetVel, 0.17f, 0.007f, dt);
        cam.eye = RoundPos(s);
        cam.target = RoundTarget(s);
        bool still = posVel == 0 && targetVel == 0;
        for (size_t p = 1; p < s.places.size(); p++) {          // Hangar_LeaveRound
            const bool chosen = (int)p == place && s.places[p].offRound && !to.behindFalcon;
            const float was = view[p];
            view[p] = std::max(0.0f, std::min(1.0f, view[p] + (chosen ? dt : -dt) / 2.2f));
            still &= view[p] == was;
            if (view[p] > 0) {
                cam.eye = Lerp(cam.eye, Of(s.places[p].camPos), Smooth(view[p]));
                cam.target = Lerp(cam.target, Of(s.places[p].camTarget), Smooth(view[p]));
            }
        }
        if (to.behindFalcon) {
            float d = fabsf(pos - stop->tab);
            if (d < 0.05f || d > 0.95f) {
                backPos = s.cam[0].At(stop->tab);
                backTarget = s.cam[1].At(stop->tabTarget);
                pos = stop->tab;
                target = stop->tabTarget;
                posVel = targetVel = detour = 0;
                From();
                row = place;
                TieWay(s, -1);
                state = TO_TIES;
            }
            return true;
        }
        return !still;
    }
    case TO_TIES:
        if (!to.behindFalcon) {
            state = FROM_TIES;
            return true;
        }
        row = place;
        if (!Blend(TiePos, TieTarget, dt * 3.5f))
            return true;
        TieWay(s, dt);
        detour = std::min(1.0f, detour + dt / 5);
        if (detour >= 1)
            state = AT_TIES;
        return true;
    case AT_TIES: {
        if (!to.behindFalcon) {
            state = FROM_TIES;
            return true;
        }
        if (row != place) {
            row = place;
            From();
            TieWay(s, -1);
        }
        const bool still = Blend(TiePos, TieTarget, dt * 3.5f) && rowWay[(size_t)row] >= 1;
        if (blend >= 1 && targetBlend >= 1)
            TieWay(s, dt);
        const V3 a = cam.eye - TiePos, b = cam.target - TieTarget;
        return !still || Dot(a, a) + Dot(b, b) > 0;
    }
    case FROM_TIES:
        if (to.behindFalcon && detour > 0) {    // the other way again
            row = place;
            state = TO_TIES;
            return true;
        }
        if (detour > 0) {
            if (Blend(TiePos, TieTarget, dt * 3.5f)) {
                TieWay(s, dt);
                detour -= dt / 5;
                if (detour <= 0) {
                    detour = 0;
                    From();
                }
            }
        } else if (Blend(backPos, backTarget, dt * 3.5f)) {
            state = ROUND;
        }
        return true;
    case FLY_OUT: {
        const Ship& sh = s.ships[(size_t)ship];
        const float at = way.seconds > 0 ? routePos / way.seconds : 1;
        flyPos = sh.tieView ? Lerp(s.watch[6], s.watch[8], Smooth(at)) : s.watch[(size_t)std::max(1, std::min(8, sh.like)) - 1];
        Blend(flyPos, shipPos, dt);
        flyT = std::min(1.0f, flyT + dt / 3.4953814f);
        way.origin.y = Smooth(1 - flyT) * (startY - 26) + 26;
        if (way.origin.y < 26.5f)
            routePos += dt * 4.5f;
        const float t = way.seconds > 0 ? routePos / way.seconds : 1;
        const V3 rest = shipPos;
        const float pitch = shipTurn.x;
        LookAlong(way, t > 1 ? 1 : Smooth(t), way.lean, shipPos, shipTurn);
        if (routePos <= 0) {                    // it lifts off: only its height changes
            shipPos.x = rest.x;
            shipPos.z = rest.z;
            shipTurn = {pitch * Smooth(1 - flyT), sh.turn.y, 0};
        }
        progress = 0.2f * flyT + 0.5f * std::min(1.0f, t);
        if (t < 1)
            return true;
        way = s.cam[s.outRight ? 3 : 2];
        turnPos = shipPos;
        turnRot = shipTurn;
        flyT = 0;
        state = FLY_TURN;
        return true;
    }
    case FLY_TURN: {
        flyT = std::min(1.0f, flyT + dt * s.places[(size_t)s.ships[(size_t)ship].place].turnRate);
        V3 p, r;
        LookAlong(way, 0, 0, p, r);
        r.z = 0;
        if (turnRot.y - r.y > 180)
            turnRot.y -= 360;
        if (turnRot.y - r.y < -180)
            turnRot.y += 360;
        shipPos = Lerp(turnPos, p, Smooth(flyT));
        shipTurn = Lerp(turnRot, r, Smooth(flyT));
        cam.target = shipPos;
        progress = 0.7f + 0.1f * flyT;
        if (flyT >= 1) {
            flyT = 0;
            state = FLY_AWAY;
        }
        return true;
    }
    case FLY_AWAY:
        flyT = std::min(1.0f, flyT + dt / 4.2129f);
        cam.eye = flyPos + V3{0, Smooth(flyT), Smooth(flyT)};
        cam.target = shipPos;
        LookAlong(way, Smooth(flyT / 2) * 2, way.lean, shipPos, shipTurn);
        progress = 0.8f + 0.2f * flyT;
        return flyT < 1;
    }
    return false;
}

// ---- the picture ----

namespace {

struct View {
    V3 eye, right, down, fwd;
    float focal, cx, cy;
};

View MakeView(const Camera& c, int w, int h)
{
    View v;
    v.eye = c.eye;
    v.fwd = Norm(c.target - c.eye);
    V3 r = {v.fwd.z, 0, -v.fwd.x};
    v.right = Dot(r, r) > 1e-10f ? Norm(r) : V3{1, 0, 0};
    v.down = Cross(v.fwd, v.right);
    if (c.roll != 0) {
        const float s = sinf(c.roll / kDeg), k = cosf(c.roll / kDeg);
        const V3 a = v.right, b = v.down;
        v.right = a * k + b * s;
        v.down = b * k - a * s;
    }
    v.focal = h * 0.5f / tanf(c.fov * 0.5f / kDeg);
    v.cx = w * 0.5f;
    v.cy = h * 0.5f;
    return v;
}

struct Corner { float x, y, iz, u, v, c[4]; };     // u, v and the colour times iz
struct Tri {
    Corner p[3];
    const assets::Image* tex;
    bool clear;
    float far;                  // for the order of those that are seen through
};
struct Point { V3 v; float uv[2], c[4]; };

const float kNear = 0.12f;

template <class F>
void Rows(int h, const F& f)
{
    const int n = std::max(1, std::min(16, (int)std::thread::hardware_concurrency()));
    if (n == 1 || h < 64) {
        f(0, h);
        return;
    }
    // narrow strips dealt out in turn, as the work is not spread evenly over the picture
    const int strip = 16;
    std::vector<std::thread> t;
    for (int i = 0; i < n; i++)
        t.emplace_back([&, i] {
            for (int y = i * strip; y < h; y += n * strip)
                f(y, std::min(h, y + strip));
        });
    for (std::thread& x : t)
        x.join();
}

} // namespace

bool Project(const Camera& cam, int w, int h, V3 p, float& x, float& y, float& depth)
{
    const View v = MakeView(cam, w, h);
    const V3 d = p - v.eye;
    depth = Dot(d, v.fwd);
    if (depth < kNear)
        return false;
    x = v.cx + Dot(d, v.right) * v.focal / depth;
    y = v.cy + Dot(d, v.down) * v.focal / depth;
    return true;
}

void Draw(const std::vector<Instance>& things, const Camera& cam, int w, int h, uint32_t background, std::vector<uint8_t>& out,
          std::vector<float>* depthOut)
{
    const View view = MakeView(cam, w, h);
    std::vector<Tri> tris;
    const V3 light = Norm({0.35f, -1, 0.25f});              // towards it
    for (const Instance& in : things) {
        if (!in.pkg || in.model < 0)
            continue;
        const assets::Model& m = in.posed ? *in.posed : in.pkg->models[(size_t)in.model];
        for (const assets::Batch& b : m.batches) {
            const assets::Image* tex = b.texture >= 0 ? &in.pkg->textures[(size_t)b.texture] : nullptr;
            for (size_t i = 0; i + 2 < b.verts.size(); i += 3) {
                Point p[4];
                V3 world[3];
                for (int k = 0; k < 3; k++) {
                    const assets::Vertex& v = b.verts[i + (size_t)k];
                    world[k] = Turn(in.turn, {v.pos[0], -v.pos[1], v.pos[2]}) + in.pos;
                    const V3 d = world[k] - view.eye;
                    p[k].v = {Dot(d, view.right), Dot(d, view.down), Dot(d, view.fwd)};
                    p[k].uv[0] = v.uv[0];
                    p[k].uv[1] = v.uv[1];
                    for (int c = 0; c < 4; c++)
                        p[k].c[c] = v.rgba[c] / 255.0f;
                }
                float shade = 1;
                if (in.lit) {
                    V3 n = Norm(Cross(world[1] - world[0], world[2] - world[0]));
                    if (Dot(n, world[0] - view.eye) > 0)
                        n = n * -1;
                    shade = 0.62f + 0.5f * std::max(0.0f, Dot(n, light));
                }
                // cut at the near plane
                int count = 3;
                if (p[0].v.z < kNear || p[1].v.z < kNear || p[2].v.z < kNear) {
                    Point o[4];
                    count = 0;
                    for (int k = 0; k < 3; k++) {
                        const Point &a = p[k], &c = p[(k + 1) % 3];
                        const bool ia = a.v.z >= kNear, ic = c.v.z >= kNear;
                        if (ia)
                            o[count++] = a;
                        if (ia != ic) {
                            const float t = (kNear - a.v.z) / (c.v.z - a.v.z);
                            Point q;
                            q.v = Lerp(a.v, c.v, t);
                            for (int j = 0; j < 2; j++)
                                q.uv[j] = a.uv[j] + (c.uv[j] - a.uv[j]) * t;
                            for (int j = 0; j < 4; j++)
                                q.c[j] = a.c[j] + (c.c[j] - a.c[j]) * t;
                            o[count++] = q;
                        }
                    }
                    for (int k = 0; k < count; k++)
                        p[k] = o[k];
                }
                for (int k = 1; k + 1 < count; k++) {
                    const Point* q[3] = {&p[0], &p[k], &p[k + 1]};
                    Tri t;
                    t.tex = tex;
                    t.clear = b.translucent;
                    t.far = q[0]->v.z + q[1]->v.z + q[2]->v.z;
                    for (int j = 0; j < 3; j++) {
                        Corner& c = t.p[j];
                        c.iz = 1 / q[j]->v.z;
                        c.x = view.cx + q[j]->v.x * view.focal * c.iz;
                        c.y = view.cy + q[j]->v.y * view.focal * c.iz;
                        c.u = q[j]->uv[0] * c.iz;
                        c.v = q[j]->uv[1] * c.iz;
                        for (int n = 0; n < 4; n++)
                            c.c[n] = q[j]->c[n] * (n < 3 ? shade : 1.0f) * c.iz;
                    }
                    const float x0 = std::min({t.p[0].x, t.p[1].x, t.p[2].x}), x1 = std::max({t.p[0].x, t.p[1].x, t.p[2].x});
                    const float y0 = std::min({t.p[0].y, t.p[1].y, t.p[2].y}), y1 = std::max({t.p[0].y, t.p[1].y, t.p[2].y});
                    if (x1 < 0 || y1 < 0 || x0 > w || y0 > h)
                        continue;
                    // the back of a face that has none
                    const float area = (t.p[1].x - t.p[0].x) * (t.p[2].y - t.p[0].y) - (t.p[2].x - t.p[0].x) * (t.p[1].y - t.p[0].y);
                    if (fabsf(area) < 1e-7f || (b.cull && area < 0))
                        continue;
                    tris.push_back(t);
                }
            }
        }
    }
    // the solid ones, then those that are seen through from the back to the front
    std::stable_sort(tris.begin(), tris.end(), [](const Tri& a, const Tri& b) {
        return a.clear != b.clear ? !a.clear : a.clear && a.far > b.far;
    });
    std::vector<float> own;
    std::vector<float>& depth = depthOut ? *depthOut : own;
    depth.assign((size_t)w * h, 0);                         // 1 / z
    out.resize((size_t)w * h * 4);
    Rows(h, [&](int top, int bottom) {
        for (size_t i = (size_t)top * w; i < (size_t)bottom * w; i++)
            memcpy(&out[i * 4], &background, 4);
        for (const Tri& t : tris) {
            const Corner *a = t.p, *b = t.p + 1, *c = t.p + 2;
            const int y0 = std::max(top, (int)floorf(std::min({a->y, b->y, c->y}))), y1 = std::min(bottom - 1, (int)ceilf(std::max({a->y, b->y, c->y})));
            if (y0 > y1)
                continue;
            const int x0 = std::max(0, (int)floorf(std::max(-1e6f, std::min({a->x, b->x, c->x}))));
            const int x1 = std::min(w - 1, (int)ceilf(std::min(1e6f, std::max({a->x, b->x, c->x}))));
            const float ia = 1 / ((b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y));
            const float d0 = -(c->y - b->y) * ia, d1 = -(a->y - c->y) * ia;    // the change from one pixel to the next
            for (int y = y0; y <= y1; y++) {
                const float py = y + 0.5f, px = x0 + 0.5f;
                float k0 = ((b->x - px) * (c->y - py) - (c->x - px) * (b->y - py)) * ia;
                float k1 = ((c->x - px) * (a->y - py) - (a->x - px) * (c->y - py)) * ia;
                float* dp = &depth[(size_t)y * w + x0];
                uint8_t* o = &out[((size_t)y * w + x0) * 4];
                for (int x = x0; x <= x1; x++, dp++, o += 4, k0 += d0, k1 += d1) {
                    const float k2 = 1 - k0 - k1;
                    if (k0 < 0 || k1 < 0 || k2 < 0)
                        continue;
                    const float iz = k0 * a->iz + k1 * b->iz + k2 * c->iz;
                    if (iz <= *dp)
                        continue;
                    const float z = 1 / iz;
                    float rgba[4];
                    for (int n = 0; n < 4; n++)
                        rgba[n] = (k0 * a->c[n] + k1 * b->c[n] + k2 * c->c[n]) * z;
                    if (t.tex) {
                        const float u = (k0 * a->u + k1 * b->u + k2 * c->u) * z, v = (k0 * a->v + k1 * b->v + k2 * c->v) * z;
                        const int tw = t.tex->w, th = t.tex->h;
                        int tx = (int)((u - floorf(u)) * tw), ty = (int)((v - floorf(v)) * th);
                        tx = std::min(tx, tw - 1);
                        ty = std::min(ty, th - 1);
                        const uint8_t* q = &t.tex->rgba[((size_t)ty * tw + tx) * 4];
                        if (!t.clear && q[3] < 128)
                            continue;
                        for (int n = 0; n < 3; n++)         // as RenderModel: half bright is the texture as it is
                            rgba[n] = std::min(1.0f, rgba[n] * 2) * q[n] / 255.0f;
                        rgba[3] *= q[3] / 255.0f;
                    }
                    if (t.clear) {
                        const float k = std::max(0.0f, std::min(1.0f, rgba[3]));
                        for (int n = 0; n < 3; n++)
                            o[n] = (uint8_t)(o[n] * (1 - k) + std::min(1.0f, rgba[n]) * 255 * k);
                    } else {
                        *dp = iz;
                        for (int n = 0; n < 3; n++)
                            o[n] = (uint8_t)(std::min(1.0f, rgba[n]) * 255);
                    }
                    o[3] = 255;
                }
            }
        }
    });
}

} // namespace hangar
