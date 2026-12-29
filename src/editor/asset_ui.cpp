// RE_EDITOR: the Project window, the Inspector's view of an asset with a preview at its bottom, and the model field with
// its picker (see asset_ui.h). Like Unity's: a folder tree on the left, the folder's assets as tiles on the right, a search
// over everything, sub-assets (a package's models and textures) inside their package, dragging a model onto a field.
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <dear-imgui/imgui.h>
#include <dear-imgui/imgui_internal.h>

#include "editor/asset_db.h"
#include "editor/asset_ui.h"
#include "editor/console.h"
#include "editor/editor.h"
#include "editor/edui.h"
#include "editor/hangar_ui.h"

// The backdrops are baseline JPEGs, the mods' icons Targa pictures: stb_image (bimg's copy), static here so it does not meet bimg's own.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_TGA
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_FAILURE_STRINGS
#include "../../third_party/bimg/3rdparty/stb/stb_image.h"

extern "C" {
// editor_audio.c: speech decoded by the game's GSM decoder, songs played by its MusyX sequencer
int edaudio_SpeechCount(const uint8_t* bank, uint32_t size);
uint32_t edaudio_SpeechPcm(const uint8_t* bank, uint32_t size, int entry, int16_t* out, uint32_t max, uint32_t* rate);
const char* edaudio_SongPlay(const char* name, void* data);
void edaudio_SongStop(void);
int edaudio_SongPlaying(void);
void re_Log(const char* fmt, ...);
}

namespace asset_ui {
namespace {

using assets::Image;

// sizes in pixels at 100 % are multiplied by the desktop's scale
float S() { return edui_Scale(); }

// greyed text that wraps at the panel's edge
void Note(const char* text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", text);
    ImGui::PopStyleColor();
}
using assets::Package;

enum Kind { K_FOLDER, K_PACKAGE, K_MODEL, K_TEXTURE, K_PICTURES, K_JPEG, K_SAMPLE, K_SONG, K_TEXT, K_LEVEL, K_ANIM, K_FILE,
            K_SPEECH, K_SHIP, K_TGA, K_PLAIN, K_WAV };

const char* const kKindName[] = {"Folder", "Model package", "Model", "Texture", "Pictures", "Backdrop", "Sound",
                                 "Song", "Text table", "Level data", "Animation", "File", "Speech bank", "Ship of a mod",
                                 "Picture", "Text", "Sound file"};
const char* const kKindTag[] = {"", "PKG", "MDL", "TEX", "PIC", "JPG", "SND", "SNG", "TXT", "LVL", "ANI", "BIN", "VOX", "SHIP", "TGA", "TXT", "WAV"};
const ImU32 kKindColour[] = {IM_COL32(200, 170, 90, 255),  IM_COL32(90, 160, 230, 255), IM_COL32(90, 200, 255, 255),
                             IM_COL32(220, 120, 200, 255), IM_COL32(200, 110, 160, 255), IM_COL32(180, 130, 90, 255),
                             IM_COL32(120, 220, 120, 255), IM_COL32(110, 200, 170, 255), IM_COL32(200, 200, 200, 255),
                             IM_COL32(230, 200, 90, 255),  IM_COL32(120, 170, 255, 255), IM_COL32(140, 140, 150, 255),
                             IM_COL32(240, 170, 110, 255), IM_COL32(255, 190, 70, 255),
                             IM_COL32(220, 120, 200, 255), IM_COL32(150, 190, 250, 255),
                             IM_COL32(120, 220, 120, 255)};

struct Item {
    Kind kind = K_FILE;
    std::string name;
    std::string path;           // the file; for a model or texture its package; for a sample ""
    int index = -1;             // the model, texture or sample
};

struct Folder {
    std::string name, path;     // path: "level/lv_0" (packages: the package's path)
    Folder* parent = nullptr;
    std::vector<std::unique_ptr<Folder>> folders;
    std::vector<Item> items;
    bool package = false;
    bool texturesAdded = false; // a package's textures, once it has been decoded
};

struct State {
    std::unique_ptr<Folder> root;
    Folder* open = nullptr;
    Item sel;
    bool selected = false;
    char search[64] = "";
    float tile = 76.0f;
    float previewH = 300.0f;
    int level = -2;
    std::set<std::string> loaded;   // the models the level has loaded
    std::string levelDir;           // "level/lv_0/"
    Item ping;                      // shown from a field (Unity's ping): flashed in the Project window
    double pingUntil = 0;
    bool pingScroll = false;        // scroll its tile into view once
    Item menu;                      // what was clicked with the right button
    bool menuOpen = false;          // open the menu for it
    std::string go;                 // a folder to be shown (OpenPath)
    bool modsChanged = false;
} s;

// ---- pictures for the user interface (edui images) ----

struct Thumb {
    unsigned long long id = 0;
    int w = 0, h = 0;
};
std::map<std::string, Thumb> s_thumbs;
std::vector<std::string> s_wanted;      // model thumbnails asked for this frame, made a few a frame
std::map<std::string, std::vector<Image>> s_pictures;   // decoded picture lists by path

const Thumb* ImageThumb(const std::string& key, const Image& im)
{
    auto it = s_thumbs.find(key);
    if (it != s_thumbs.end())
        return &it->second;
    if (im.w <= 0 || im.h <= 0)
        return nullptr;
    Thumb t;
    t.id = edui_NewImage(im.w, im.h, im.rgba.data());
    t.w = im.w;
    t.h = im.h;
    return &(s_thumbs[key] = t);
}

// Kept, by path. nullptr: it cannot be read.
std::map<std::string, Image> s_targas;
// The .wav file that the Inspector shows, as the game reads it.
struct Wav {
    std::string path, wrong;
    std::vector<int16_t> pcm;
    int rate = 0;
} s_wav;

const Image* TargaImage(const std::string& path)
{
    auto it = s_targas.find(path);
    if (it == s_targas.end()) {
        it = s_targas.emplace(path, Image()).first;
        Image& im = it->second;
        std::vector<uint8_t> b;
        int w = 0, h = 0, n = 0;
        if (assets::ReadPath(path, b) && b.size() > 18)
            if (stbi_uc* px = stbi_load_from_memory(b.data(), (int)b.size(), &w, &h, &n, 4)) {
                im.name = path.substr(path.rfind('/') + 1);
                im.w = w;
                im.h = h;
                im.flags = (uint16_t)n;             // of colours, with the alpha
                im.rgba.assign(px, px + (size_t)w * h * 4);
                stbi_image_free(px);
            }
    }
    return it->second.w ? &it->second : nullptr;
}

// A backdrop decoded (kept, by path): a JPEG (the menus'), or a raw picture (the cutscenes' and the credits'); nullptr
// when it is neither.
const Image* JpegImage(const std::string& path)
{
    static std::map<std::string, Image> s_jpegs;
    auto it = s_jpegs.find(path);
    if (it != s_jpegs.end())
        return it->second.w ? &it->second : nullptr;
    Image& im = s_jpegs[path];
    im.name = path.substr(path.rfind('/') + 1);
    std::vector<uint8_t> b;
    int w = 0, h = 0, n = 0;
    if (assets::ReadPath(path, b) && b.size() > 2 && b[0] == 0xff && b[1] == 0xd8)
        if (stbi_uc* px = stbi_load_from_memory(b.data(), (int)b.size(), &w, &h, &n, 4)) {
            im.w = w;
            im.h = h;
            im.rgba.assign(px, px + (size_t)w * h * 4);
            stbi_image_free(px);
            im.flags = 0xffff;                  // a JPEG
        }
    if (!im.w && !b.empty() && !assets::DecodeRawPicture(b, im))
        im = Image();
    return im.w ? &im : nullptr;
}

int ThumbPx() { return std::min(256, (int)(96 * S())); }
const uint32_t kThumbBackground = 0xff262524;

std::string ModelKey(const std::string& pkg, int i) { return "M|" + pkg + "|" + std::to_string(i); }

const Thumb* ModelThumb(const std::string& pkg, int i)
{
    const std::string key = ModelKey(pkg, i);
    auto it = s_thumbs.find(key);
    if (it != s_thumbs.end())
        return &it->second;
    if (std::find(s_wanted.begin(), s_wanted.end(), key) == s_wanted.end())
        s_wanted.push_back(key);
    return nullptr;
}

void MakeWantedThumbs()
{
    int budget = 4;
    while (!s_wanted.empty() && budget-- > 0) {
        const std::string key = s_wanted.front();
        s_wanted.erase(s_wanted.begin());
        const size_t a = key.find('|'), b = key.rfind('|');
        const std::string pkgPath = key.substr(a + 1, b - a - 1);
        const int i = atoi(key.c_str() + b + 1);
        const Package* pk = assets::GetPackage(pkgPath);
        Thumb t;
        if (pk->error.empty() && i >= 0 && i < (int)pk->models.size() && pk->models[(size_t)i].triangles > 0) {
            std::vector<uint8_t> px;
            assets::View v;
            const int tp = ThumbPx();
            assets::RenderModel(*pk, pk->models[(size_t)i], v, tp, tp, kThumbBackground, px);
            t.id = edui_NewImage(tp, tp, px.data());
            t.w = t.h = tp;
        }
        s_thumbs[key] = t;          // id 0: nothing to show; not tried again
    }
    s_wanted.clear();               // what is still wanted is asked for again next frame
}

// ---- the tree ----

bool EndsWith(const std::string& x, const char* tail)
{
    const size_t n = strlen(tail);
    return x.size() >= n && x.compare(x.size() - n, n, tail) == 0;
}

Folder* Child(Folder* f, const std::string& name)
{
    for (auto& c : f->folders)
        if (c->name == name && !c->package)
            return c.get();
    auto c = std::make_unique<Folder>();
    c->name = name;
    c->path = f->path.empty() ? name : f->path + "/" + name;
    c->parent = f;
    f->folders.push_back(std::move(c));
    return f->folders.back().get();
}

// "mods/mine/data/level/lv_0/dat": "level/lv_0/dat", the file of the game that it is in place of.
std::string InGame(const std::string& path)
{
    size_t at = 5;
    for (int i = 0; i < 2 && path.compare(0, 5, "mods/") == 0; i++) {
        at = path.find('/', at);
        if (at == std::string::npos)
            return path;
        at++;
    }
    return at > 5 ? path.substr(at) : path;
}

// "mods/mine/...": "mine"; "" it is the game's.
std::string ModOf(const std::string& path)
{
    return path.compare(0, 5, "mods/") == 0 ? path.substr(5, path.find('/', 5) - 5) : "";
}

// The end of a file's name in small letters, with the dot; "" none.
std::string Extension(const std::string& path)
{
    const size_t dot = path.rfind('.'), slash = path.rfind('/');
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash))
        return "";
    std::string e = path.substr(dot);
    for (char& c : e)
        c = (char)tolower((unsigned char)c);
    return e;
}

Kind Classify(const std::string& full)
{
    const std::string path = InGame(full);
    const std::string ext = Extension(path);
    if (ext == ".tga")
        return K_TGA;
    if (ext == ".wav")
        return K_WAV;
    if (path != full && assets::IsClipPath(path))
        return K_FILE;                      // the Animator works on the clips under their names in the game
    if (path == full && EndsWith(path, "/ship.ini"))
        return K_SHIP;
    for (const char* e : {".lua", ".ini", ".txt", ".md", ".json", ".cfg"})
        if (ext == e)
            return K_PLAIN;
    if (assets::IsClipPath(path))
        return K_ANIM;
    if (EndsWith(path, "_SNG"))
        return K_SONG;
    if (EndsWith(path, "_TXT"))
        return K_TEXT;
    if (path.compare(0, 9, "backdrop/") == 0)
        return K_JPEG;
    if (path == "speech")
        return K_SPEECH;
    if (path.compare(0, 6, "level/") == 0 && (EndsWith(path, "/dat") || EndsWith(path, "/hmp") || EndsWith(path, "/gvm")))
        return K_LEVEL;
    if (EndsWith(path, "_TM") || EndsWith(path, "_IMGS") || EndsWith(path, "_spr") || path.compare(0, 3, "ov/") == 0 ||
        path.compare(0, 11, "blueprints/") == 0 || path.compare(0, 11, "weapon_spr/") == 0)
        return K_PICTURES;
    return K_FILE;
}

void Build()
{
    s.root = std::make_unique<Folder>();
    s.root->name = "Assets";
    std::map<std::string, const assets::PackageInfo*> pkgs;
    for (const assets::PackageInfo& p : assets::PackageList())
        pkgs[p.path] = &p;
    for (const assets::File& f : assets::Files()) {
        if (EndsWith(f.path, "_HMT"))
            continue;
        Folder* dir = s.root.get();
        if (f.group != "data" && f.group != "mods")     // the mods' paths begin with "mods/"
            dir = Child(dir, f.group);
        size_t at = 0;
        for (size_t slash; (slash = f.path.find('/', at)) != std::string::npos; at = slash + 1)
            dir = Child(dir, f.path.substr(at, slash - at));
        const std::string name = f.path.substr(at);
        if (EndsWith(f.path, "_HOB")) {
            auto p = std::make_unique<Folder>();
            p->package = true;
            p->name = name.substr(0, name.size() - 4);
            p->path = f.path.substr(0, f.path.size() - 4);
            p->parent = dir;
            auto it = pkgs.find(p->path);
            if (it != pkgs.end())
                for (size_t i = 0; i < it->second->models.size(); i++)
                    p->items.push_back({K_MODEL, it->second->models[i], p->path, (int)i});
            dir->folders.push_back(std::move(p));
            continue;
        }
        dir->items.push_back({Classify(f.path), name, f.path, -1});
    }
    // the samples of samp_SND, as files of their own
    if (!assets::Samples().empty()) {
        Folder* snd = Child(Child(s.root.get(), "sound"), "samples");
        for (size_t i = 0; i < assets::Samples().size(); i++) {
            char n[32];
            snprintf(n, sizeof n, "sample_%03d", assets::Samples()[i].id);
            snd->items.push_back({K_SAMPLE, n, "", (int)i});
        }
    }
    // folders first, then by name
    std::vector<Folder*> todo = {s.root.get()};
    while (!todo.empty()) {
        Folder* f = todo.back();
        todo.pop_back();
        std::sort(f->folders.begin(), f->folders.end(), [](const auto& a, const auto& b) {
            if (a->package != b->package)
                return !a->package;
            return a->name < b->name;
        });
        for (auto& c : f->folders)
            todo.push_back(c.get());
    }
    s.open = s.root.get();
}

void AddTextures(Folder* f)
{
    if (!f->package || f->texturesAdded)
        return;
    f->texturesAdded = true;
    const Package* pk = assets::GetPackage(f->path);
    for (size_t i = 0; i < pk->textures.size(); i++)
        f->items.push_back({K_TEXTURE, pk->textures[i].name, f->path, (int)i});
}

// The selected asset's file, read once.
struct Loaded {
    std::string path;
    std::vector<uint8_t> bytes;
    std::vector<std::string> strings;
} s_file;

void OpenFolder(Folder* f)
{
    AddTextures(f);
    s.open = f;
    for (Folder* p = f->parent; p; p = p->parent)       // the tree shows it
        ImGui::GetStateStorage()->SetInt(ImGui::GetID(p->path.empty() ? "##root" : p->path.c_str()), 1);
}

Folder* FindFolder(Folder* f, const std::string& path)
{
    if (f->path == path)
        return f;
    for (auto& c : f->folders)
        if (path.compare(0, c->path.size(), c->path) == 0)
            if (Folder* r = FindFolder(c.get(), path))
                return r;
    return nullptr;
}

std::string Lower(std::string x)
{
    for (char& c : x)
        c = (char)tolower((unsigned char)c);
    return x;
}

// ---- tiles ----

