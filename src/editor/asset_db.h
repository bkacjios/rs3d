// RE_EDITOR: the game's assets as the editor's Project window shows them (asset_db.cpp, asset_ui.cpp).
//
// The archive (DATA.HDR / DATA.DAT) is read on its own, with plain stdio, and every file that the mod has as a loose file
// (mods/<mod>/<group>/<path>) is read from there instead, as the game would. Nothing here touches the game's state, so a
// preview never costs the level a material or texture slot. Models, textures and sounds are decoded here from the files:
//   - a model package is <path>_HOB (the models) with <path>_HMT (their materials and textures), see tools/extract/models.py;
//   - a picture list (_TM, _IMGS, ov/..., blueprints/...) is {u32 size, one texture} after another;
//   - a sound sample is a record of sound/sdir_SND (24 bytes) into sound/samp_SND (s16 mono), see docs/audio.md 3.4, 3.5.
// The files that lie in the folders of mods/ are there too, under "mods/<folder>/<group>/<path>" as if that were their name.
// Linux and Windows alike: no system headers here; sound goes through SDL3 where the build has it (RE_SDL, Linux).
#ifndef EDITOR_ASSET_DB_H
#define EDITOR_ASSET_DB_H

#include <stdio.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace assets {

// ---- files ----

struct File {
    std::string group;          // "data", "data2", ...; "mods": a file in a mod's folder, path is then all of it
    std::string path;           // "level/lv_0/opkg_HOB": '/' separated, as gsys names it
    uint32_t offset = 0;        // in DATA.DAT
    uint32_t size = 0;
};

const std::vector<File>& Files();                      // the archive's files (read once), then those of the mods
const std::vector<std::string>& ModFolders();          // the folders in mods/, by name, but those with _ or a dot in front
void RefreshMods();                                    // look into mods/ again: Files, PackageList and the mods' packages
std::string HostPath(const std::string& path);         // a game path as this system's file calls take it
bool ReadGameFile(const std::string& group, const std::string& path, std::vector<uint8_t>& out);  // from the archive, no mod's
const File* FindFile(const std::string& path);         // in any group
bool Read(const File& f, std::vector<uint8_t>& out);   // the mod's loose copy if it has one
bool ReadPath(const std::string& path, std::vector<uint8_t>& out);
void SetMod(const char* mod);                          // the mod whose loose files win; "" none
// The mod's loose copy of a file of the data group (mods/<mod>/data/<path>), which the game then reads instead.
std::string ModFilePath(const std::string& path);
FILE* Open(const std::string& path, const char* mode);   // fopen of a game path (on Linux through linux/files.c)
bool ShowFolder(const std::string& path);              // in the desktop's file manager; makes it if it is not there
bool WriteModFile(const std::string& path, const std::vector<uint8_t>& bytes);
bool RemoveModFile(const std::string& path);
bool HasModFile(const std::string& path);

// ---- pictures ----

struct Image {
    std::string name;
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;  // w * h * 4, rows top first
    uint16_t flags = 0;         // HalTexInfo flags: & 15 the kind, 0x4000 colour key
};

// One HalTexInfo (0x34 bytes at o in b, its pointers relative to b) as RGBA. False: out of range.
bool DecodeTexture(const uint8_t* b, size_t size, size_t o, Image& out);
// A raw picture of backdrop/ (as Cutscene_CreateBackdrop reads one): u16 flags (& 15 the kind, 0x8000 alpha) at 0,
// width at 4, height at 6, then the palette (CI kinds) and the texels from 0xc. False: not one.
bool DecodeRawPicture(const std::vector<uint8_t>& b, Image& out);
const char* TextureKindName(uint16_t flags);
// A picture list. False: not one.
bool DecodePictureList(const std::vector<uint8_t>& b, std::vector<Image>& out);

// ---- models ----

struct Vertex {
    float pos[3];               // model space, y up (the game's y down turned over)
    float uv[2];
    uint8_t rgba[4];
    uint16_t node = 0;          // the node (Model::bones) it belongs to
    float local[3] = {0, 0, 0}; // in that node's space, the game's axes: posed by an animation clip
};

// A node of the model's tree, in the order the game's animation clips number them (depth first: node, children, then
// the next sibling).
struct Bone {
    int parent = -1;
    std::string name;
    float rest[12];             // its own matrix at rest: r[9] row-major, then t[3] (out = r v + t)
    float pivot[3] = {0, 0, 0};    // what it turns about, before rest
};

struct Batch {                  // triangles of one material
    int texture = -1;           // index into Package::textures, -1 none
    bool cull = true;           // back faces are not drawn
    bool translucent = false;
    std::vector<Vertex> verts;  // three per triangle
};

struct Model {
    std::string name;
    std::vector<Batch> batches;
    float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
    int triangles = 0, nodes = 0;
    std::vector<Bone> bones;
};

struct Package {
    std::string path;           // "level/lv_0/opkg": without _HOB / _HMT
    std::vector<std::string> materials;
    std::vector<Image> textures;
    std::vector<Model> models;
    std::string error;          // why it could not be read, "" fine
};

// The package (read and decoded once, then kept). Never NULL; check error. Of a mod's package ("mods/mine/data/imp_stuff/ship") what
// its folder does not have is read from the game.
const Package* GetPackage(const std::string& path);
// Every package's path and the names of its models, from the _HOB headers alone.
struct PackageInfo {
    std::string path;
    std::vector<std::string> models;
};
const std::vector<PackageInfo>& PackageList();
// The package that has the model, preferring the given level's own packages ("level/lv_0/"); "" none.
std::string PackageOfModel(const std::string& model, const std::string& levelDir);

// ---- animation clips (the walkers' "asys" files, src/hal/asys.c) ----

