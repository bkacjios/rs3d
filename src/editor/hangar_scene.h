// RE_EDITOR: the hangar where the ships are chosen, for the editor's Hangar screen (hangar_ui.cpp): its room and paths from the level
// "frontend/hangar", the game's and the mods' ships at their places, the camera on its way round and a take-off, as Hangar_Draw
// (frontend/select_craft.c) moves them, and a picture of it all made on the CPU. Everything is in the game's space: y points down.
// Plain C++: Linux and Windows.
#ifndef EDITOR_HANGAR_SCENE_H
#define EDITOR_HANGAR_SCENE_H

#include <memory>
#include <string>
#include <vector>

#include "editor/asset_db.h"
#include "editor/hangar_info.h"

namespace hangar {

struct V3 { float x = 0, y = 0, z = 0; };

struct Route {                  // a spline through keys, as hal_SplineEval reads it, moved by origin
    std::vector<V3> keys;
    std::vector<float> times;
    V3 origin;
    float seconds = 0, lean = 0;
    bool Empty() const { return keys.size() < 4; }
    V3 At(float t) const;       // t 0..1
};

struct Thing {                  // something of the level
    std::string name, model;
    V3 pos, rot;
    float scale = 1;
};

// A turn: rows that a point is multiplied with (out = m v).
struct Mat { float m[9]; };

struct Instance {               // a model to be drawn
    const assets::Package* pkg = nullptr;
    int model = -1;
    Mat turn;                   // with the scale
    V3 pos;
    bool lit = false;           // light from above, for the ships; the room has its light in its colours
    int ship = -1;              // Scene::ships
    // for the game's renderer (hangar_gpu.h)
    enum Layer { NEAR, FIRST, FAR };
    int layer = NEAR, order = 0;    // order: among those of FIRST
    int shadow = -1;            // a shadow on the floor (SHADOW_* of re/renderfx.h): turn has its size
    float alpha = -1;
    float flames = 0;
    std::shared_ptr<const assets::Model> posed;     // in place of the package's
};

struct Mod {                    // a folder of mods/ that has a ship.ini
    std::string folder;
    std::string text, saved;    // the ship.ini as edited, and as it is on disk
    EdShip ship = {};
    EdFit fit = {};
    bool hasScript = false;     // a ship.lua
    std::string package;        // the path for assets::GetPackage
    bool off = false;           // switched off on the game's mods page
};

struct Ship {                   // one that stands in the hangar, the game's or a mod's
    std::string title;
    int mod = -1;               // Scene::mods, -1 the game's
    int place = 0;
    const assets::Package* pkg = nullptr;
    int model = -1;
    float scale = 0.175f, reach = 0;
    V3 rest, turn;              // where it stands: degrees
    Route way;                  // out; its origin's y is where it is flown from
    int like = 2;
    bool tieView = false;       // the camera moves while it leaves (a TIE from the interceptor's place)
};

struct Camera {
    V3 eye, target;
    float roll = 0, fov = 45;   // degrees, from top to bottom
};

struct Scene {
    std::string error;
    std::vector<Thing> room, walkers;       // walkers: droids and pilots with a way
    std::vector<Route> walks;               // theirs
    std::vector<EdPlace> places;            // by number, 0 unused
    Route cam[6];                           // camroute_N: 0 and 1 the way round and where it looks, 2 and 3 out, 4 and 5 to the TIEs
    V3 watch[9];                            // where the camera stands at a take-off
    std::vector<Mod> mods;
    std::vector<Ship> ships;
    std::vector<int> onPlace;               // by place: the ship shown there, -1 none
    int level = 0;                          // the mission: the planet outside, and to which side ships leave
    std::string planet;
    float planetScale = 1;
    int outRight = 0;

    void Load();                            // the level, once
    void LoadMods();                        // every ship.ini and ship.lua in mods/ (what was edited and not saved stays)
    void ReadScript(int mod);               // its ship.lua again
    void Begin() const;                     // the hangar opens: the scripts start anew
    void ReadMod(int mod);                  // after its text changed: read it again and place all ships
    void Place();
    void SetLevel(int level);
    std::vector<int> ShipsOn(int place) const;      // the game's first
    V3 PlacePos(int place) const;           // the middle of the place, on the floor
    int ShipOfMod(const std::string& folder) const; // -1
    void Instances(float seconds, std::vector<Instance>& out) const;    // everything but the ships
    // What its ship.lua says, false: it has none. out: how far it is on its way out, 0 parked .. 1 in the air. Once a frame.
    bool Pose(const Ship& s, V3 pos, float out, EdPose& pose) const;
    void ShipInstances(const Ship& s, V3 pos, V3 turn, const EdPose* pose, bool shadow, std::vector<Instance>& to) const;
    // The game's own shadows on the floor, of the ship and of what has one in the room. They are for its renderer only.
    void ShipShadow(const Ship& s, V3 pos, V3 turn, const EdPose* pose, std::vector<Instance>& to) const;
    void RoomShadows(const std::vector<Instance>& room, std::vector<Instance>& to) const;
};

const float FLOOR = 29.35f;

// Yaw, pitch and roll on a way, as Camera_SplineLookAtEx has them. angles is changed from what it was.
void LookAlong(const Route& r, float t, float lean, V3& pos, V3& angles);

// The camera of the hangar: it goes from ship to ship, and follows one out.
struct Director {
    int place = 0;                          // the one it is going to
    int ship = -1;                          // that takes off, -1 none
    V3 shipPos, shipTurn;
    Camera cam;

    void Start(const Scene& s, int place);  // there at once
    void Go(const Scene& s, int place);     // by the game's way
    void TakeOff(const Scene& s, int ship);
    bool Step(const Scene& s, float dt);    // false: it stands still, or the take-off is over
    float Out() const { return ship < 0 ? 0 : state == FLY_OUT ? flyT : 1; }    // of the ship that takes off, for Scene::Pose
    float progress = 0;                     // of the take-off, 0..1 roughly

private:
    float pos = 0, target = 0, posVel = 0, targetVel = 0;
    std::vector<float> view;                // by place, 0 on the way round .. 1 in front of the ship
    enum { ROUND, TO_TIES, AT_TIES, FROM_TIES, FLY_OUT, FLY_TURN, FLY_AWAY } state = ROUND;
    float detour = 0, blend = 1, targetBlend = 1;
    int row = 0;                            // the place beside the interceptor that is looked at
    std::vector<float> rowWay;              // by place: how much of the way to the TIEs bends to it
    V3 TiePos, TieTarget;                   // on that way (TieWay)
    void TieWay(const Scene& s, float dt);  // dt less than 0: at once
    V3 fromPos, fromTarget, backPos, backTarget, flyPos, turnPos, turnRot;
    float flyT = 0, routePos = 0, startY = 0;
    Route way;
    V3 RoundPos(const Scene& s) const;
    V3 RoundTarget(const Scene& s) const;
    void From() { fromPos = cam.eye; fromTarget = cam.target; blend = targetBlend = 0; }
    bool Blend(V3 toPos, V3 toTarget, float dt);
};

// w x h RGBA. The instances' triangles, on as many threads as there are.
void Draw(const std::vector<Instance>& things, const Camera& cam, int w, int h, uint32_t background, std::vector<uint8_t>& out,
          std::vector<float>* depth = nullptr);
// The point in the picture; false: behind the camera.
bool Project(const Camera& cam, int w, int h, V3 p, float& x, float& y, float& depth);

} // namespace hangar

#endif