void DrawIcon(ImDrawList* dl, ImVec2 a, float size, Kind k)
{
    const ImU32 c = kKindColour[k];
    if (k == K_FOLDER || k == K_PACKAGE) {
        const float w = size * 0.8f, h = size * 0.6f;
        const ImVec2 o(a.x + (size - w) * 0.5f, a.y + (size - h) * 0.55f);
        dl->AddRectFilled(ImVec2(o.x, o.y - h * 0.12f), ImVec2(o.x + w * 0.4f, o.y + 2), c, 3.0f);
        dl->AddRectFilled(o, ImVec2(o.x + w, o.y + h), c, 3.0f);
        if (k == K_PACKAGE) {           // a box on the folder
            const float b = h * 0.45f;
            const ImVec2 m(o.x + w * 0.5f - b * 0.5f, o.y + h * 0.5f - b * 0.4f);
            dl->AddRectFilled(m, ImVec2(m.x + b, m.y + b), IM_COL32(30, 50, 80, 255), 2.0f);
        }
        return;
    }
    const float m = size * 0.16f;
    dl->AddRectFilled(ImVec2(a.x + m, a.y + m), ImVec2(a.x + size - m, a.y + size - m), IM_COL32(48, 48, 52, 255), 4.0f);
    dl->AddRect(ImVec2(a.x + m, a.y + m), ImVec2(a.x + size - m, a.y + size - m), c, 4.0f * S(), 2.0f * S());
    const char* tag = kKindTag[k];
    const ImVec2 ts = ImGui::CalcTextSize(tag);
    dl->AddText(ImVec2(a.x + (size - ts.x) * 0.5f, a.y + (size - ts.y) * 0.5f), c, tag);
}

// The picture of an item, or 0 (then its icon is drawn).
const Thumb* ItemThumb(const Item& it)
{
    switch (it.kind) {
    case K_MODEL:
        return ModelThumb(it.path, it.index);
    case K_ANIM: {                      // its model's picture
        const std::string model = assets::ClipModel(it.path);
        const std::string pkPath = model.empty() ? "" : assets::PackageOfModel(model, s.levelDir);
        if (pkPath.empty())
            return nullptr;
        const assets::PackageInfo* pi = nullptr;
        for (const assets::PackageInfo& p : assets::PackageList())
            if (p.path == pkPath)
                pi = &p;
        for (size_t i = 0; pi && i < pi->models.size(); i++)
            if (pi->models[i] == model)
                return ModelThumb(pkPath, (int)i);
        return nullptr;
    }
    case K_TEXTURE: {
        const Package* pk = assets::GetPackage(it.path);
        if (it.index >= 0 && it.index < (int)pk->textures.size())
            return ImageThumb("T|" + it.path + "|" + std::to_string(it.index), pk->textures[(size_t)it.index]);
        return nullptr;
    }
    case K_JPEG:
        if (const Image* im = JpegImage(it.path))
            return ImageThumb("J|" + it.path, *im);
        return nullptr;
    case K_TGA:
        if (const Image* im = TargaImage(it.path))
            return ImageThumb("A|" + it.path, *im);
        return nullptr;
    default:
        return nullptr;
    }
}

void DrawThumb(ImDrawList* dl, const Thumb* t, ImVec2 a, float size)
{
    const float sc = size / (float)std::max(t->w, t->h);
    const float w = t->w * sc, h = t->h * sc;
    const ImVec2 o(a.x + (size - w) * 0.5f, a.y + (size - h) * 0.5f);
    dl->AddImage(ImTextureRef((ImTextureID)t->id), o, ImVec2(o.x + w, o.y + h));
}

bool IsSelected(const Item& it)
{
    return s.selected && s.sel.kind == it.kind && s.sel.path == it.path && s.sel.index == it.index &&
           s.sel.name == it.name;
}

// The tree and the pictures again, with what the mods' folders have now.
void Refresh()
{
    s.modsChanged = false;
    if (s.go.empty() && s.open)
        s.go = s.open->path;
    s.root.reset();
    s.open = nullptr;
    s_targas.clear();
    s_wav = Wav();
    s_file = Loaded();
    for (auto it = s_thumbs.begin(); it != s_thumbs.end();)
        if (it->first.compare(1, 6, "|mods/") == 0) {
            if (it->second.id)
                edui_FreeImage(it->second.id);
            it = s_thumbs.erase(it);
        } else {
            ++it;
        }
    if (s.selected && s.sel.path.compare(0, 5, "mods/") == 0)
        s.selected = false;
}

// The right-click menu of s.menu.
void ItemMenu()
{
    if (!ImGui::BeginPopup("##item"))
        return;
    const Item& it = s.menu;
    const std::string mod = ModOf(it.path);
    const bool ship = !mod.empty() && hangar_ui::HasShip(mod);
    std::string model = it.kind == K_MODEL ? it.name : "";
    if (it.kind == K_PACKAGE)
        for (const assets::PackageInfo& p : assets::PackageList())
            if (p.path == it.path && !p.models.empty())
                model = p.models[0];
    if (!it.name.empty()) {
        ImGui::TextDisabled("%s", it.name.c_str());
        ImGui::Separator();
    }
    if (!model.empty() && !ship) {
        if (ImGui::MenuItem("Make a ship of it and export..."))
            hangar_ui::ExportModel(it.path, model);
    } else if (!mod.empty() && mod[0] != '_') {
        if (ImGui::MenuItem("Export as mod package..."))
            hangar_ui::ExportMod(mod);
    }
    if (ship && ImGui::MenuItem("Show in the hangar"))
        hangar_ui::OpenMod(mod);
    if (ImGui::MenuItem("Import mod package..."))
        hangar_ui::ImportPackage();
    if (!it.path.empty() && ImGui::MenuItem("Copy path"))
        ImGui::SetClipboardText(it.path.c_str());
    ImGui::EndPopup();
}

// One tile: the picture and the name under it. Returns 1 clicked, 2 double-clicked.
int Tile(const Item& it, bool selected, bool dim, const char* tip)
{
    const float size = s.tile * S();
    const float textH = ImGui::GetTextLineHeight();
    ImGui::PushID(&it);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("tile", ImVec2(size, size + textH + 4));
    const bool hovered = ImGui::IsItemHovered();
    int r = ImGui::IsItemClicked(ImGuiMouseButton_Left) ? 1 : 0;
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
        r = 2;
    if (hovered && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
        s.menu = it;
        s.menuOpen = true;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (selected || hovered)
        dl->AddRectFilled(a, ImVec2(a.x + size, a.y + size + textH + 4),
                          selected ? IM_COL32(60, 95, 150, 200) : IM_COL32(70, 70, 75, 120), 4.0f);
    const Thumb* t = it.kind == K_FOLDER || it.kind == K_PACKAGE ? nullptr : ItemThumb(it);
    if (t && t->id)
        DrawThumb(dl, t, ImVec2(a.x + 4 * S(), a.y + 4 * S()), size - 8 * S());
    else
        DrawIcon(dl, ImVec2(a.x + 4 * S(), a.y + 4 * S()), size - 8 * S(), it.kind);
    if (t && t->id && it.kind == K_ANIM) {     // a clip shows its model: a badge says what it is
        const ImVec2 ts = ImGui::CalcTextSize(kKindTag[it.kind]);
        const ImVec2 b0(a.x + 4 * S(), a.y + 4 * S()), b1(b0.x + ts.x + 6 * S(), b0.y + ts.y + 2 * S());
        dl->AddRectFilled(b0, b1, kKindColour[it.kind], 3.0f * S());
        dl->AddText(ImVec2(b0.x + 3 * S(), b0.y + 1 * S()), IM_COL32(20, 20, 30, 255), kKindTag[it.kind]);
    }
    if (dim)
        dl->AddRectFilled(a, ImVec2(a.x + size, a.y + size), IM_COL32(20, 20, 22, 150), 4.0f);
    if (ImGui::GetTime() < s.pingUntil && it.kind == s.ping.kind && it.path == s.ping.path && it.index == s.ping.index) {
        // a yellow frame that fades out
        const float k = (float)((s.pingUntil - ImGui::GetTime()) / 2.5);
        dl->AddRect(a, ImVec2(a.x + size, a.y + size + textH + 4), IM_COL32(255, 210, 60, (int)(255 * k)), 4.0f * S(),
                    3.0f * S());
        if (s.pingScroll) {
            ImGui::SetScrollHereY(0.5f);
            s.pingScroll = false;
        }
    }
    // the name, cut to the tile's width
    std::string n = it.name;
    while (n.size() > 1 && ImGui::CalcTextSize(n.c_str()).x > size - 4)
        n.pop_back();
    if (n.size() < it.name.size() && n.size() > 2)
        n = n.substr(0, n.size() - 2) + "..";
    const float tw = ImGui::CalcTextSize(n.c_str()).x;
    dl->AddText(ImVec2(a.x + (size - tw) * 0.5f, a.y + size + 2),
                dim ? ImGui::GetColorU32(ImGuiCol_TextDisabled) : ImGui::GetColorU32(ImGuiCol_Text), n.c_str());
    if (hovered) {
        ImGui::BeginTooltip();
        ImGui::TextUnformatted(it.name.c_str());
        ImGui::TextDisabled("%s", kKindName[it.kind]);
        if (tip)
            ImGui::TextDisabled("%s", tip);
        ImGui::EndTooltip();
    }
    if (it.kind == K_MODEL && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID)) {
        char payload[64];
        snprintf(payload, sizeof payload, "%s", it.name.c_str());
        ImGui::SetDragDropPayload("ED_MODEL", payload, strlen(payload) + 1);
        if (t && t->id)
            ImGui::Image(ImTextureRef((ImTextureID)t->id), ImVec2(48 * S(), 48 * S()));
        ImGui::TextUnformatted(it.name.c_str());
        ImGui::EndDragDropSource();
    }
    ImGui::PopID();
    return r;
}

// Places the next tile: on the same row while it fits.
void NextTile(int& col, int cols)
{
    if (col > 0 && col < cols)
        ImGui::SameLine();
    else
        col = 0;
    col++;
}

// Shows the model in the Project window: its package opened, its tile scrolled to and flashed. The selection stays.
void Ping(const std::string& pkg, int index, const std::string& name)
{
    if (!s.root)
        Build();
    Folder* f = FindFolder(s.root.get(), pkg);
    if (!f)
        return;
    s.search[0] = 0;
    OpenFolder(f);
    s.ping = {K_MODEL, name, pkg, index};
    s.pingUntil = ImGui::GetTime() + 2.5;
    s.pingScroll = true;
    ImGui::SetWindowFocus("Project");             // its tab to the front, if it is behind another
}

void Select(const Item& it)
{
    s.sel = it;
    s.selected = true;
    ed_State()->selIndex = -1;          // as in Unity: choosing an asset leaves the scene's selection
}

// ---- the level's models ----

void AddLoaded(const char* name, void* ctx) { ((std::set<std::string>*)ctx)->insert(name); }

void RefreshLevel()
{
    const EdState* ed = ed_State();
    if (ed->level == s.level)
        return;
    s.level = ed->level;
    s.loaded.clear();
    s.levelDir.clear();
    if (ed->level >= 0) {
        ed_ForEachLoadedModel(AddLoaded, &s.loaded);
        char d[32];
        snprintf(d, sizeof d, "level/lv_%c/", ed->level < 10 ? '0' + ed->level : 'a' + ed->level - 10);
        s.levelDir = d;
    }
}

bool InLevel(const std::string& model) { return s.loaded.count(model) != 0; }

// ---- previews ----

struct Preview {
    unsigned long long id = 0;
    std::string key;
    assets::View view;
    int w = 0, h = 0;
    std::string drawn;          // key and view it shows
    int edits = 0;              // bumped when the clip it shows was edited: drawn again
} s_preview;