// One node's keys in a track. Each value array has a value per key when its flag is set, else one value for all keys.
struct ClipNode {
    uint8_t flags = 0;                  // per key: 1 position, 2 scale, 4 rotation, 8 offset
    std::vector<int16_t> times;         // 0..4096 over the clip
    std::vector<int16_t> pos, scale;    // xyz: position 1/256 (the turn's centre), scale 1/4096
    std::vector<int16_t> rot;           // xyzw quaternion, 1/4096
    std::vector<int16_t> off;           // xyz, 1/256: moved by after the turn
};

struct ClipTrack {                      // one animation of the clip (the game plays a track by its index)
    std::vector<ClipNode> nodes;        // node n animates the model's bone n
    uint32_t unk04 = 0, unk08 = 0;
    uint16_t unk0c = 0;
};

struct Clip {
    std::string path;                   // "imp_stuff/atat_walk"
    std::vector<ClipTrack> tracks;
    std::string error;                  // why it could not be read, "" fine
    int keys = 0;                       // over all tracks and nodes
};

// Is the file an animation clip? (its name, then its contents)
bool IsClipPath(const std::string& path);
// The clip (read once, then kept). Never NULL; check error.
const Clip* GetClip(const std::string& path);
void ReloadClip(const std::string& path);          // read again next time (after the mod's copy changed)
// The model a clip is made for, by the game's own pairing (atat_walk: the model atat); "" none.
std::string ClipModel(const std::string& clipPath);
// Every clip made for the model.
std::vector<std::string> ClipsOfModel(const std::string& model);
// The model posed by the track at u (0..1 of the clip), as the game's asys_Sample and asys_Apply do: a copy whose
// vertices have moved. Nodes the track does not have keep their rest matrix.
Model PoseModel(const Model& m, const Clip& c, int track, float u);
// Turns parts by name as the game does with those of a craft (craft/craft_anim.h): about the part's own middle, before the turn that it
// has in the model. A copy, as above.
struct PartTurn {
    std::string name;
    float degrees[3];       // about x, then y, then z
};
Model TurnParts(const Model& m, const std::vector<PartTurn>& parts);

// ---- editing a clip (the Animation window) ----

// The clip as the game's file: the header, the track table, each track's node table, then each node's arrays (times,
// position, scale, rotation, offset) one after another. An unchanged clip comes out byte for byte as it was read.
std::vector<uint8_t> WriteClip(const Clip& c);
// Reads a clip from bytes (as GetClip does from the archive). False, with c.error, if they are not one.
bool ParseClip(const std::vector<uint8_t>& b, Clip& c);

enum { CH_PIVOT = 1, CH_SCALE = 2, CH_ROTATION = 4, CH_POSITION = 8 };   // a node's channels (ClipNode::flags bits)

// A node's values at key k (or, with k < 0, at time t 0..4096, between its keys), in the file's units: pivot and position
// 1/256, scale 1/4096, rotation a quaternion xyzw 1/4096.
struct KeyValues {
    double pivot[3], scale[3], rot[4], pos[3];
};
KeyValues NodeValuesAt(const ClipNode& n, int key, int t);
// Adds a key at time t holding the values there (so the motion does not change); its index. An existing key at t: that one.
int AddKey(ClipNode& n, int t);
// Removes key k: its time and its values. The node's first key stays (the game reads it before any time).
bool DeleteKey(ClipNode& n, int k);
// Moves key k to time t, kept between its neighbours (the first key stays at its time); the time it went to.
int MoveKey(ClipNode& n, int k, int t);
// Sets one channel of key k; a channel that was one value for all keys becomes a value per key first.
void SetKeyValue(ClipNode& n, int k, int channel, const double v[4]);
// Is the clip still one the game can play: times in order, from 0, arrays as long as the flags say?
std::string CheckClip(const Clip& c);

// ---- sounds ----

struct Sample {
    int id = 0;
    int rate = 0;
    uint32_t offset = 0, frames = 0;   // in samp_SND, in samples
    uint32_t loopStart = 0, loopLen = 0;
};
const std::vector<Sample>& Samples();
bool SamplePcm(const Sample& s, std::vector<int16_t>& out);

// The little player: one sound at a time.
// A .wav file of a mod as the game plays it (main/wav.h). "" fine, or what is wrong.
std::string ReadWav(const std::string& path, std::vector<int16_t>& pcm, int& rate);
bool CanPlay();                         // a sound device can be had
// loopFrom: the sample the loop goes back to, -1 none. key: who plays (Playing() tells), not 0.
void Play(const std::vector<int16_t>& pcm, int rate, int loopFrom, int key);
void Stop();
int Playing();                          // the key of what plays, 0 nothing
void SetLoop(int loopFrom);             // while it plays: loop from there, or (-1) end after this pass
float PlayPosition();                   // seconds into it
void Update();                          // once a frame: keeps a loop fed

// ---- a picture of a model (software, on the CPU) ----

struct View {
    float yaw = 35.0f, pitch = 20.0f;   // degrees; pitch > 0 from above
    float zoom = 1.0f;
};
// A line drawn with the model (a grid, an axis), in the model's space; hidden where the model is in front of it.
struct Line3 {
    float a[3], b[3];
    uint32_t rgba;              // 0xAABBGGRR as ImGui's colours; alpha is ignored
    float width = 1;            // in output pixels
};
// w x h RGBA; background 0: transparent; lines: drawn after the solid faces, before the see-through ones
void RenderModel(const Package& pkg, const Model& m, const View& v, int w, int h, uint32_t background,
                 std::vector<uint8_t>& out, const std::vector<Line3>* lines = nullptr);

} // namespace assets

#endif