// An image fitted into the area (a checkerboard behind, for what is see-through).
void FitImage(unsigned long long id, int iw, int ih, ImVec2 avail, bool checker)
{
    if (iw <= 0 || ih <= 0 || avail.x < 8 || avail.y < 8)
        return;
    float sc = std::min(avail.x / iw, avail.y / ih);
    if (sc > 1.0f)
        sc = floorf(sc);                // whole pixels when it is made bigger
    const ImVec2 sz(iw * sc, ih * sc);
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const ImVec2 o(p0.x + (avail.x - sz.x) * 0.5f, p0.y + (avail.y - sz.y) * 0.5f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (checker) {
        const float c = 8.0f * S();
        dl->PushClipRect(o, ImVec2(o.x + sz.x, o.y + sz.y), true);
        for (float y = 0; y < sz.y; y += c)
            for (float x = 0; x < sz.x; x += c)
                dl->AddRectFilled(ImVec2(o.x + x, o.y + y), ImVec2(o.x + x + c, o.y + y + c),
                                  ((int)(x / c) + (int)(y / c)) & 1 ? IM_COL32(90, 90, 90, 255) : IM_COL32(60, 60, 60, 255));
        dl->PopClipRect();
    }
    dl->AddImage(ImTextureRef((ImTextureID)id), o, ImVec2(o.x + sz.x, o.y + sz.y));
    ImGui::Dummy(avail);
}

// ---- animation playback in the preview ----

struct AnimPlayer {
    std::string clip;           // what the preview plays; "" none (the rest pose)
    int track = 0;
    bool playing = true, loop = true;
    float u = 0;                // 0..1 of the clip
    float seconds = 1;          // how long one run of it takes (the game stretches it to the walker's speed)
} s_anim;

// The clip being edited in the Animation window: a working copy, kept until it is saved into the mod.
struct AnimEdit {
    std::string path;
    assets::Clip clip;
    std::vector<assets::Clip> undo, redo;
    bool dirty = false;
    int node = -1;                              // the selected row (the clip's node)
    std::vector<std::pair<int, int>> sel;      // selected keys: node, key
    bool dragging = false, dragPushed = false;
    float dragX = 0;
    std::vector<int> dragTimes;                 // the selected keys' times when the drag began
    std::string status;
} s_edit;

int s_clipEdits = 0;                            // bumped on every edit: previews draw again

// What plays for a clip: the edited copy while the Animation window has it.
const assets::Clip* ShownClip(const std::string& path)
{
    if (path.empty())
        return nullptr;
    if (s_edit.path == path)
        return &s_edit.clip;
    return assets::GetClip(path);
}

// The length a clip gets when it is first played: one original key step a 30th of a second (tools/extract/models.py).
float DefaultSeconds(const assets::Clip& c)
{
    size_t keys = 2;
    for (const assets::ClipTrack& t : c.tracks)
        for (const assets::ClipNode& n : t.nodes)
            keys = std::max(keys, n.times.size());
    return (float)(keys - 1) / 30.0f;
}

void PlayClip(const std::string& clip)
{
    if (s_anim.clip == clip)
        return;
    s_anim.clip = clip;
    s_anim.track = 0;
    s_anim.u = 0;
    s_anim.playing = true;
    if (!clip.empty())
        s_anim.seconds = DefaultSeconds(*assets::GetClip(clip));
}

// The controls above the preview: play / pause, the time, loop, the track. Advances the time while playing.
void AdvanceAnim();

void AnimControls(const assets::Clip& c)
{
    if (ImGui::Button(s_anim.playing ? "Pause" : "Play", ImVec2(70 * S(), 0))) {
        s_anim.playing = !s_anim.playing;
        if (s_anim.playing && s_anim.u >= 1.0f && !s_anim.loop)
            s_anim.u = 0;
    }
    ImGui::SameLine();
    ImGui::Checkbox("Loop", &s_anim.loop);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    if (ImGui::DragFloat("##len", &s_anim.seconds, 0.02f, 0.1f, 60.0f, "%.2f s long"))
        s_anim.seconds = std::max(0.1f, s_anim.seconds);
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("How long one run of the clip takes.\nThe game sets it from the walker's speed.");
    // the timeline, the whole width: drag to scrub
    ImGui::SetNextItemWidth(-1);
    float sec = s_anim.u * s_anim.seconds;
    if (ImGui::SliderFloat("##time", &sec, 0.0f, s_anim.seconds, "%.2f s")) {
        s_anim.u = s_anim.seconds > 0 ? sec / s_anim.seconds : 0;
        s_anim.playing = false;                 // scrubbing holds it, as Unity's timeline does
    }
    if (c.tracks.size() > 1) {
        ImGui::SetNextItemWidth(120 * S());
        ImGui::SliderInt("Track", &s_anim.track, 0, (int)c.tracks.size() - 1);
    }
    AdvanceAnim();
}

// Moves the playing clip on, once a frame however many windows show it.
void AdvanceAnim()
{
    static int done = -1;
    if (done == ImGui::GetFrameCount())
        return;
    done = ImGui::GetFrameCount();
    if (s_anim.playing && s_anim.seconds > 0) {
        s_anim.u += ImGui::GetIO().DeltaTime / s_anim.seconds;
        if (s_anim.u >= 1.0f) {
            if (s_anim.loop)
                s_anim.u = fmodf(s_anim.u, 1.0f);
            else {
                s_anim.u = 1.0f;
                s_anim.playing = false;
            }
        }
    }
}

// The preview's grids: one plane each, named by the axis it stands across.
enum { GRID_X = 1, GRID_Y = 2, GRID_Z = 4, GRID_AXES = 8 };

// A round spacing (1, 2 or 5 times a power of ten) giving about a dozen lines across the model.
float GridStep(float size)
{
    const float raw = std::max(1e-4f, size / 6.0f);
    const float ten = powf(10.0f, floorf(log10f(raw)));
    return raw / ten < 2 ? ten : raw / ten < 5 ? 2 * ten : 5 * ten;
}

// The grid planes' lines, sized by the rest pose (base): X through x = 0, Z through z = 0 (the model's origin, where the
// game places it, kept inside the model's box), Y the floor under the rest pose. The lines through the origin take the
// colour of the axis they run along.
void GridLines(const assets::Model& base, int grid, std::vector<assets::Line3>& out)
{
    float size = 0;
    for (int a = 0; a < 3; a++)
        size = std::max(size, base.hi[a] - base.lo[a]);
    const float step = GridStep(size);
    float lo[3], hi[3], at[3];
    for (int a = 0; a < 3; a++) {
        const float mid = (base.lo[a] + base.hi[a]) * 0.5f, half = size * 0.75f + step;
        lo[a] = floorf((mid - half) / step) * step;
        hi[a] = ceilf((mid + half) / step) * step;
        at[a] = std::max(base.lo[a], std::min(base.hi[a], 0.0f));
    }
    at[1] = base.lo[1];
    const uint32_t axisCol[3] = {IM_COL32(220, 70, 60, 255), IM_COL32(110, 200, 70, 255), IM_COL32(70, 120, 230, 255)};
    for (int plane = 0; plane < 3; plane++) {
        if (!(grid & (1 << plane)))
            continue;
        const int u = plane == 0 ? 1 : 0, v = plane == 2 ? 1 : 2;        // the plane's two axes
        for (int dir = 0; dir < 2; dir++) {                              // lines along v (stepping u), then along u
            const int across = dir ? v : u, along = dir ? u : v;
            for (float t = lo[across]; t <= hi[across] + step * 0.5f; t += step) {
                assets::Line3 ln;
                ln.a[plane] = ln.b[plane] = at[plane];
                ln.a[across] = ln.b[across] = t;
                ln.a[along] = lo[along];
                ln.b[along] = hi[along];
                const bool origin = fabsf(t) < step * 0.01f;      // over the axis (the floor: under it)
                ln.rgba = origin ? axisCol[along] : fabsf(fmodf(t, step * 5)) < step * 0.01f ? IM_COL32(110, 110, 116, 255)
                                                                                              : IM_COL32(78, 78, 84, 255);
                ln.width = origin ? 2.0f : 1.0f;
                out.push_back(ln);
            }
        }
    }
}

// The view's axes as the scene view shows them (editor_ui.cpp ViewAxes): an arm each way per axis, X red, Y green, Z blue,
// the negative ones grey, turned as the view is. Clicking an arm looks along it at the model. True: it took the click.
bool ViewGizmo(ImDrawList* dl, ImVec2 c, float rad, assets::View& v)
{
    const float yaw = v.yaw * 3.14159265f / 180, pitch = -v.pitch * 3.14159265f / 180;      // as RenderModel
    const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    struct Arm { float dir[3]; const char* name; ImU32 col; float depth; ImVec2 end; bool positive; };
    Arm arms[6] = {{{1, 0, 0}, "x", IM_COL32(230, 70, 60, 255)}, {{0, 1, 0}, "y", IM_COL32(130, 210, 60, 255)},
                   {{0, 0, 1}, "z", IM_COL32(60, 120, 230, 255)}};
    for (int a = 0; a < 3; a++) {
        arms[a].positive = true;
        arms[a + 3] = arms[a];
        arms[a + 3].positive = false;
        for (int k = 0; k < 3; k++)
            arms[a + 3].dir[k] = -arms[a].dir[k];
    }
    for (Arm& a : arms) {
        const float x1 = cy * a.dir[0] - sy * a.dir[2], z1 = sy * a.dir[0] + cy * a.dir[2];
        const float y2 = cp * a.dir[1] - sp * z1;
        a.depth = sp * a.dir[1] + cp * z1;
        a.end = ImVec2(c.x + x1 * rad, c.y - y2 * rad);
    }
    std::sort(arms, arms + 6, [](const Arm& p, const Arm& q) { return p.depth > q.depth; });   // the far ones first
    dl->AddCircleFilled(c, rad + 12 * S(), IM_COL32(30, 30, 30, 90));
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    const Arm* hit = nullptr;
    if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
        for (const Arm& a : arms) {
            const float d2 = (mouse.x - a.end.x) * (mouse.x - a.end.x) + (mouse.y - a.end.y) * (mouse.y - a.end.y);
            if (d2 < 100 * S() * S())
                hit = &a;                               // the nearest to the camera wins: drawn last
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
    if (!hit || !ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        return false;
    // the arm towards the viewer: its depth -1
    const float* d = hit->dir;
    if (d[1] != 0)
        v.pitch = d[1] > 0 ? 89.0f : -89.0f;
    else {
        v.pitch = 0;
        v.yaw = atan2f(-d[0], -d[2]) * 57.29578f;
    }
    return true;
}

// pv: the preview's own state (the Inspector's, or another window's); highlight: a bone drawn brighter; controls: the
// clip's play / time controls above it (the Animation editor has its own); grid: GRID_* flags.
void ModelPreviewOf(const Package* pk, int index, ImVec2 avail, const assets::Clip* clip = nullptr, Preview* pv = nullptr,
                    int highlight = -1, bool controls = true, int grid = 0)
{
    Preview& P = pv ? *pv : s_preview;
    if (!pk || index < 0 || index >= (int)pk->models.size() || avail.x < 16 || avail.y < 16)
        return;
    if (clip && controls) {
        const float y0 = ImGui::GetCursorPosY();
        AnimControls(*clip);
        avail.y -= ImGui::GetCursorPosY() - y0;
        if (avail.y < 16)
            return;
    }
    const assets::Model& base = pk->models[(size_t)index];
    assets::Model posed;
    if (clip)
        posed = assets::PoseModel(base, *clip, s_anim.track, s_anim.u);
    if (highlight >= 0) {
        if (!clip)
            posed = base;
        for (assets::Batch& bt : posed.batches)
            for (assets::Vertex& v : bt.verts)
                if (v.node == highlight) {
                    v.rgba[0] = (uint8_t)std::min(255, v.rgba[0] + 90);
                    v.rgba[1] = (uint8_t)std::min(255, v.rgba[1] + 70);
                    v.rgba[2] = (uint8_t)(v.rgba[2] / 2);
                }
    }
    const assets::Model& m = clip || highlight >= 0 ? posed : base;
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##orbit", avail);
    const std::string key = pk->path + "|" + std::to_string(index);
    if (P.key != key) {
        P.key = key;
        P.view = assets::View();
    }
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0)) {
        const ImVec2 d = ImGui::GetIO().MouseDelta;
        P.view.yaw += d.x * 0.5f;
        P.view.pitch = std::max(-89.0f, std::min(89.0f, P.view.pitch + d.y * 0.5f));
    }
    if (ImGui::IsItemHovered()) {
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0)
            P.view.zoom = std::max(0.2f, std::min(8.0f, P.view.zoom * powf(1.15f, wheel)));
        // double-click resets, but not on the axes (two quick clicks there choose a view twice)
        const ImVec2 m = ImGui::GetIO().MousePos, g(p0.x + avail.x - 52 * S(), p0.y + 48 * S());
        const bool onAxes = (grid & GRID_AXES) && (m.x - g.x) * (m.x - g.x) + (m.y - g.y) * (m.y - g.y) < 50 * 50 * S() * S();
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !onAxes)
            P.view = assets::View();
    }
    const int w = std::min(1536, (int)avail.x), h = std::min(1536, (int)avail.y);
    char state[256];
    snprintf(state, sizeof state, "%s|%.2f|%.2f|%.3f|%dx%d|%s|%d|%.5f|%d|%d|%d", key.c_str(), P.view.yaw, P.view.pitch,
             P.view.zoom, w, h, clip ? clip->path.c_str() : "", s_anim.track, clip ? s_anim.u : 0.0f, highlight, s_clipEdits,
             grid);
    if (P.drawn != state) {
        P.drawn = state;
        std::vector<uint8_t> px;
        assets::Model framed = m;              // framed by the rest pose: the camera stays still while it moves
        memcpy(framed.lo, base.lo, sizeof base.lo);
        memcpy(framed.hi, base.hi, sizeof base.hi);
        std::vector<assets::Line3> lines;
        if (grid & (GRID_X | GRID_Y | GRID_Z))
            GridLines(base, grid, lines);
        assets::RenderModel(*pk, clip || highlight >= 0 ? framed : m, P.view, w, h, 0xff2c2b2a, px,
                            lines.empty() ? nullptr : &lines);
        if (P.id)
            edui_SetImage(P.id, w, h, px.data());
        else
            P.id = edui_NewImage(w, h, px.data());
        P.w = w;
        P.h = h;
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    if (P.w < (int)avail.x || P.h < (int)avail.y)       // a big area: the picture's background round it
        dl->AddRectFilled(p0, ImVec2(p0.x + avail.x, p0.y + avail.y), IM_COL32(0x2a, 0x2b, 0x2c, 255));
    const ImVec2 o(p0.x + (avail.x - P.w) * 0.5f, p0.y + (avail.y - P.h) * 0.5f);
    dl->AddImage(ImTextureRef((ImTextureID)P.id), o, ImVec2(o.x + P.w, o.y + P.h));
    if (grid & GRID_AXES) {
        const float rad = 34 * S();
        ViewGizmo(dl, ImVec2(p0.x + avail.x - rad - 18 * S(), p0.y + rad + 14 * S()), rad, P.view);
    }
    char info[96];
    snprintf(info, sizeof info, "%s  %d triangles", m.name.c_str(), m.triangles);
    dl->AddText(ImVec2(p0.x + 6 * S(), p0.y + 4 * S()), IM_COL32(220, 220, 220, 200), info);
    dl->AddText(ImVec2(p0.x + 6 * S(), p0.y + avail.y - ImGui::GetTextLineHeight() - 4 * S()), IM_COL32(160, 160, 160, 160),
                "drag: turn   wheel: zoom   double-click: reset");
}

// Decoded text of a *_TXT table (docs/formats.md 3): the first language's strings.
std::vector<std::string> TextStrings(const std::vector<uint8_t>& b, bool voice)
{
    std::vector<std::string> out;
    if (b.size() < 8)
        return out;
    const uint16_t langs = (uint16_t)(b[0] | b[1] << 8), count = (uint16_t)(b[2] | b[3] << 8);
    if (langs == 0 || 4 + 4 * (size_t)(langs + 1) > b.size())
        return out;
    auto u32 = [&](size_t o) { return (uint32_t)(b[o] | b[o + 1] << 8 | b[o + 2] << 16 | (uint32_t)b[o + 3] << 24); };
    const uint32_t start = u32(4), end = std::min<uint32_t>(u32(8), (uint32_t)b.size());
    if (start + 2 * (size_t)count > end)
        return out;
    std::vector<uint8_t> block(b.begin() + start, b.begin() + end);
    if (!voice) {                       // one chain over the whole block after the offsets
        uint8_t key = 0xf5;
        for (size_t i = 2 * (size_t)count; i < block.size(); i++) {
            const uint8_t enc = block[i];
            block[i] ^= key;
            key = enc;
        }
    }
    for (uint32_t i = 0; i < count; i++) {
        size_t p = (size_t)(block[2 * i] | block[2 * i + 1] << 8);
        std::string str;
        uint8_t key = 0xf5;
        while (p < block.size()) {
            uint8_t c = block[p++];
            if (voice) {
                const uint8_t enc = c;
                c ^= key;
                key = enc;
            }
            if (!c)
                break;
            str.push_back((char)(c >= 0x20 && c < 0x7f ? c : '?'));
        }
        out.push_back(str);
    }
    return out;
}

void HexDump(const std::vector<uint8_t>& b, size_t max)
{
    for (size_t o = 0; o < b.size() && o < max; o += 16) {
        char line[100];
        int n = snprintf(line, sizeof line, "%06zx ", o);
        for (size_t i = 0; i < 16; i++)
            n += o + i < b.size() ? snprintf(line + n, sizeof line - (size_t)n, " %02x", b[o + i])
                                  : snprintf(line + n, sizeof line - (size_t)n, "   ");
        n += snprintf(line + n, sizeof line - (size_t)n, "  ");
        for (size_t i = 0; i < 16 && o + i < b.size() && n < (int)sizeof line - 1; i++)
            line[n++] = b[o + i] >= 0x20 && b[o + i] < 0x7f ? (char)b[o + i] : '.';
        line[n] = 0;
        ImGui::TextUnformatted(line);
    }
}

// A text file with the numbers of its lines, its comments, words and texts in colours. Only what is seen is drawn.
void CodeView(const std::string& path, const std::vector<uint8_t>& b)
{
    struct Line { uint32_t from, to; bool comment; };       // comment: it begins inside of one that is long
    static std::string was;
    static size_t wasSize;
    static const uint8_t* wasAt;
    static std::vector<Line> lines;
    const bool lua = Extension(path) == ".lua", ini = Extension(path) == ".ini";
    const char* text = (const char*)b.data();
    if (was != path || wasSize != b.size() || wasAt != b.data()) {
        was = path;
        wasSize = b.size();
        wasAt = b.data();
        lines.clear();
        bool comment = false;
        for (uint32_t at = 0; at < b.size();) {
            uint32_t to = at;
            while (to < b.size() && b[to] != '\n')
                to++;
            lines.push_back({at, to > at && b[to - 1] == '\r' ? to - 1 : to, comment});
            for (uint32_t i = at; lua && i + 1 < to; i++)
                if (!comment && i + 4 <= to && memcmp(text + i, "--[[", 4) == 0)
                    comment = true;
                else if (!comment && b[i] == '-' && b[i + 1] == '-')
                    break;
                else if (comment && b[i] == ']' && b[i + 1] == ']')
                    comment = false;
            at = to + 1;
        }
    }
    const ImVec4 plain = ImGui::GetStyleColorVec4(ImGuiCol_Text), dim = ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled);
    const ImVec4 note(0.45f, 0.65f, 0.45f, 1), word(0.55f, 0.70f, 1.0f, 1), quote(0.90f, 0.70f, 0.45f, 1), number(0.75f, 0.85f, 0.60f, 1);
    static const char* const words[] = {"and", "break", "do", "else", "elseif", "end", "false", "for", "function", "goto", "if", "in", "local",
                                        "nil", "not", "or", "repeat", "return", "then", "true", "until", "while"};
    ImGui::BeginChild("##code", ImVec2(0, 0), ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
    const float gutter = ImGui::CalcTextSize("00000").x;
    ImGuiListClipper clip;
    clip.Begin((int)lines.size());
    while (clip.Step())
        for (int n = clip.DisplayStart; n < clip.DisplayEnd; n++) {
            const Line& l = lines[(size_t)n];
            const char *p = text + l.from, *end = text + l.to;
            ImGui::TextDisabled("%4d", n + 1);
            ImGui::SameLine(gutter);
            auto put = [&](const char* to, const ImVec4& col) {
                if (to <= p)
                    return;
                ImGui::PushStyleColor(ImGuiCol_Text, col);
                ImGui::TextUnformatted(p, to);
                ImGui::PopStyleColor();
                ImGui::SameLine(0, 0);
                p = to;
            };
            bool comment = l.comment;
            const char* q = p;
            while (q < end) {
                if (comment) {
                    while (q < end && !(q + 1 < end && q[0] == ']' && q[1] == ']'))
                        q++;
                    q = std::min(end, q + 2);
                    put(q, note);
                    comment = false;
                } else if ((lua && q + 1 < end && q[0] == '-' && q[1] == '-') || (ini && (*q == ';' || *q == '#') && q == text + l.from)) {
                    put(q, plain);
                    if (lua && q + 4 <= end && memcmp(q, "--[[", 4) == 0) {
                        comment = true;
                        q += 4;
                        continue;
                    }
                    q = end;
                    put(q, note);
                } else if (ini && *q == '[' && q == text + l.from) {
                    q = end;
                    put(q, word);
                } else if (lua && (*q == '"' || *q == '\'')) {
                    put(q, plain);
                    const char mark = *q++;
                    while (q < end && *q != mark)
                        q += *q == '\\' && q + 1 < end ? 2 : 1;
                    q = std::min(end, q + 1);
                    put(q, quote);
                } else if (lua && (isalnum((unsigned char)*q) || *q == '_')) {
                    const char* a = q;
                    while (q < end && (isalnum((unsigned char)*q) || *q == '_' || (*q == '.' && isdigit((unsigned char)*a))))
                        q++;
                    const std::string w(a, q);
                    const bool key = std::find(std::begin(words), std::end(words), w) != std::end(words);
                    if (key || isdigit((unsigned char)*a)) {
                        const char* z = q;
                        put(a, plain);
                        put(z, key ? word : number);
                    }
                } else {
                    q++;
                }
            }
            put(end, plain);
            ImGui::NewLine();
        }
    if (lines.empty())
        ImGui::TextColored(dim, "The file is empty.");
    ImGui::EndChild();
}

const std::vector<uint8_t>& FileBytes(const std::string& path)
{
    if (s_file.path != path) {
        s_file = Loaded();
        s_file.path = path;
        assets::ReadPath(path, s_file.bytes);
        if (EndsWith(path, "_TXT"))
            s_file.strings = TextStrings(s_file.bytes, path.find("voice") != std::string::npos);
    }
    return s_file.bytes;
}

const std::vector<Image>* Pictures(const std::string& path)
{
    auto it = s_pictures.find(path);
    if (it == s_pictures.end()) {
        std::vector<Image> v;
        assets::DecodePictureList(FileBytes(path), v);
        it = s_pictures.emplace(path, std::move(v)).first;
    }
    return it->second.empty() ? nullptr : &it->second;
}

// ---- the sound player ----

struct Player {
    std::vector<int16_t> pcm;
    int sample = -1;
    bool loop = true;
} s_player;

// What makes a sound: the asset the Inspector showed last frame, and the one whose sound plays. Playback ends when the
// Inspector no longer shows that asset (another one selected, a record, nothing, the Animator's screen).
std::string s_inspected, s_soundOwner;

std::string ItemKey(const Item& it) { return std::to_string(it.kind) + "|" + it.path + "|" + std::to_string(it.index) + "|" + it.name; }

void StopSounds()
{
    assets::Stop();
    edaudio_SongStop();
    s_soundOwner.clear();
}

// A sound's waveform: per column the lowest and highest value, the loop shaded (loopLen 0: none), where it plays.
void Waveform(const std::vector<int16_t>& pcm, int rate, uint32_t loopStart, uint32_t loopLen, bool playing, ImVec2 avail)
{
    ImVec2 wa = ImGui::GetContentRegionAvail();
    wa.y = std::max(40.0f * S(), std::min(wa.y, avail.y) - 4 * S());
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImGui::Dummy(wa);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, ImVec2(p0.x + wa.x, p0.y + wa.y), IM_COL32(28, 30, 32, 255), 3.0f);
    const size_t n = pcm.size();
    if (n == 0)
        return;
    const float mid = p0.y + wa.y * 0.5f, half = wa.y * 0.45f;
    if (loopLen) {
        const float x0 = p0.x + wa.x * (float)loopStart / n;
        const float x1 = p0.x + wa.x * (float)std::min<size_t>(loopStart + loopLen, n) / n;
        dl->AddRectFilled(ImVec2(x0, p0.y), ImVec2(x1, p0.y + wa.y), IM_COL32(60, 90, 60, 90));
    }
    const int cols = std::max(1, (int)wa.x);
    for (int x = 0; x < cols; x++) {
        const size_t a = n * (size_t)x / cols, b = std::max(a + 1, n * (size_t)(x + 1) / cols);
        int lo = 0, hi = 0;
        for (size_t i = a; i < b && i < n; i++) {
            lo = std::min(lo, (int)pcm[i]);
            hi = std::max(hi, (int)pcm[i]);
        }
        dl->AddLine(ImVec2(p0.x + x + 0.5f, mid - hi / 32768.0f * half), ImVec2(p0.x + x + 0.5f, mid - lo / 32768.0f * half + 1),
                    IM_COL32(120, 220, 120, 255));
    }
    if (playing) {
        const float at = assets::PlayPosition() * rate / n;
        const float x = p0.x + wa.x * std::min(1.0f, at);
        dl->AddLine(ImVec2(x, p0.y), ImVec2(x, p0.y + wa.y), IM_COL32(255, 220, 90, 255), 2.0f * S());
    }
}

void SamplePlayer(int index, ImVec2 avail)
{
    const auto& all = assets::Samples();
    if (index < 0 || index >= (int)all.size())
        return;
    const assets::Sample& smp = all[(size_t)index];
    if (s_player.sample != index) {
        s_player.sample = index;
        assets::SamplePcm(smp, s_player.pcm);
    }
    const bool canLoop = smp.loopLen > 0;
    const int key = 1000 + index;
    const bool playing = assets::Playing() == key;
    if (!assets::CanPlay()) {
        ImGui::TextDisabled("No sound device (or this build has no SDL3).");
    } else {
        if (ImGui::Button(playing ? "Stop" : "Play", ImVec2(70 * S(), 0))) {
            if (playing)
                assets::Stop();
            else
                assets::Play(s_player.pcm, smp.rate, canLoop && s_player.loop ? (int)smp.loopStart : -1, key);
            s_soundOwner = s_inspected;
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!canLoop);
        if (ImGui::Checkbox("Loop", &s_player.loop) && playing)
            assets::SetLoop(s_player.loop ? (int)smp.loopStart : -1);     // off: this pass is the last
        ImGui::EndDisabled();
        ImGui::SameLine();
        const float len = (float)s_player.pcm.size() / (float)std::max(1, smp.rate);
        ImGui::Text("%.2f / %.2f s", playing ? assets::PlayPosition() : 0.0f, len);
    }
    Waveform(s_player.pcm, smp.rate, canLoop ? smp.loopStart : 0, canLoop ? smp.loopLen : 0, playing, avail);
}

// ---- the picker ----

struct Picker {
    bool open = false;
    ImGuiID owner = 0;
    std::string current;
    bool done = false;
    std::string result;
    char filter[64] = "";
    bool all = false;           // every package's models, not only those of the level
} s_pick;

void PickerWindow()
{
    if (!s_pick.open)
        return;
    ImGui::SetNextWindowSize(ImVec2(560 * S(), 520 * S()), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Select Model", &s_pick.open, ImGuiWindowFlags_NoDocking)) {
        ImGui::End();
        return;
    }
    ImGui::SetNextItemWidth(-200 * S());
    if (ImGui::IsWindowAppearing())
        ImGui::SetKeyboardFocusHere();
    ImGui::InputTextWithHint("##filter", "Search", s_pick.filter, sizeof s_pick.filter);
    ImGui::SameLine();
    if (ImGui::RadioButton("Level", !s_pick.all))
        s_pick.all = false;
    ImGui::SameLine();
    if (ImGui::RadioButton("All packages", s_pick.all))
        s_pick.all = true;
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##size", &s.tile, 48, 140, "");
    ImGui::Separator();
    ImGui::BeginChild("##grid", ImVec2(0, -ImGui::GetFrameHeightWithSpacing() * 1.4f));
    const std::string f = Lower(s_pick.filter);
    const int cols = std::max(1, (int)((ImGui::GetContentRegionAvail().x + 6) / ((s.tile + 6) * S())));
    int col = 0;
    std::set<std::string> shown;
    int k = 0;
    auto offer = [&](const std::string& model, const std::string& pkg, int index) {
        if (shown.count(model) || (!f.empty() && Lower(model).find(f) == std::string::npos))
            return;
        shown.insert(model);
        const bool here = InLevel(model);
        if (!s_pick.all && !here)
            return;
        Item it{K_MODEL, model, pkg, index};
        NextTile(col, cols);
        ImGui::PushID(k++);
        const int r = Tile(it, model == s_pick.current, !here,
                           here ? pkg.c_str() : "Not loaded by this level's packages: the game would not find it here.");
        ImGui::PopID();
        if (r == 2 && here) {
            s_pick.result = model;
            s_pick.done = true;
            s_pick.open = false;
        } else if (r == 1) {
            s_pick.current = model;
        }
    };
    // the level's own packages first, then the rest
    for (int pass = 0; pass < 2; pass++)
        for (const assets::PackageInfo& p : assets::PackageList()) {
            const bool own = !s.levelDir.empty() && p.path.compare(0, s.levelDir.size(), s.levelDir) == 0;
            if ((pass == 0) != own)
                continue;
            for (size_t i = 0; i < p.models.size(); i++)
                offer(p.models[i], p.path, (int)i);
        }
    // loaded models no package of the archive names (none expected) still show
    for (const std::string& m : s.loaded)
        if (!shown.count(m))
            offer(m, "", -1);
    ImGui::EndChild();
    const bool here = !s_pick.current.empty() && InLevel(s_pick.current);
    ImGui::BeginDisabled(!here);
    if (ImGui::Button("Select", ImVec2(90 * S(), 0))) {
        s_pick.result = s_pick.current;
        s_pick.done = true;
        s_pick.open = false;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel", ImVec2(90 * S(), 0)))
        s_pick.open = false;
    ImGui::SameLine();
    ImGui::TextDisabled("%s", s_pick.current.empty() ? "double-click to choose" : s_pick.current.c_str());
    ImGui::End();
}

// ---- the folder tree ----

void TreeNode(Folder* f)
{
    ImGuiTreeNodeFlags fl = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick |
                            ImGuiTreeNodeFlags_SpanAvailWidth;
    bool sub = false;
    for (auto& c : f->folders)
        sub |= !c->package;
    if (!sub)
        fl |= ImGuiTreeNodeFlags_Leaf;
    if (f == s.open)
        fl |= ImGuiTreeNodeFlags_Selected;
    if (f->parent == nullptr)
        fl |= ImGuiTreeNodeFlags_DefaultOpen;
    const bool open = ImGui::TreeNodeEx(f->path.empty() ? "##root" : f->path.c_str(), fl, "%s", f->name.c_str());
    if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
        OpenFolder(f);
    if (ImGui::IsItemHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right)) {
        s.menu = {K_FOLDER, f->parent ? f->name : "", f->path, -1};
        s.menuOpen = true;
    }
    if (open) {
        for (auto& c : f->folders)
            if (!c->package)
                TreeNode(c.get());
        ImGui::TreePop();
    }
}

void SearchAll(Folder* f, const std::string& q, std::vector<std::pair<Item, Folder*>>& out)
{
    for (auto& c : f->folders) {
        if (out.size() >= 600)
            return;
        if (Lower(c->name).find(q) != std::string::npos)
            out.push_back({Item{c->package ? K_PACKAGE : K_FOLDER, c->name, c->path, -1}, c.get()});
        SearchAll(c.get(), q, out);
    }
    for (const Item& it : f->items)
        if (out.size() < 600 && Lower(it.name).find(q) != std::string::npos)
            out.push_back({it, f});
}

} // namespace

// ---- public ----

void Frame()
{
    assets::SetMod(ed_State()->mod);
    assets::Update();
    if (s.modsChanged)              // here, before anything of this frame shows a picture that goes
        Refresh();
    if (!editor_Editing())          // a song preview ends with edit mode: the level's sound system is set up again
        edaudio_SongStop();
    // the Inspector showed something else last frame (or nothing): the sound it started stops
    const std::string shown = s_inspected;
    s_inspected.clear();
    if (!s_soundOwner.empty() && shown != s_soundOwner)
        StopSounds();
    RefreshLevel();
    MakeWantedThumbs();
}

void ClearSelection() { s.selected = false; }

void ModsChanged() { s.modsChanged = true; }

void OpenPath(const std::string& path)
{
    s.go = path;
    s.search[0] = 0;
}

bool InspectorActive() { return s.selected; }

bool TestAudio(const char* what)
{
    ShowAnimation(false);                   // the Editor tab: the Project window and the Inspector
    if (!strcmp(what, "jpeg")) {            // every backdrop decodes; the first shown
        int n = 0, ok = 0;
        for (const assets::File& f : assets::Files())
            if (f.group == "data" && Classify(f.path) == K_JPEG) {
                n++;
                if (const Image* im = JpegImage(f.path)) {
                    ok++;
                    if (ok == 1)
                        re_Log("selftest: %s is %dx%d\n", f.path.c_str(), im->w, im->h);
                }
            }
        re_Log("selftest: %d of %d backdrops decoded\n", ok, n);
        return n > 0 && ok == n && TestShow("backdrop", "*JPG");
    }
    if (!strcmp(what, "speech")) {          // every entry decodes, not all silence; the bank shown
        std::vector<uint8_t> bank;
        if (!assets::ReadPath("speech", bank))
            return false;
        const int count = edaudio_SpeechCount(bank.data(), (uint32_t)bank.size());
        int ok = 0;
        double seconds = 0;
        std::vector<int16_t> pcm;
        for (int e = 1; e < count; e++) {
            uint32_t rate = 0;
            const uint32_t n = edaudio_SpeechPcm(bank.data(), (uint32_t)bank.size(), e, nullptr, 0, &rate);
            pcm.assign(n, 0);
            if (n && edaudio_SpeechPcm(bank.data(), (uint32_t)bank.size(), e, pcm.data(), n, &rate) == n) {
                int peak = 0;
                for (int16_t v : pcm)
                    peak = std::max(peak, abs((int)v));
                ok += peak > 256;
                seconds += (double)n / rate;
            }
        }
        re_Log("selftest: %d of %d speech entries decoded with sound, %.0f s in all\n", ok, count - 1, seconds);
        return count > 1 && ok == count - 1 && TestShow("", "*VOX");
    }
    if (!strcmp(what, "song")) {            // a level's song through the game's sequencer
        static std::vector<uint8_t> data;
        if (!TestShow("sound", "action01_SNG") || !assets::ReadPath("sound/action01_SNG", data))
            return false;
        const char* why = edaudio_SongPlay("action01", data.data());
        re_Log("selftest: song %s\n", *why ? why : "started");
        return !*why && edaudio_SongPlaying();
    }
    if (!strcmp(what, "songstop")) {        // still playing after a while; then off
        const bool was = edaudio_SongPlaying() != 0;
        edaudio_SongStop();
        return was;
    }
    return false;
}

bool TestShow(const char* path, const char* name)
{
    if (!strcmp(path, "ping")) {           // as a click on a Model field showing name
        const std::string pkg = assets::PackageOfModel(name, s.levelDir);
        for (const assets::PackageInfo& p : assets::PackageList())
            if (p.path == pkg)
                for (size_t i = 0; i < p.models.size(); i++)
                    if (p.models[i] == name) {
                        Ping(pkg, (int)i, name);
                        return true;
                    }
        return false;
    }
    if (!strcmp(path, "picker")) {
        s_pick.open = true;
        s_pick.owner = 0;
        s_pick.current = name;
        s_pick.done = false;
        return true;
    }
    if (!s.root)
        Build();
    Folder* f = FindFolder(s.root.get(), path);
    if (!f)
        return false;
    OpenFolder(f);
    for (const Item& it : f->items)       // "*TEX": the first of that kind (kKindTag)
        if (name[0] == '*' ? !strcmp(kKindTag[it.kind], name + 1) : it.name == name) {
            Select(it);
            return true;
        }
    return false;
}

bool TestMenu(const char* path, const char* name)
{
    if (!s.root)
        Build();
    Folder* f = FindFolder(s.root.get(), path);
    if (!f)
        return false;
    OpenPath(path);
    s.menu = {f->package ? K_PACKAGE : K_FOLDER, f->name, f->path, -1};
    for (const Item& it : f->items)
        if (it.name == name)
            s.menu = it;
    s.menuOpen = true;
    return !name[0] || s.menu.name == name;
}

void ProjectWindow()
{
    PickerWindow();
    if (!ImGui::Begin("Project")) {
        ImGui::End();
        return;
    }
    if (!s.root)
        Build();
    if (!s.go.empty()) {
        if (Folder* f = FindFolder(s.root.get(), s.go))
            OpenFolder(f);
        s.go.clear();
    }
    // the bar: where we are, the search, the tile size
    std::vector<Folder*> crumbs;
    for (Folder* f = s.open; f; f = f->parent)
        crumbs.insert(crumbs.begin(), f);
    for (size_t i = 0; i < crumbs.size(); i++) {
        if (i)
            ImGui::SameLine(0, 2), ImGui::TextDisabled(">"), ImGui::SameLine(0, 2);
        ImGui::PushID((int)i);
        if (ImGui::SmallButton(crumbs[i]->name.c_str()))
            OpenFolder(crumbs[i]);
        ImGui::PopID();
    }
    ImGui::SameLine();
    const float right = 320 * S();
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(10.0f, ImGui::GetContentRegionAvail().x - right));
    ImGui::SetNextItemWidth(right - 110 * S());
    ImGui::InputTextWithHint("##search", "Search all assets", s.search, sizeof s.search);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    ImGui::SliderFloat("##tile", &s.tile, 48, 140, "");
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("Tile size");

    if (ImGui::BeginTable("##project", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV, ImVec2(0, 0))) {
        ImGui::TableSetupColumn("tree", ImGuiTableColumnFlags_WidthFixed, 220 * S());
        ImGui::TableSetupColumn("grid", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::BeginChild("##tree");
        TreeNode(s.root.get());
        ImGui::EndChild();
        ImGui::TableNextColumn();
        ImGui::BeginChild("##grid");
        const int cols = std::max(1, (int)((ImGui::GetContentRegionAvail().x + 6) / ((s.tile + 6) * S())));
        int col = 0;
        if (s.search[0]) {
            std::vector<std::pair<Item, Folder*>> found;
            SearchAll(s.root.get(), Lower(s.search), found);
            if (found.empty())
                ImGui::TextDisabled("Nothing is called that.");
            for (size_t i = 0; i < found.size(); i++) {
                Item& it = found[i].first;
                NextTile(col, cols);
                ImGui::PushID((int)i);
                const int r = Tile(it, IsSelected(it), false, found[i].second->path.c_str());
                ImGui::PopID();
                if (r == 2 && (it.kind == K_FOLDER || it.kind == K_PACKAGE)) {
                    if (Folder* f = FindFolder(s.root.get(), it.path)) {
                        OpenFolder(f);
                        s.search[0] = 0;
                    }
                } else if (r == 1 && it.kind != K_FOLDER) {
                    if (it.kind == K_PACKAGE) {
                        if (Folder* f = FindFolder(s.root.get(), it.path))
                            AddTextures(f);
                    }
                    Select(it);
                }
            }
        } else if (s.open) {
            Folder* go = nullptr;
            int k = 0;
            for (auto& c : s.open->folders) {
                Item it{c->package ? K_PACKAGE : K_FOLDER, c->name, c->path, -1};
                NextTile(col, cols);
                ImGui::PushID(k++);
                const int r = Tile(it, IsSelected(it), false, c->package ? "a model package: double-click to open" : nullptr);
                ImGui::PopID();
                if (r == 2)
                    go = c.get();
                else if (r == 1 && c->package)
                    Select(it);
            }
            for (const Item& it : s.open->items) {
                NextTile(col, cols);
                ImGui::PushID(k++);
                const bool dim = it.kind == K_MODEL && !s.loaded.empty() && !InLevel(it.name);
                const int r = Tile(it, IsSelected(it), dim, dim ? "not loaded in this level" : nullptr);
                ImGui::PopID();
                if (r)
                    Select(it);
            }
            if (s.open->folders.empty() && s.open->items.empty())
                ImGui::TextDisabled("Empty.");
            if (go)
                OpenFolder(go);
            if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered())
                s.selected = false;
            if (ImGui::IsWindowHovered() && ImGui::IsMouseReleased(ImGuiMouseButton_Right) && !ImGui::IsAnyItemHovered() && !s.menuOpen) {
                s.menu = {s.open->package ? K_PACKAGE : K_FOLDER, s.open->parent ? s.open->name : "", s.open->path, -1};
                s.menuOpen = true;
            }
            if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Backspace) && s.open->parent)
                OpenFolder(s.open->parent);
        }
        ImGui::EndChild();
        ImGui::EndTable();
    }
    if (s.menuOpen) {
        s.menuOpen = false;
        ImGui::OpenPopup("##item");
    }
    ItemMenu();
    ImGui::End();
}

// The Inspector's split: the details above, the preview below, a bar between them to drag.
void BeginDetails(bool preview)
{
    const float bar = 6.0f * S();
    // the preview never takes more than 45 % of the panel: the details above it stay in view
    const float h = preview ? -(std::min(s.previewH * S(), ImGui::GetContentRegionAvail().y * 0.45f) + bar) : 0.0f;
    ImGui::BeginChild("##details", ImVec2(0, h));
}

void EndDetails(bool preview, const char* title)
{
    ImGui::EndChild();
    if (!preview)
        return;
    ImGui::InvisibleButton("##split", ImVec2(-1, 6.0f * S()));
    if (ImGui::IsItemHovered() || ImGui::IsItemActive())
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    if (ImGui::IsItemActive())
        s.previewH = std::max(80.0f, std::min(ImGui::GetWindowHeight() / S() - 120.0f, s.previewH - ImGui::GetIO().MouseDelta.y / S()));
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImGui::GetWindowDrawList()->AddLine(ImVec2(a.x, (a.y + b.y) * 0.5f), ImVec2(b.x, (a.y + b.y) * 0.5f),
                                        ImGui::GetColorU32(ImGuiCol_Separator), 2.0f);
    ImGui::TextDisabled("%s", title);
}

// ---- speech and songs ----

void WavPlayer()
{
    const int key = 40000;
    const bool playing = assets::Playing() == key;
    if (!assets::CanPlay()) {
        ImGui::TextDisabled("No sound device (or this build has no SDL3).");
    } else {
        if (ImGui::Button(playing ? "Stop" : "Play", ImVec2(70 * S(), 0))) {
            if (playing)
                assets::Stop();
            else
                assets::Play(s_wav.pcm, s_wav.rate, -1, key);
            s_soundOwner = s_inspected;
        }
        ImGui::SameLine();
        ImGui::Text("%d Hz  %.2f / %.2f s", s_wav.rate, playing ? assets::PlayPosition() : 0.0f, (float)s_wav.pcm.size() / (float)s_wav.rate);
    }
    Waveform(s_wav.pcm, s_wav.rate, 0, 0, playing, ImGui::GetContentRegionAvail());
}

// The speech bank: its entries with their subtitles (voice_TXT, the same index), the selected one decoded and playable.
void SpeechInspector(const Item& it)
{
    static std::vector<uint8_t> bank;
    static std::vector<std::string> subs;
    static bool loaded = false;
    static int sel = -1, decoded = -1;
    static std::vector<int16_t> pcm;
    static uint32_t rate = 8000;
    static char filter[64] = "";
    if (!loaded) {
        loaded = true;
        assets::ReadPath(it.path, bank);
        std::vector<uint8_t> txt;
        if (assets::ReadPath("voice_TXT", txt))
            subs = TextStrings(txt, true);
    }
    const int count = edaudio_SpeechCount(bank.data(), (uint32_t)bank.size());
    BeginDetails(sel >= 0);
    ImGui::Text("data/speech: %d entries of GSM speech (MORT streams), %u bytes", count, (unsigned)bank.size());
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##find", "Find in the subtitles", filter, sizeof filter);
    std::string want = filter;
    for (char& c : want)
        c = (char)tolower((unsigned char)c);
    bool playNow = false;
    if (ImGui::BeginTable("##speech", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingFixedFit,
                          ImVec2(0, std::max(120 * S(), ImGui::GetContentRegionAvail().y)))) {
        ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 40 * S());
        ImGui::TableSetupColumn("Subtitle", ImGuiTableColumnFlags_WidthStretch);
        for (int e = 1; e < count; e++) {             // entry 0: a one-frame silent stub
            const std::string& sub = e < (int)subs.size() ? subs[(size_t)e] : std::string();
            if (!want.empty()) {
                std::string low = sub;
                for (char& c : low)
                    c = (char)tolower((unsigned char)c);
                if (low.find(want) == std::string::npos && std::to_string(e).find(want) == std::string::npos)
                    continue;
            }
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::PushID(e);
            char num[16];
            snprintf(num, sizeof num, "%d", e);
            if (ImGui::Selectable(num, sel == e, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowDoubleClick)) {
                sel = e;
                playNow = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
            }
            ImGui::TableNextColumn();
            ImGui::TextWrapped("%s", sub.empty() ? "(no subtitle)" : sub.c_str());
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    EndDetails(sel >= 0, "Preview");
    if (sel < 0)
        return;
    if (decoded != sel) {
        decoded = sel;
        pcm.clear();
        const uint32_t n = edaudio_SpeechPcm(bank.data(), (uint32_t)bank.size(), sel, nullptr, 0, &rate);
        pcm.resize(n);
        if (!n || edaudio_SpeechPcm(bank.data(), (uint32_t)bank.size(), sel, pcm.data(), n, &rate) != n)
            pcm.clear();
    }
    const int key = 50000 + sel;
    const bool playing = assets::Playing() == key;
    if (pcm.empty())
        ImGui::TextDisabled("Entry %d could not be decoded.", sel);
    else if (!assets::CanPlay())
        ImGui::TextDisabled("No sound device (or this build has no SDL3).");
    else {
        if (ImGui::Button(playing ? "Stop" : "Play", ImVec2(70 * S(), 0)) || (playNow && !playing)) {
            if (playing)
                assets::Stop();
            else
                assets::Play(pcm, (int)rate, -1, key);
            s_soundOwner = s_inspected;
        }
        ImGui::SameLine();
        ImGui::Text("Entry %d  %u Hz  %.2f / %.2f s", sel, rate, playing ? assets::PlayPosition() : 0.0f,
                    (float)pcm.size() / (float)rate);
    }
    Waveform(pcm, (int)rate, 0, 0, playing, ImGui::GetContentRegionAvail());
}

// A *_SNG song, played by the game's own MusyX sequencer (the level's sound system, which runs while it is edited).
void SongInspector(const Item& it)
{
    static std::vector<uint8_t> playingData;       // the song being played: the sequencer reads it while it plays
    static std::string playingPath, status;
    const std::vector<uint8_t>& b = FileBytes(it.path);
    const std::string file = it.path.substr(it.path.rfind('/') + 1);
    const std::string name = file.size() > 4 ? file.substr(0, file.size() - 4) : file;     // without _SNG
    const bool playing = edaudio_SongPlaying() && playingPath == it.path;
    BeginDetails(false);
    ImGui::Text("%s, %u bytes", it.path.c_str(), (unsigned)b.size());
    ImGui::Text("A MusyX song: 64 tracks of patterns, 384 ticks a quarter note");
    if (!editor_Editing())
        ImGui::TextDisabled("Open a level to play songs: they play on its sound system.");
    else {
        if (ImGui::Button(playing ? "Stop" : "Play", ImVec2(70 * S(), 0))) {
            if (playing) {
                edaudio_SongStop();
                status.clear();
            } else {
                edaudio_SongStop();                     // the old one is off before its data goes
                playingData = b;
                playingPath = it.path;
                status = edaudio_SongPlay(name.c_str(), playingData.data());
                s_soundOwner = s_inspected;
                if (!status.empty())
                    playingPath.clear();
            }
        }
        ImGui::SameLine();
        if (playing)
            ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.5f, 1), "Playing (it loops as in the game)");
        else if (!status.empty())
            ImGui::TextColored(ImVec4(1, 0.7f, 0.4f, 1), "%s", status.c_str());
    }
    Note("Played through the game's sequencer and the instruments of its song group in proj_SND, as the game plays it. "
         "The level's own music stays silent while you edit.");
    ImGui::SeparatorText("Bytes");
    HexDump(b, 2048);
    EndDetails(false, "");
}

void Inspector()
{
    const Item it = s.sel;
    s_inspected = ItemKey(it);
    ImGui::TextColored(ImColor(kKindColour[it.kind]), "%s", kKindName[it.kind]);
    ImGui::SameLine();
    ImGui::TextUnformatted(it.name.c_str());
    ImGui::Separator();
    switch (it.kind) {
    case K_MODEL: {
        const Package* pk = assets::GetPackage(it.path);
        const bool ok = pk->error.empty() && it.index >= 0 && it.index < (int)pk->models.size();
        BeginDetails(ok);
        ImGui::Text("Package: %s", it.path.c_str());
        if (!ok) {
            ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", pk->error.empty() ? "not in the package" : pk->error.c_str());
            EndDetails(false, "");
            break;
        }
        const assets::Model& m = pk->models[(size_t)it.index];
        if (InLevel(m.name))
            ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.5f, 1), "Loaded in this level: actors can use it");
        else
            ImGui::TextColored(ImVec4(0.9f, 0.7f, 0.4f, 1), "Not loaded in this level");
        ImGui::Text("%d triangles, %d nodes, %d materials", m.triangles, m.nodes, (int)m.batches.size());
        ImGui::Text("Size %.2f x %.2f x %.2f", m.hi[0] - m.lo[0], m.hi[1] - m.lo[1], m.hi[2] - m.lo[2]);
        // its animation clips: one chosen plays in the preview (double-click: select the clip)
        const std::vector<std::string> clips = assets::ClipsOfModel(m.name);
        bool clipHere = false;
        if (!clips.empty()) {
            ImGui::SeparatorText("Animations");
            if (ImGui::Selectable("(rest pose)", s_anim.clip.empty()))
                PlayClip("");
            for (const std::string& c : clips) {
                clipHere |= c == s_anim.clip;
                const std::string label = c.substr(c.rfind('/') + 1);
                if (ImGui::Selectable(label.c_str(), c == s_anim.clip, ImGuiSelectableFlags_AllowDoubleClick)) {
                    PlayClip(c);
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                        Select(Item{K_ANIM, label, c, -1});
                }
            }
        }
        ImGui::SeparatorText("Textures");
        std::set<int> used;
        for (const assets::Batch& bt : m.batches)
            if (bt.texture >= 0)
                used.insert(bt.texture);
        if (used.empty())
            ImGui::TextDisabled("none (vertex colours only)");
        for (int t : used) {
            const Image& im = pk->textures[(size_t)t];
            ImGui::PushID(t);
            if (const Thumb* th = ImageThumb("T|" + it.path + "|" + std::to_string(t), im)) {
                if (ImGui::ImageButton("##t", ImTextureRef((ImTextureID)th->id), ImVec2(32 * S(), 32 * S())))
                    Select(Item{K_TEXTURE, im.name, it.path, t});
                ImGui::SameLine();
            }
            ImGui::Text("%s  %dx%d %s", im.name.c_str(), im.w, im.h, assets::TextureKindName(im.flags));
            ImGui::PopID();
        }
        if (clipHere && ImGui::Button("Edit in the Animator"))
            OpenAnimation(s_anim.clip);
        Note("Drag the model from the Project window onto an actor's Model field.");
        EndDetails(true, "Preview");
        ModelPreviewOf(pk, it.index, ImGui::GetContentRegionAvail(), clipHere ? ShownClip(s_anim.clip) : nullptr);
        break;
    }
    case K_ANIM: {
        const assets::Clip* c = assets::GetClip(it.path);
        const std::string model = assets::ClipModel(it.path);
        const std::string pkPath = model.empty() ? "" : assets::PackageOfModel(model, s.levelDir);
        const Package* pk = pkPath.empty() ? nullptr : assets::GetPackage(pkPath);
        int index = -1;
        for (size_t i = 0; pk && i < pk->models.size(); i++)
            if (pk->models[i].name == model)
                index = (int)i;
        const bool ok = c->error.empty() && index >= 0;
        BeginDetails(ok);
        if (!c->error.empty())
            ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", c->error.c_str());
        else {
            ImGui::Text("Model: ");
            ImGui::SameLine(0, 0);
            if (index >= 0) {
                if (ImGui::SmallButton(model.c_str()))       // as the Model field: show it in the Project window
                    Ping(pkPath, index, model);
                if (ImGui::IsItemHovered())
                    ImGui::SetTooltip("%s\nClick: show it in the Project window", pkPath.c_str());
            } else
                ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s (not found)", model.c_str());
            ImGui::Text("%d track%s, %d keys", (int)c->tracks.size(), c->tracks.size() == 1 ? "" : "s", c->keys);
            for (size_t t = 0; t < c->tracks.size(); t++) {
                const assets::ClipTrack& tr = c->tracks[t];
                ImGui::PushID((int)t);
                char head[64];
                snprintf(head, sizeof head, "Track %d: %d nodes", (int)t, (int)tr.nodes.size());
                if (ImGui::TreeNode(head)) {
                    ImGui::TextDisabled("unknown fields: %08x %08x %04x", tr.unk04, tr.unk08, tr.unk0c);
                    const assets::Model* mm = pk ? &pk->models[(size_t)index] : nullptr;
                    const int first = mm && tr.nodes.size() + 1 == mm->bones.size() ? 1 : 0;
                    if (ImGui::BeginTable("##nodes", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
                        ImGui::TableSetupColumn("Node");
                        ImGui::TableSetupColumn("Keys");
                        ImGui::TableSetupColumn("Animates");
                        ImGui::TableHeadersRow();
                        for (size_t n = 0; n < tr.nodes.size(); n++) {
                            const assets::ClipNode& cn = tr.nodes[n];
                            const size_t b = n + (size_t)first;
                            ImGui::TableNextRow();
                            ImGui::TableNextColumn();
                            ImGui::TextUnformatted(mm && b < mm->bones.size() ? mm->bones[b].name.c_str() : "?");
                            ImGui::TableNextColumn();
                            ImGui::Text("%d", (int)cn.times.size());
                            ImGui::TableNextColumn();
                            ImGui::Text("%s%s%s%s", cn.flags & 1 ? "pivot " : "", cn.flags & 2 ? "scale " : "",
                                        cn.flags & 4 ? "rotation " : "", cn.flags & 8 ? "position" : "");
                        }
                        ImGui::EndTable();
                    }
                    ImGui::TreePop();
                }
                ImGui::PopID();
            }
            Note("The game plays this clip on its walker by name; the walker's speed sets how long a run of it takes.");
            if (ImGui::Button("Edit in the Animator"))
                OpenAnimation(it.path);
        }
        EndDetails(ok, "Preview");
        if (ok) {
            PlayClip(it.path);
            ModelPreviewOf(pk, index, ImGui::GetContentRegionAvail(), ShownClip(it.path));
        }
        break;
    }
    case K_TEXTURE: {
        const Package* pk = assets::GetPackage(it.path);
        const bool ok = it.index >= 0 && it.index < (int)pk->textures.size() && pk->textures[(size_t)it.index].w > 0;
        BeginDetails(ok);
        ImGui::Text("Package: %s", it.path.c_str());
        if (ok) {
            const Image& im = pk->textures[(size_t)it.index];
            ImGui::Text("%d x %d, %s", im.w, im.h, assets::TextureKindName(im.flags));
            ImGui::Text("Flags 0x%04x%s%s", im.flags, im.flags & 0x4000 ? ", colour key" : "",
                        im.flags & 0x8000 ? ", alpha" : "");
            std::string users;
            for (const assets::Model& m : pk->models)
                for (const assets::Batch& bt : m.batches)
                    if (bt.texture == it.index && users.find(m.name + " ") == std::string::npos) {
                        users += m.name + " ";
                        break;
                    }
            ImGui::TextWrapped("Used by: %s", users.empty() ? "-" : users.c_str());
        }
        EndDetails(ok, "Preview");
        if (ok) {
            const Image& im = pk->textures[(size_t)it.index];
            if (const Thumb* th = ImageThumb("T|" + it.path + "|" + std::to_string(it.index), im))
                FitImage(th->id, th->w, th->h, ImGui::GetContentRegionAvail(), true);
        }
        break;
    }
    case K_PACKAGE: {
        BeginDetails(false);
        const Package* pk = assets::GetPackage(it.path);
        ImGui::Text("%s_HOB / _HMT", it.path.c_str());
        if (!pk->error.empty())
            ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "%s", pk->error.c_str());
        ImGui::Text("%d models, %d textures, %d materials", (int)pk->models.size(), (int)pk->textures.size(),
                    (int)pk->materials.size());
        if (!s.levelDir.empty() && it.path.compare(0, s.levelDir.size(), s.levelDir) == 0)
            ImGui::TextColored(ImVec4(0.5f, 0.9f, 0.5f, 1), "This level's own package");
        ImGui::SeparatorText("Models");
        for (size_t i = 0; i < pk->models.size(); i++)
            if (ImGui::Selectable(pk->models[i].name.c_str()))
                Select(Item{K_MODEL, pk->models[i].name, it.path, (int)i});
        EndDetails(false, "");
        break;
    }
    case K_SAMPLE: {
        const auto& all = assets::Samples();
        const bool ok = it.index >= 0 && it.index < (int)all.size();
        BeginDetails(ok);
        if (ok) {
            const assets::Sample& smp = all[(size_t)it.index];
            ImGui::Text("Sample %d of sound/samp_SND", smp.id);
            ImGui::Text("%d Hz, %u samples (%.2f s), 16-bit mono", smp.rate, smp.frames, (float)smp.frames / std::max(1, smp.rate));
            if (smp.loopLen)
                ImGui::Text("Loops from %u, %u samples", smp.loopStart, smp.loopLen);
            else
                ImGui::TextDisabled("Plays once");
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("In the game a sound effect plays samples through its MusyX macro (pitch, envelope), so an "
                               "effect can sound different from its raw sample.");
            ImGui::PopStyleColor();
        }
        EndDetails(ok, "Preview");
        if (ok)
            SamplePlayer(it.index, ImGui::GetContentRegionAvail());
        break;
    }
    case K_PICTURES: {
        const std::vector<Image>* pics = Pictures(it.path);
        BeginDetails(pics != nullptr);
        ImGui::Text("%s, %u bytes", it.path.c_str(), (unsigned)FileBytes(it.path).size());
        static int frame = 0;
        static bool play = true;
        static double last = 0;
        if (pics) {
            ImGui::Text("%d picture%s, %d x %d, %s", (int)pics->size(), pics->size() == 1 ? "" : "s", (*pics)[0].w,
                        (*pics)[0].h, assets::TextureKindName((*pics)[0].flags));
            if (pics->size() > 1) {
                ImGui::Checkbox("Play", &play);
                ImGui::SameLine();
                ImGui::SetNextItemWidth(-1);
                ImGui::SliderInt("##frame", &frame, 0, (int)pics->size() - 1);
            }
        } else {
            ImGui::TextDisabled("Not a list of pictures the editor can read.");
            HexDump(FileBytes(it.path), 512);
        }
        EndDetails(pics != nullptr, "Preview");
        if (pics) {
            if (play && pics->size() > 1 && ImGui::GetTime() - last > 1.0 / 12) {
                last = ImGui::GetTime();
                frame++;
            }
            frame = frame < 0 || frame >= (int)pics->size() ? 0 : frame;
            const Image& im = (*pics)[(size_t)frame];
            if (const Thumb* th = ImageThumb("P|" + it.path + "|" + std::to_string(frame), im))
                FitImage(th->id, th->w, th->h, ImGui::GetContentRegionAvail(), true);
        }
        break;
    }
    case K_TEXT: {
        FileBytes(it.path);
        BeginDetails(false);
        ImGui::Text("%s: %d strings (the first language)", it.path.c_str(), (int)s_file.strings.size());
        if (ImGui::BeginTable("##strings", 2, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
            ImGui::TableSetupColumn("#", ImGuiTableColumnFlags_WidthFixed, 40 * S());
            ImGui::TableSetupColumn("text");
            ImGuiListClipper clip;
            clip.Begin((int)s_file.strings.size());
            while (clip.Step())
                for (int i = clip.DisplayStart; i < clip.DisplayEnd; i++) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::TextDisabled("%d", i);
                    ImGui::TableNextColumn();
                    ImGui::TextWrapped("%s", s_file.strings[(size_t)i].c_str());
                }
            ImGui::EndTable();
        }
        EndDetails(false, "");
        break;
    }
    case K_JPEG: {
        const Image* im = JpegImage(it.path);
        BeginDetails(im != nullptr);
        ImGui::Text("%s, %u bytes", it.path.c_str(), (unsigned)FileBytes(it.path).size());
        if (im && im->flags == 0xffff) {
            ImGui::Text("%d x %d JPEG", im->w, im->h);
            Note("A backdrop of the front end's menus (frontend/backdrop.c decodes it with the game's own JPEG reader).");
        } else if (im) {
            ImGui::Text("%d x %d, %s", im->w, im->h, assets::TextureKindName(im->flags));
            Note("A raw picture: a cutscene's or a menu's, cut into tiles as the game shows it (Cutscene_CreateBackdrop).");
        } else
            Note("Not a picture this preview can read.");
        EndDetails(im != nullptr, "Preview");
        if (im)
            if (const Thumb* th = ImageThumb("J|" + it.path, *im))
                FitImage(th->id, th->w, th->h, ImGui::GetContentRegionAvail(), false);
        break;
    }
    case K_SHIP: {
        const std::string mod = ModOf(it.path);
        BeginDetails(false);
        ImGui::Text("The settings of the ship of mods/%s", mod.c_str());
        if (ImGui::Button("Show in the hangar"))
            hangar_ui::OpenMod(mod);
        ImGui::SameLine();
        if (ImGui::Button("Export as mod package..."))
            hangar_ui::ExportMod(mod);
        CodeView(it.path, FileBytes(it.path));
        EndDetails(false, "");
        break;
    }
    case K_PLAIN: {
        const std::vector<uint8_t>& b = FileBytes(it.path);
        BeginDetails(false);
        ImGui::Text("%s, %u bytes", it.path.c_str(), (unsigned)b.size());
        const std::string mod = ModOf(it.path);
        if (it.path == "mods/" + mod + "/ship.lua") {
            Note("The script of the mod's ship (docs/mods.md). What it prints and its errors go to the Console.");
            if (ImGui::Button("Show in the hangar"))
                hangar_ui::OpenMod(mod);
        }
        if (ImGui::Button("Copy")) {
            const std::string all(b.begin(), b.end());
            ImGui::SetClipboardText(all.c_str());
        }
        ImGui::SameLine();
        if (ImGui::Button("Read again"))
            s_file = Loaded();
        else
            CodeView(it.path, b);
        EndDetails(false, "");
        break;
    }
    case K_WAV: {
        if (s_wav.path != it.path) {
            s_wav = Wav();
            s_wav.path = it.path;
            s_wav.wrong = assets::ReadWav(it.path, s_wav.pcm, s_wav.rate);
        }
        BeginDetails(!s_wav.pcm.empty());
        ImGui::Text("%s, %u bytes", it.path.c_str(), (unsigned)FileBytes(it.path).size());
        const std::string root = "mods/" + ModOf(it.path) + "/";
        if (!s_wav.wrong.empty())
            ImGui::TextColored(ImVec4(1, 0.5f, 0.4f, 1), "The game cannot play it: %s", s_wav.wrong.c_str());
        if (it.path.compare(0, root.size() + 7, root + "hangar/") == 0)
            Note("Said about the mod's ship in the hangar. The files of this folder are played in the order of their names, up to four.");
        else if (it.path.compare(0, root.size() + 7, root + "speech/") == 0)
            Note("Played in place of the game's line with this number: the entries of \"speech\" in the Project window.");
        else
            Note("The game only plays the sounds in a mod's folders \"hangar\" and \"speech\" (docs/mods.md).");
        EndDetails(!s_wav.pcm.empty(), "Preview");
        if (!s_wav.pcm.empty())
            WavPlayer();
        break;
    }
    case K_TGA: {
        const Image* im = TargaImage(it.path);
        BeginDetails(im != nullptr);
        ImGui::Text("%s, %u bytes", it.path.c_str(), (unsigned)FileBytes(it.path).size());
        if (im) {
            static const char* const colours[] = {"", "grey", "grey and alpha", "colour", "colour and alpha"};
            ImGui::Text("%d x %d Targa, %s", im->w, im->h, colours[im->flags <= 4 ? im->flags : 0]);
        } else {
            Note("Not a Targa picture that the editor can read.");
            HexDump(FileBytes(it.path), 512);
        }
        EndDetails(im != nullptr, "Preview");
        if (im)
            if (const Thumb* th = ImageThumb("A|" + it.path, *im))
                FitImage(th->id, th->w, th->h, ImGui::GetContentRegionAvail(), true);
        break;
    }
    case K_SPEECH:
        SpeechInspector(it);
        break;
    case K_SONG:
        SongInspector(it);
        break;
    default: {
        const std::vector<uint8_t>& b = FileBytes(it.path);
        BeginDetails(false);
        ImGui::Text("%s", it.path.c_str());
        ImGui::Text("%u bytes", (unsigned)b.size());
        if (it.kind == K_LEVEL)
            Note("Part of a level: the editor edits it when that level is open.");
        ImGui::SeparatorText("Bytes");
        HexDump(b, 4096);
        EndDetails(false, "");
        break;
    }
    }
}

bool ModelField(const char* label, const char* current, std::string& chosen)
{
    ImGui::PushID(label);
    const ImGuiID id = ImGui::GetID("##field");
    bool changed = false;
    const std::string cur = current ? current : "";
    const std::string pkg = cur.empty() ? "" : assets::PackageOfModel(cur, s.levelDir);
    int index = -1;
    for (const assets::PackageInfo& p : assets::PackageList())
        if (p.path == pkg)
            for (size_t i = 0; i < p.models.size(); i++)
                if (p.models[i] == cur)
                    index = (int)i;
    const float h = 44.0f * S();
    ImGui::BeginGroup();
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float w = ImGui::CalcItemWidth();
    ImGui::InvisibleButton("##box", ImVec2(w, h));
    const bool hoverBox = ImGui::IsItemHovered();
    const bool clickBox = ImGui::IsItemClicked();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(a, ImVec2(a.x + w, a.y + h), ImGui::GetColorU32(hoverBox ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg), 3.0f);
    const Thumb* t = index >= 0 ? ModelThumb(pkg, index) : nullptr;
    if (t && t->id)
        DrawThumb(dl, t, ImVec2(a.x + 2 * S(), a.y + 2 * S()), h - 4 * S());
    else
        DrawIcon(dl, ImVec2(a.x + 2 * S(), a.y + 2 * S()), h - 4 * S(), K_MODEL);
    const bool here = cur.empty() || InLevel(cur);
    dl->AddText(ImVec2(a.x + h + 4 * S(), a.y + 4 * S()), here ? ImGui::GetColorU32(ImGuiCol_Text) : IM_COL32(255, 140, 110, 255),
                cur.empty() ? "None (Model)" : cur.c_str());
    dl->AddText(ImVec2(a.x + h + 4 * S(), a.y + 4 * S() + ImGui::GetTextLineHeight()), ImGui::GetColorU32(ImGuiCol_TextDisabled),
                !here ? "not loaded in this level" : pkg.empty() ? "" : pkg.c_str());
    // the picker's button at the right end
    const float bw = 22.0f * S();
    const ImVec2 bmin(a.x + w - bw - 3 * S(), a.y + (h - bw) * 0.5f), bmax(bmin.x + bw, bmin.y + bw);
    const bool overButton = ImGui::IsMouseHoveringRect(bmin, bmax);
    dl->AddCircle(ImVec2((bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f), bw * 0.35f,
                  overButton ? IM_COL32(255, 255, 255, 255) : IM_COL32(170, 170, 170, 255), 0, 2.0f * S());
    dl->AddCircleFilled(ImVec2((bmin.x + bmax.x) * 0.5f, (bmin.y + bmax.y) * 0.5f), bw * 0.12f,
                        overButton ? IM_COL32(255, 255, 255, 255) : IM_COL32(170, 170, 170, 255));
    if (clickBox && !overButton && index >= 0) {
        // as Unity's: a click shows the model in the Project window, a double-click selects it
        Ping(pkg, index, cur);
        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
            Select({K_MODEL, cur, pkg, index});
    }
    if (clickBox) {
        if (overButton) {
            s_pick.open = true;
            s_pick.owner = id;
            s_pick.current = cur;
            s_pick.filter[0] = 0;
            s_pick.done = false;
            ImGui::SetWindowFocus("Select Model");
        }
    }
    if (hoverBox && !overButton)
        ImGui::SetTooltip("%s\nClick: show it in the Project window. Double-click: select it.\nDrop a model here from the Project window, or click the circle to choose one.",
                          cur.empty() ? "No model" : cur.c_str());
    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    ImGui::EndGroup();
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* pl = ImGui::AcceptDragDropPayload("ED_MODEL")) {
            const std::string m = (const char*)pl->Data;
            if (InLevel(m)) {
                chosen = m;
                changed = m != cur;
            } else {
                ed_SetStatus("%s is not loaded in this level: the game would not find it", m.c_str());
            }
        }
        ImGui::EndDragDropTarget();
    }
    if (s_pick.done && s_pick.owner == id) {
        s_pick.done = false;
        chosen = s_pick.result;
        changed = chosen != cur;
    }
    ImGui::PopID();
    return changed;
}

void ModelPreview(const char* model, float height)
{
    if (!model || !model[0])
        return;
    const std::string pkg = assets::PackageOfModel(model, s.levelDir);
    if (pkg.empty())
        return;
    const Package* pk = assets::GetPackage(pkg);
    for (size_t i = 0; i < pk->models.size(); i++)
        if (pk->models[i].name == model) {
            ImVec2 avail = ImGui::GetContentRegionAvail();
            if (height > 0)
                avail.y = std::min(avail.y, height);
            ModelPreviewOf(pk, (int)i, avail);
            return;
        }
}

// ---- the Animation window ----

namespace {

bool s_showAnim = false;
bool s_focusAnim = false;
bool s_animFocused = false;
Preview s_animPreview;

// The model a clip moves, found once per clip.
struct ClipModelRef {
    std::string clip, pkg;
    const Package* pk = nullptr;
    int index = -1;
    int first = 0;              // clip node n is bone n + first
} s_cm;

const ClipModelRef& ModelOfClip(const std::string& clip)
{
    if (s_cm.clip == clip)
        return s_cm;
    s_cm = ClipModelRef();
    s_cm.clip = clip;
    const std::string model = assets::ClipModel(clip);
    s_cm.pkg = model.empty() ? "" : assets::PackageOfModel(model, s.levelDir);
    s_cm.pk = s_cm.pkg.empty() ? nullptr : assets::GetPackage(s_cm.pkg);
    for (size_t i = 0; s_cm.pk && i < s_cm.pk->models.size(); i++)
        if (s_cm.pk->models[i].name == model)
            s_cm.index = (int)i;
    const assets::Clip* c = assets::GetClip(clip);
    if (s_cm.index >= 0 && !c->tracks.empty() &&
        c->tracks[0].nodes.size() + 1 == s_cm.pk->models[(size_t)s_cm.index].bones.size())
        s_cm.first = 1;
    return s_cm;
}

const std::vector<std::string>& AllClips()
{
    static std::vector<std::string> all;
    static bool done = false;
    if (!done) {
        done = true;
        for (const assets::File& f : assets::Files())
            if (f.group == "data" && assets::IsClipPath(f.path))
                all.push_back(f.path);
        std::sort(all.begin(), all.end());
    }
    return all;
}

void OpenForEdit(const std::string& clip)
{
    s_edit = AnimEdit();
    s_edit.path = clip;
    const assets::Clip* c = assets::GetClip(clip);
    s_edit.clip = *c;
    PlayClip(clip);
    s_clipEdits++;
}

assets::ClipTrack* EditTrack()
{
    if (s_edit.path.empty() || s_anim.track < 0 || s_anim.track >= (int)s_edit.clip.tracks.size())
        return nullptr;
    return &s_edit.clip.tracks[(size_t)s_anim.track];
}

void PushUndo()
{
    s_edit.undo.push_back(s_edit.clip);
    if (s_edit.undo.size() > 200)
        s_edit.undo.erase(s_edit.undo.begin());
    s_edit.redo.clear();
}

void Edited()
{
    s_edit.dirty = true;
    s_clipEdits++;
    const std::string why = assets::CheckClip(s_edit.clip);
    s_edit.status = why.empty() ? "" : "Not playable by the game: " + why;
}

void UndoRedo(bool redo)
{
    std::vector<assets::Clip>& from = redo ? s_edit.redo : s_edit.undo;
    std::vector<assets::Clip>& to = redo ? s_edit.undo : s_edit.redo;
    if (from.empty())
        return;
    to.push_back(s_edit.clip);
    s_edit.clip = from.back();
    from.pop_back();
    s_edit.sel.clear();
    Edited();
}

int PlayheadTime() { return (int)(std::max(0.0f, std::min(1.0f, s_anim.u)) * 4096.0f + 0.5f); }

// Keys at the playhead: on the selected node, or on every node when none is selected.
void AddKeysAtPlayhead()
{
    assets::ClipTrack* tr = EditTrack();
    if (!tr)
        return;
    PushUndo();
    s_edit.sel.clear();
    for (int n = 0; n < (int)tr->nodes.size(); n++)
        if (s_edit.node < 0 || s_edit.node == n)
            s_edit.sel.push_back({n, assets::AddKey(tr->nodes[(size_t)n], PlayheadTime())});
    Edited();
}

void DeleteSelectedKeys()
{
    assets::ClipTrack* tr = EditTrack();
    if (!tr || s_edit.sel.empty())
        return;
    PushUndo();
    // from the last key of each node backwards, so the indices stay right
    std::vector<std::pair<int, int>> sel = s_edit.sel;
    std::sort(sel.begin(), sel.end(), [](auto& a, auto& b) { return a.first != b.first ? a.first < b.first : a.second > b.second; });
    int kept = 0;
    for (auto& [n, k] : sel)
        if (n < (int)tr->nodes.size() && !assets::DeleteKey(tr->nodes[(size_t)n], k))
            kept++;
    s_edit.sel.clear();
    Edited();
    if (kept)
        s_edit.status = "A node's first key stays: the game reads it before any time.";
}

bool Save()
{
    const std::string why = assets::CheckClip(s_edit.clip);
    if (!why.empty()) {
        s_edit.status = "Not saved: " + why;
        return false;
    }
    if (!assets::WriteModFile(s_edit.path, assets::WriteClip(s_edit.clip))) {
        s_edit.status = "Could not write " + assets::ModFilePath(s_edit.path);
        return false;
    }
    assets::ReloadClip(s_edit.path);
    s_edit.dirty = false;
    s_edit.status = "Saved " + assets::ModFilePath(s_edit.path) + " (the game plays it from the next level start)";
    ed_SetStatus("saved %s", assets::ModFilePath(s_edit.path).c_str());
    return true;
}

// Quaternion (xyzw) to angles about x, y, z in degrees, turned in that order, and back.
void QuatToEuler(const double q[4], float e[3])
{
    const double x = q[0], y = q[1], z = q[2], w = q[3], n = sqrt(x * x + y * y + z * z + w * w);
    const double X = x / n, Y = y / n, Z = z / n, W = w / n;
    e[0] = (float)(atan2(2 * (W * X + Y * Z), 1 - 2 * (X * X + Y * Y)) * 57.29577951);
    const double s = std::max(-1.0, std::min(1.0, 2 * (W * Y - Z * X)));
    e[1] = (float)(asin(s) * 57.29577951);
    e[2] = (float)(atan2(2 * (W * Z + X * Y), 1 - 2 * (Y * Y + Z * Z)) * 57.29577951);
}

void EulerToQuat(const float e[3], double q[4])
{
    const double r = e[0] * 0.00872664626, p = e[1] * 0.00872664626, y = e[2] * 0.00872664626;
    const double cr = cos(r), sr = sin(r), cp = cos(p), sp = sin(p), cy = cos(y), sy = sin(y);
    q[3] = cr * cp * cy + sr * sp * sy;
    q[0] = sr * cp * cy - cr * sp * sy;
    q[1] = cr * sp * cy + sr * cp * sy;
    q[2] = cr * cp * sy - sr * sp * cy;
}

// The selected key's values, edited in the file's own terms.
void KeyPanel(assets::ClipTrack& tr)
{
    if (s_edit.node < 0 || s_edit.node >= (int)tr.nodes.size()) {
        Note("Select a node on the left, or a key in the sheet.");
        return;
    }
    assets::ClipNode& n = tr.nodes[(size_t)s_edit.node];
    int key = -1;
    if (s_edit.sel.size() == 1 && s_edit.sel[0].first == s_edit.node)
        key = s_edit.sel[0].second;
    if (key < 0) {
        ImGui::Text("%d keys", (int)n.times.size());
        if (ImGui::Button("Add key at the playhead"))
            AddKeysAtPlayhead();
        Note("Select one key to change its values. Values between keys come from the keys either side.");
        return;
    }
    ImGui::Text("Key %d of %d", key + 1, (int)n.times.size());
    // its time, in seconds of the run shown
    float sec = n.times[(size_t)key] / 4096.0f * s_anim.seconds;
    ImGui::BeginDisabled(key == 0);
    if (ImGui::DragFloat("Time", &sec, 0.005f, 0.0f, s_anim.seconds, "%.3f s")) {
        if (ImGui::IsItemActivated() || !s_edit.dragPushed) {
            PushUndo();
            s_edit.dragPushed = true;
        }
        assets::MoveKey(n, key, (int)(sec / std::max(0.001f, s_anim.seconds) * 4096.0f + 0.5f));
        Edited();
    }
    ImGui::EndDisabled();
    if (key == 0 && ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("A node's first key stays at the start: the game reads it before any time.");
    const assets::KeyValues v = assets::NodeValuesAt(n, key, 0);
    const auto field = [&](const char* label, int channel, const double* vals, int count, float unit, const char* fmt,
                           float speed) {
        float f[4];
        for (int i = 0; i < count; i++)
            f[i] = (float)(vals[i] / unit);
        bool changed = count == 3 ? ImGui::DragFloat3(label, f, speed, 0, 0, fmt) : false;
        if (ImGui::IsItemActivated())
            PushUndo();
        if (changed) {
            double out[4];
            for (int i = 0; i < count; i++)
                out[i] = f[i] * unit;
            assets::SetKeyValue(n, key, channel, out);
            Edited();
        }
        if (!(n.flags & channel) && ImGui::IsItemHovered())
            ImGui::SetTooltip("One value for all of this node's keys.\nChanging it here gives every key its own value.");
    };
    field("Position", assets::CH_POSITION, v.pos, 3, 256.0f, "%.3f", 0.01f);
    // the turn as angles; the key keeps it as a quaternion
    {
        float e[3];
        QuatToEuler(v.rot, e);
        const bool changed = ImGui::DragFloat3("Rotation", e, 0.25f, 0, 0, "%.1f°");
        if (ImGui::IsItemActivated())
            PushUndo();
        if (changed) {
            double q[4];
            EulerToQuat(e, q);
            // the same hemisphere as the key before: the game's slerp does not take the short way by itself
            if (key > 0) {
                const assets::KeyValues p = assets::NodeValuesAt(n, key - 1, 0);
                if (p.rot[0] * q[0] + p.rot[1] * q[1] + p.rot[2] * q[2] + p.rot[3] * q[3] < 0)
                    for (double& c : q)
                        c = -c;
            }
            for (double& c : q)
                c *= 4096.0;
            assets::SetKeyValue(n, key, assets::CH_ROTATION, q);
            Edited();
        }
        if (!(n.flags & assets::CH_ROTATION) && ImGui::IsItemHovered())
            ImGui::SetTooltip("One value for all of this node's keys.\nChanging it here gives every key its own value.");
    }
    field("Scale", assets::CH_SCALE, v.scale, 3, 4096.0f, "%.3f", 0.005f);
    field("Pivot", assets::CH_PIVOT, v.pivot, 3, 256.0f, "%.3f", 0.01f);
    Note("Pivot: the point it turns about. Position: where it moves to after turning.");
}

// The sheet: a row per node, its keys as diamonds over the clip's time; the playhead across.
void DopeSheet(assets::ClipTrack& tr, const assets::Model* model, int first, float namesW, float height)
{
    const float rowH = ImGui::GetFrameHeight(), rulerH = ImGui::GetFrameHeight();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float totalW = ImGui::GetContentRegionAvail().x;
    const float sheetX = origin.x + namesW, sheetW = std::max(40.0f, totalW - namesW - 12 * S());
    const auto xOf = [&](int t) { return sheetX + 6 * S() + t / 4096.0f * (sheetW - 12 * S()); };
    const auto tOf = [&](float x) { return (int)((x - sheetX - 6 * S()) / std::max(1.0f, sheetW - 12 * S()) * 4096.0f + 0.5f); };
    ImDrawList* dl = ImGui::GetWindowDrawList();

    // the ruler: seconds of the run shown; drag on it to move the playhead
    ImGui::SetCursorScreenPos(ImVec2(sheetX, origin.y));
    ImGui::InvisibleButton("##ruler", ImVec2(sheetW, rulerH));
    if (ImGui::IsItemActive()) {
        s_anim.u = std::max(0.0f, std::min(1.0f, tOf(ImGui::GetIO().MousePos.x) / 4096.0f));
        s_anim.playing = false;
    }
    dl->AddRectFilled(ImVec2(sheetX, origin.y), ImVec2(sheetX + sheetW, origin.y + rulerH), IM_COL32(40, 40, 44, 255));
    const float secs = std::max(0.1f, s_anim.seconds);
    float step = 0.1f;
    while (step / secs * (sheetW - 12 * S()) < 50 * S())
        step *= step < 0.2f ? 2.5f : 2.0f;
    for (float x = 0; x <= secs + 1e-4f; x += step) {
        const float px = xOf((int)(x / secs * 4096.0f));
        dl->AddLine(ImVec2(px, origin.y + rulerH * 0.6f), ImVec2(px, origin.y + rulerH), IM_COL32(150, 150, 150, 255));
        char lab[16];
        snprintf(lab, sizeof lab, "%.2f", x);
        dl->AddText(ImVec2(px + 2 * S(), origin.y), IM_COL32(170, 170, 170, 255), lab);
    }

    // the rows, scrolling under the ruler
    ImGui::SetCursorScreenPos(ImVec2(origin.x, origin.y + rulerH));
    ImGui::BeginChild("##rows", ImVec2(totalW, std::max(rowH, height - rulerH)), ImGuiChildFlags_None);
    ImDrawList* rl = ImGui::GetWindowDrawList();
    const ImGuiIO& io = ImGui::GetIO();
    const float hit = 7 * S();
    for (int n = 0; n < (int)tr.nodes.size(); n++) {
        assets::ClipNode& cn = tr.nodes[(size_t)n];
        ImGui::PushID(n);
        const ImVec2 row = ImGui::GetCursorScreenPos();
        // the node's name, indented by its depth in the model
        int depth = 0;
        const int bone = n + first;
        std::string name = "node " + std::to_string(n);
        if (model && bone < (int)model->bones.size()) {
            name = model->bones[(size_t)bone].name;
            for (int p = model->bones[(size_t)bone].parent; p >= 0 && depth < 20; p = model->bones[(size_t)p].parent)
                depth++;
        }
        if ((n & 1) == 0)
            rl->AddRectFilled(row, ImVec2(row.x + totalW, row.y + rowH), IM_COL32(255, 255, 255, 8));
        ImGui::SetCursorScreenPos(ImVec2(row.x + depth * 8 * S(), row.y));
        if (ImGui::Selectable(name.c_str(), s_edit.node == n, 0, ImVec2(namesW - depth * 8 * S() - 4 * S(), rowH))) {
            s_edit.node = s_edit.node == n ? -1 : n;
            s_edit.sel.clear();
        }
        // the keys
        ImGui::SetCursorScreenPos(ImVec2(sheetX, row.y));
        ImGui::InvisibleButton("##keys", ImVec2(sheetW, rowH));
        const bool hovered = ImGui::IsItemHovered();
        int under = -1;
        if (hovered)
            for (int k = 0; k < (int)cn.times.size(); k++)
                if (fabsf(io.MousePos.x - xOf(cn.times[(size_t)k])) < hit)
                    under = k;
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
            s_edit.node = n;
            if (under >= 0) {
                const std::pair<int, int> me(n, under);
                const bool in = std::find(s_edit.sel.begin(), s_edit.sel.end(), me) != s_edit.sel.end();
                if (io.KeyCtrl || io.KeyShift) {
                    if (in)
                        s_edit.sel.erase(std::find(s_edit.sel.begin(), s_edit.sel.end(), me));
                    else
                        s_edit.sel.push_back(me);
                } else if (!in)
                    s_edit.sel = {me};
                // a drag may follow: the selected keys' times now
                s_edit.dragging = true;
                s_edit.dragPushed = false;
                s_edit.dragX = io.MousePos.x;
                s_edit.dragTimes.clear();
                for (auto& [sn, sk] : s_edit.sel)
                    s_edit.dragTimes.push_back(sn < (int)tr.nodes.size() && sk < (int)tr.nodes[(size_t)sn].times.size()
                                                   ? tr.nodes[(size_t)sn].times[(size_t)sk]
                                                   : 0);
            } else {
                s_edit.sel.clear();
                s_anim.u = std::max(0.0f, std::min(1.0f, tOf(io.MousePos.x) / 4096.0f));   // as on the ruler
                s_anim.playing = false;
            }
        }
        if (hovered && under < 0 && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            PushUndo();
            const int k = assets::AddKey(cn, std::max(0, std::min(4096, tOf(io.MousePos.x))));
            s_edit.sel = {{n, k}};
            Edited();
        }
        if (hovered && under >= 0) {
            ImGui::SetTooltip("%s, key %d at %.3f s\nDrag to move, Ctrl+click to add to the selection,\nDel to delete, "
                              "double-click empty space to add",
                              name.c_str(), under + 1, cn.times[(size_t)under] / 4096.0f * s_anim.seconds);
        }
        if (ImGui::BeginPopupContextItem("##keymenu")) {
            if (ImGui::MenuItem("Add key here")) {
                PushUndo();
                s_edit.sel = {{n, assets::AddKey(cn, PlayheadTime())}};
                Edited();
            }
            if (ImGui::MenuItem("Delete selected keys", "Del", false, !s_edit.sel.empty()))
                DeleteSelectedKeys();
            ImGui::EndPopup();
        }
        for (int k = 0; k < (int)cn.times.size(); k++) {
            const float x = xOf(cn.times[(size_t)k]), y = row.y + rowH * 0.5f, r = 5 * S();
            const bool sel = std::find(s_edit.sel.begin(), s_edit.sel.end(), std::pair<int, int>(n, k)) != s_edit.sel.end();
            const ImVec2 d[4] = {ImVec2(x, y - r), ImVec2(x + r, y), ImVec2(x, y + r), ImVec2(x - r, y)};
            rl->AddConvexPolyFilled(d, 4, sel ? IM_COL32(90, 170, 255, 255) : k == under ? IM_COL32(230, 230, 230, 255)
                                                                                         : IM_COL32(180, 180, 180, 255));
            rl->AddPolyline(d, 4, IM_COL32(20, 20, 20, 255), 1.0f * S(), ImDrawFlags_Closed);
        }
        ImGui::PopID();
        ImGui::SetCursorScreenPos(ImVec2(row.x, row.y + rowH));
    }
    ImGui::Dummy(ImVec2(1, 1));
    // dragging the selected keys
    if (s_edit.dragging) {
        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
            s_edit.dragging = false;
        else if (fabsf(io.MousePos.x - s_edit.dragX) > 2 && s_edit.dragTimes.size() == s_edit.sel.size()) {
            if (!s_edit.dragPushed) {
                PushUndo();
                s_edit.dragPushed = true;
            }
            const int dt = (int)((io.MousePos.x - s_edit.dragX) / std::max(1.0f, sheetW - 12 * S()) * 4096.0f);
            // to the right: the later keys first, so each has room
            std::vector<size_t> order(s_edit.sel.size());
            for (size_t i = 0; i < order.size(); i++)
                order[i] = i;
            std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
                return dt > 0 ? s_edit.dragTimes[a] > s_edit.dragTimes[b] : s_edit.dragTimes[a] < s_edit.dragTimes[b];
            });
            for (size_t i : order) {
                auto [n, k] = s_edit.sel[i];
                if (n < (int)tr.nodes.size())
                    assets::MoveKey(tr.nodes[(size_t)n], k, s_edit.dragTimes[i] + dt);
            }
            Edited();
        }
    }
    ImGui::EndChild();
    // the playhead, over ruler and rows
    const float px = xOf(PlayheadTime());
    ImGui::GetWindowDrawList()->AddLine(ImVec2(px, origin.y), ImVec2(px, origin.y + height), IM_COL32(255, 80, 70, 255),
                                        2.0f * S());
}

} // namespace

bool AnimationShown() { return s_showAnim; }

bool TestAnim(const char* what)
{
    if (!strcmp(what, "open")) {           // atat_walk in the window, in front
        if (assets::HasModFile("imp_stuff/atat_walk"))
            return false;                   // the mod has its own: the test leaves it alone
        s_pick.open = false;
        s_showAnim = true;
        s_focusAnim = true;
        OpenForEdit("imp_stuff/atat_walk");
        s_anim.playing = false;
        s_anim.u = 0.3f;
        return true;
    }
    assets::ClipTrack* tr = EditTrack();
    if (!tr)
        return false;
    if (!strcmp(what, "key")) {            // a leg's node and its second key, as clicked
        s_edit.node = -1;
        const ClipModelRef& cm = ModelOfClip(s_edit.path);
        const assets::Model* m = cm.index >= 0 ? &cm.pk->models[(size_t)cm.index] : nullptr;
        for (int n = 0; n < (int)tr->nodes.size() && s_edit.node < 0; n++)
            if (tr->nodes[(size_t)n].times.size() > 3 && (tr->nodes[(size_t)n].flags & assets::CH_ROTATION) && m &&
                n + cm.first < (int)m->bones.size() && m->bones[(size_t)(n + cm.first)].parent > 0)
                s_edit.node = n;
        if (s_edit.node < 0)
            return false;
        s_edit.sel = {{s_edit.node, 1}};
        return true;
    }
    if (!strcmp(what, "edit")) {           // the key turned 25 degrees more about x, as dragged in the panel
        if (s_edit.sel.size() != 1)
            return false;
        auto [n, k] = s_edit.sel[0];
        assets::ClipNode& cn = tr->nodes[(size_t)n];
        const assets::KeyValues v = assets::NodeValuesAt(cn, k, 0);
        float e[3];
        QuatToEuler(v.rot, e);
        e[0] += 25.0f;
        double q[4];
        EulerToQuat(e, q);
        for (double& c : q)
            c *= 4096.0;
        PushUndo();
        assets::SetKeyValue(cn, k, assets::CH_ROTATION, q);
        Edited();
        s_anim.u = cn.times[(size_t)k] / 4096.0f;
        return s_edit.dirty;
    }
    if (!strcmp(what, "add")) {            // a key at the playhead on the node
        s_anim.u = 0.55f;
        const size_t before = tr->nodes[(size_t)s_edit.node].times.size();
        AddKeysAtPlayhead();
        return tr->nodes[(size_t)s_edit.node].times.size() == before + 1;
    }
    if (!strcmp(what, "undo")) {           // the added key gone again; the turn stays
        const size_t before = tr->nodes[(size_t)s_edit.node].times.size();
        UndoRedo(false);
        return EditTrack()->nodes[(size_t)s_edit.node].times.size() + 1 == before && s_edit.dirty;
    }
    if (!strcmp(what, "save")) {           // into the mod; read back, it is the edited clip
        if (!Save())
            return false;
        std::vector<uint8_t> b;
        assets::Clip back;
        FILE* f = assets::Open(assets::ModFilePath(s_edit.path), "rb");
        if (!f)
            return false;
        fseek(f, 0, SEEK_END);
        b.resize((size_t)ftell(f));
        fseek(f, 0, SEEK_SET);
        const bool read = fread(b.data(), 1, b.size(), f) == b.size();
        fclose(f);
        return read && assets::ParseClip(b, back) && assets::WriteClip(back) == assets::WriteClip(s_edit.clip) &&
               assets::GetClip(s_edit.path)->keys == s_edit.clip.keys;
    }
    if (!strcmp(what, "clean")) {          // the mod's copy removed: the game's clip again
        const bool had = assets::RemoveModFile(s_edit.path);
        assets::ReloadClip(s_edit.path);
        OpenForEdit(s_edit.path);
        return had && !assets::HasModFile(s_edit.path);
    }
    return false;
}
void ShowAnimation(bool show) { s_showAnim = show; }
bool AnimationFocused() { return s_showAnim; }      // the whole screen is it

void AnimationWindow()
{
    s_animFocused = false;
    if (!s_showAnim)
        return;
    // the whole screen under the menu bar, over the status bar: the model on top, its keys below
    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, vp->WorkSize.y - ImGui::GetFrameHeight() - console::PanelHeight()));
    if (s_focusAnim) {
        ImGui::SetNextWindowFocus();
        s_focusAnim = false;
    }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImVec4 bg = ImGui::GetStyleColorVec4(ImGuiCol_WindowBg);
    bg.w = 1.0f;                                    // opaque: the level is not seen through it
    ImGui::PushStyleColor(ImGuiCol_WindowBg, bg);
    ImGui::Begin("Animator###animeditor", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();
    // the keys are its own while it is up, unless a menu or popup has them
    s_animFocused = !ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
    // it follows the clip played in the Inspector, unless it has unsaved edits
    if (!s_anim.clip.empty() && s_anim.clip != s_edit.path && !s_edit.dirty)
        OpenForEdit(s_anim.clip);
    // the toolbar (the Editor tab in the menu bar goes back to the level; the clip's edits stay until saved or reverted)
    ImGui::SetNextItemWidth(260 * S());
    if (ImGui::BeginCombo("##clip", s_edit.path.empty() ? "Choose a clip" : s_edit.path.c_str())) {
        for (const std::string& c : AllClips())
            if (ImGui::Selectable(c.c_str(), c == s_edit.path)) {
                if (s_edit.dirty && c != s_edit.path)
                    s_edit.status = "Save or revert the changes to " + s_edit.path + " first.";
                else
                    OpenForEdit(c);
            }
        ImGui::EndCombo();
    }
    if (s_edit.path.empty()) {
        Note("Choose a clip above, or select one (or a walker's model) in the Project window.");
        ImGui::End();
        return;
    }
    assets::ClipTrack* tr = EditTrack();
    const ClipModelRef& cm = ModelOfClip(s_edit.path);
    const assets::Model* model = cm.index >= 0 ? &cm.pk->models[(size_t)cm.index] : nullptr;
    ImGui::SameLine();
    if (ImGui::Button("Add key"))
        AddKeysAtPlayhead();
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("A key at the playhead on the selected node (all nodes when none is selected)");
    ImGui::SameLine();
    ImGui::BeginDisabled(s_edit.sel.empty());
    if (ImGui::Button("Delete keys"))
        DeleteSelectedKeys();
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(s_edit.undo.empty());
    if (ImGui::Button("Undo"))
        UndoRedo(false);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(s_edit.redo.empty());
    if (ImGui::Button("Redo"))
        UndoRedo(true);
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!s_edit.dirty);
    if (ImGui::Button("Save"))
        Save();
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        ImGui::SetTooltip("Into %s (Ctrl+S)", assets::ModFilePath(s_edit.path).c_str());
    ImGui::SameLine();
    if (ImGui::Button("Revert")) {
        const std::string p = s_edit.path;
        OpenForEdit(p);
        s_edit.status = "Changes dropped";
    }
    ImGui::EndDisabled();
    if (assets::HasModFile(s_edit.path)) {
        ImGui::SameLine();
        if (ImGui::Button("Use the game's")) {
            assets::RemoveModFile(s_edit.path);
            assets::ReloadClip(s_edit.path);
            const std::string p = s_edit.path;
            OpenForEdit(p);
            s_edit.status = "The mod's copy removed: the game's own clip again";
        }
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Delete the mod's copy (%s)", assets::ModFilePath(s_edit.path).c_str());
    }
    ImGui::SameLine();
    ImGui::TextColored(s_edit.dirty ? ImVec4(1, 0.8f, 0.4f, 1) : ImVec4(0.6f, 0.6f, 0.6f, 1), "%s%s",
                       s_edit.dirty ? "unsaved " : "", s_edit.status.c_str());
    // keys from the keyboard
    const ImGuiIO& io = ImGui::GetIO();
    if (s_animFocused && !io.WantTextInput) {
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z))
            UndoRedo(false);
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y))
            UndoRedo(true);
        if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S) && s_edit.dirty)
            Save();
        if (ImGui::IsKeyPressed(ImGuiKey_Delete))
            DeleteSelectedKeys();
        if (ImGui::IsKeyPressed(ImGuiKey_Space, false))
            s_anim.playing = !s_anim.playing;
    }
    if (!tr) {
        ImGui::End();
        return;
    }

    // the view's own bar: the grids and the axes
    static int s_grid = GRID_Y | GRID_AXES;
    static float s_previewFrac = 0.58f;
    ImGui::Separator();
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Grid");
    const char* gridNames[3] = {"X", "Y", "Z"};
    const char* gridTips[3] = {"The plane across X (through the model's origin): seen from the side",
                               "The floor, under the rest pose: seen from above or at an angle",
                               "The plane across Z (through the model's origin): seen from the front or back"};
    const ImVec4 gridCols[3] = {ImVec4(0.75f, 0.27f, 0.24f, 1), ImVec4(0.40f, 0.68f, 0.28f, 1), ImVec4(0.28f, 0.45f, 0.82f, 1)};
    for (int a = 0; a < 3; a++) {
        ImGui::SameLine();
        const bool on = (s_grid & (1 << a)) != 0;
        ImGui::PushStyleColor(ImGuiCol_Button, on ? gridCols[a] : ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        if (ImGui::Button(gridNames[a], ImVec2(ImGui::GetFrameHeight() * 1.3f, 0)))
            s_grid ^= 1 << a;
        ImGui::PopStyleColor();
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("%s", gridTips[a]);
    }
    ImGui::SameLine();
    bool axes = (s_grid & GRID_AXES) != 0;
    if (ImGui::Checkbox("Axes", &axes))
        s_grid ^= GRID_AXES;
    ImGui::SameLine();
    if (ImGui::Button("Reset view"))
        s_animPreview.view = assets::View();

    // the preview, the width of the screen; a bar under it to drag
    const float splitH = 6 * S();
    const float transportH = ImGui::GetFrameHeightWithSpacing() * (s_edit.clip.tracks.size() > 1 ? 2 : 1) + 4 * S();
    const float restH = ImGui::GetContentRegionAvail().y;
    const float previewH = std::max(80 * S(), std::min(restH - splitH - transportH - 120 * S(), restH * s_previewFrac));
    ImGui::BeginChild("##preview", ImVec2(0, previewH), ImGuiChildFlags_None,
                      ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    if (model) {
        const int bone = s_edit.node >= 0 ? s_edit.node + cm.first : -1;
        ModelPreviewOf(cm.pk, cm.index, ImGui::GetContentRegionAvail(), &s_edit.clip, &s_animPreview, bone, false, s_grid);
    } else
        Note("Its model was not found.");
    ImGui::EndChild();
    ImGui::InvisibleButton("##split", ImVec2(-1, splitH));
    if (ImGui::IsItemActive() && restH > 0)
        s_previewFrac = std::max(0.15f, std::min(0.85f, s_previewFrac + io.MouseDelta.y / restH));
    if (ImGui::IsItemHovered() || ImGui::IsItemActive())
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    {
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImGui::GetWindowDrawList()->AddLine(ImVec2(a.x, (a.y + b.y) * 0.5f), ImVec2(b.x, (a.y + b.y) * 0.5f),
                                            ImGui::IsItemActive() ? IM_COL32(200, 200, 200, 255) : IM_COL32(80, 80, 86, 255),
                                            2.0f * S());
    }

    // the transport: play, loop, length, the time (moves the clip on while playing)
    AnimControls(s_edit.clip);

    // the sheet (names and keys) and the selected key's values beside it
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float panelW = std::min(380 * S(), avail.x * 0.3f);
    const float sheetW = std::max(100.0f, avail.x - panelW - ImGui::GetStyle().ItemSpacing.x);
    ImGui::BeginChild("##sheet", ImVec2(sheetW, avail.y), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    DopeSheet(*tr, model, cm.first, std::min(220 * S(), sheetW * 0.3f), avail.y);
    ImGui::EndChild();
    ImGui::SameLine();
    ImGui::BeginChild("##key", ImVec2(panelW, avail.y), ImGuiChildFlags_Borders);
    ImGui::PushItemWidth(-ImGui::CalcTextSize("Position").x - 8 * S());
    KeyPanel(*tr);
    ImGui::PopItemWidth();
    ImGui::EndChild();
    ImGui::End();
}

void OpenAnimation(const std::string& clip)
{
    if (!clip.empty() && clip != s_edit.path) {
        if (s_edit.dirty)
            s_edit.status = "Save or revert the changes to " + s_edit.path + " first.";
        else {
            PlayClip(clip);
            OpenForEdit(clip);
        }
    }
    s_showAnim = true;
    s_focusAnim = true;
}

} // namespace asset_ui
