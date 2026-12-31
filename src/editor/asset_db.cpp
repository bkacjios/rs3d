// RE_EDITOR: the game's assets read and decoded for the editor (see asset_db.h). Plain C++ and stdio: Linux and Windows.
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <filesystem>
#include <map>
#include <memory>

#if defined(RE_SDL) || defined(__linux__)
#define ASSETS_SDL 1
#include <SDL3/SDL.h>
#endif

#include "editor/asset_db.h"
#include "main/wav.h"

extern "C" const char* ed_ArchiveDir(void);    // editor_pack.c: the game's data folder (DATA/OUT)
extern "C" void re_Log(const char* fmt, ...);
extern "C" void re_LogAt(int level, const char* fmt, ...);     // 1: a warning (re/hook.h)
#ifndef _WIN32
extern "C" void linux_FilePath(char* out, const char* path);   // linux/files.c: the game's Windows path -> a path here
#endif

namespace assets {

// The game's relative paths (DATA\OUT, mods\<mod>) are where the game's own file calls find them: on Linux the game's
// folder, with the names' case as the disk has it.
std::string HostPath(const std::string& path)
{
#ifdef _WIN32
    return path;
#else
    char p[1024];   // LINUX_PATH
    linux_FilePath(p, path.c_str());
    return p;
#endif
}

FILE* Open(const std::string& path, const char* mode) { return fopen(HostPath(path).c_str(), mode); }

bool ShowFolder(const std::string& path)
{
    std::error_code ec;
    const std::filesystem::path host = HostPath(path);
    std::filesystem::create_directories(host, ec);
    const std::filesystem::path full = std::filesystem::absolute(host, ec);
    if (ec)
        return false;
#ifdef ASSETS_SDL
    std::string url = "file://";
    const std::u8string text = full.generic_u8string();
    if (text.empty() || text[0] != u8'/')
        url += '/';                     // a drive's letter
    for (const char8_t c : text) {
        char code[4];
        snprintf(code, sizeof code, "%%%02X", (unsigned)c);
        url += (c < 128 && isalnum((int)c)) || strchr("/:._-~", (int)c) ? std::string(1, (char)c) : std::string(code);
    }
    return SDL_OpenURL(url.c_str());
#else
    return false;
#endif
}

namespace {

uint16_t U16(const uint8_t* b, size_t o) { return (uint16_t)(b[o] | b[o + 1] << 8); }
uint32_t U32(const uint8_t* b, size_t o) { return b[o] | b[o + 1] << 8 | b[o + 2] << 16 | (uint32_t)b[o + 3] << 24; }
int16_t S16(const uint8_t* b, size_t o) { return (int16_t)U16(b, o); }
float F32(const uint8_t* b, size_t o)
{
    uint32_t u = U32(b, o);
    float f;
    memcpy(&f, &u, 4);
    return f;
}
std::string CStr(const uint8_t* b, size_t size, size_t o, size_t n)
{
    std::string s;
    for (size_t i = 0; i < n && o + i < size && b[o + i]; i++)
        s.push_back((char)b[o + i]);
    return s;
}
bool EndsWith(const std::string& s, const char* tail)
{
    const size_t n = strlen(tail);
    return s.size() >= n && s.compare(s.size() - n, n, tail) == 0;
}

// ---- the archive ----

std::vector<File> s_files;
bool s_filesRead;
std::string s_dat;          // DATA.DAT's path
std::string s_mod;
size_t s_numArchive;        // of s_files, the rest are the mods'
std::vector<std::string> s_modFolders;

FILE* OpenEither(const std::string& dir, const char* upper, const char* lower, std::string* path)
{
    for (const char* n : {upper, lower}) {
        std::string p = dir.empty() ? n : dir + "/" + n;
        if (FILE* f = Open(p, "rb")) {
            if (path)
                *path = p;
            return f;
        }
    }
    return nullptr;
}

void ReadArchive()
{
    s_filesRead = true;
    std::string dir = ed_ArchiveDir();
    for (char& c : dir)
        if (c == '\\')
            c = '/';
    while (!dir.empty() && dir.back() == '/')
        dir.pop_back();
    FILE* h = OpenEither(dir, "DATA.HDR", "data.hdr", nullptr);
    FILE* d = OpenEither(dir, "DATA.DAT", "data.dat", &s_dat);
    if (!h || !d) {
        re_LogAt(1, "assets: no DATA.HDR / DATA.DAT in %s\n", dir.c_str());
        if (h) fclose(h);
        if (d) fclose(d);
        return;
    }
    std::vector<uint8_t> hdr;
    uint8_t buf[4096];
    for (size_t n; (n = fread(buf, 1, sizeof buf, h)) > 0;)
        hdr.insert(hdr.end(), buf, buf + n);
    fclose(h);
    for (size_t r = 0; r + 32 <= hdr.size(); r += 32) {
        const std::string group = CStr(hdr.data(), hdr.size(), r, 28);
        const uint32_t base = U32(hdr.data(), r + 28);
        uint8_t gh[8];
        if (fseek(d, (long)base, SEEK_SET) != 0 || fread(gh, 1, 8, d) != 8)
            continue;
        const uint32_t dirSize = U32(gh, 4) & 0x7fffffff;
        std::vector<uint8_t> dirBytes(dirSize);
        if (fseek(d, (long)(base + U32(gh, 0)), SEEK_SET) != 0 || fread(dirBytes.data(), 1, dirSize, d) != dirSize)
            continue;
        // a flattened tree: a directory's entry counts itself and everything below it (childBytes / 32)
        std::vector<std::pair<uint32_t, std::string>> stack;    // (end index, name)
        const uint32_t n = dirSize / 32;
        for (uint32_t i = 0; i < n; i++) {
            while (!stack.empty() && stack.back().first <= i)
                stack.pop_back();
            const uint8_t* e = dirBytes.data() + i * 32;
            const std::string name = CStr(e, 32, 16, 16);
            if (e[12] & 0x80) {
                const uint32_t cnt = U16(e, 14) >> 5;
                stack.push_back({i + (cnt ? cnt : 1), name});
                continue;
            }
            File f;
            f.group = group;
            for (auto& s : stack)
                f.path += s.second + "/";
            f.path += name;
            f.offset = base + U32(e, 0);
            f.size = U32(e, 4);
            s_files.push_back(std::move(f));
        }
    }
    fclose(d);
    re_Log("assets: %u files in %s\n", (unsigned)s_files.size(), s_dat.c_str());
}

// The files in the mods' folders, after the archive's.
void ReadMods()
{
    namespace fs = std::filesystem;
    s_files.resize(s_numArchive);
    s_modFolders.clear();
    std::error_code ec;
    const fs::path mods = HostPath("mods");
    for (fs::directory_iterator it(mods, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        const std::string name = it->path().filename().string();
        if (it->is_directory(e2) && !name.empty() && name[0] != '_' && name[0] != '.')
            s_modFolders.push_back(name);
    }
    std::sort(s_modFolders.begin(), s_modFolders.end());
    for (const std::string& name : s_modFolders) {
        std::vector<File> found;
        for (fs::recursive_directory_iterator it(mods / name, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code e2;
            if (!it->is_regular_file(e2))
                continue;
            File f;
            f.group = "mods";
            f.path = "mods/" + name + "/" + it->path().lexically_relative(mods / name).generic_string();
            f.size = (uint32_t)it->file_size(e2);
            found.push_back(std::move(f));
        }
        std::sort(found.begin(), found.end(), [](const File& a, const File& b) { return a.path < b.path; });
        s_files.insert(s_files.end(), found.begin(), found.end());
    }
}

bool ReadLoose(const std::string& path, std::vector<uint8_t>& out)
{
    FILE* f = Open(path, "rb");
    if (!f)
        return false;
    out.clear();
    uint8_t buf[65536];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        out.insert(out.end(), buf, buf + n);
    fclose(f);
    return true;
}

} // namespace

const std::vector<File>& Files()
{
    if (!s_filesRead) {
        ReadArchive();
        s_numArchive = s_files.size();
        ReadMods();
    }
    return s_files;
}

const std::vector<std::string>& ModFolders()
{
    Files();
    return s_modFolders;
}

const File* FindFile(const std::string& path)
{
    for (const File& f : Files())
        if (f.path == path)
            return &f;
    return nullptr;
}

void SetMod(const char* mod) { s_mod = mod ? mod : ""; }

std::string ModFilePath(const std::string& path)
{
    return s_mod.empty() ? "" : "mods/" + s_mod + "/data/" + path;
}

bool WriteModFile(const std::string& path, const std::vector<uint8_t>& bytes)
{
    const std::string full = ModFilePath(path);
    if (full.empty())
        return false;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(HostPath(full)).parent_path(), ec);
    FILE* f = Open(full, "wb");
    if (!f)
        return false;
    const bool ok = fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return fclose(f) == 0 && ok;
}

bool RemoveModFile(const std::string& path)
{
    const std::string full = ModFilePath(path);
    return !full.empty() && remove(HostPath(full).c_str()) == 0;
}

bool HasModFile(const std::string& path)
{
    const std::string full = ModFilePath(path);
    FILE* f = full.empty() ? nullptr : Open(full, "rb");
    if (f)
        fclose(f);
    return f != nullptr;
}

static bool ReadArchived(const File& f, std::vector<uint8_t>& out)
{
    FILE* d = Open(s_dat, "rb");
    if (!d)
        return false;
    out.resize(f.size);
    const bool ok = fseek(d, (long)f.offset, SEEK_SET) == 0 && fread(out.data(), 1, f.size, d) == f.size;
    fclose(d);
    return ok;
}

bool Read(const File& f, std::vector<uint8_t>& out)
{
    if (f.group == "mods")
        return ReadLoose(f.path, out);
    if (!s_mod.empty() && ReadLoose("mods/" + s_mod + "/" + f.group + "/" + f.path, out))
        return true;
    return ReadArchived(f, out);
}

static bool SameName(const std::string& a, const std::string& b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); i++)
        if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i]))
            return false;
    return true;
}

bool ReadGameFile(const std::string& group, const std::string& path, std::vector<uint8_t>& out)
{
    Files();
    for (size_t i = 0; i < s_numArchive; i++)
        if (s_files[i].group == group && SameName(s_files[i].path, path))
            return ReadArchived(s_files[i], out);
    return false;
}

bool ReadPath(const std::string& path, std::vector<uint8_t>& out)
{
    if (path.compare(0, 5, "mods/") == 0) {
        for (size_t i = (Files(), s_numArchive); i < s_files.size(); i++)
            if (SameName(s_files[i].path, path))        // a ship.ini may write it in other letters than the disk
                return ReadLoose(s_files[i].path, out);
        const size_t folder = path.find('/', 5), group = folder == std::string::npos ? folder : path.find('/', folder + 1);
        return group != std::string::npos && ReadGameFile(path.substr(folder + 1, group - folder - 1), path.substr(group + 1), out);
    }
    const File* f = FindFile(path);
    return f && Read(*f, out);
}

// ---- pictures ----

const char* TextureKindName(uint16_t flags)
{
    static const char* const kinds[16] = {"CI4", "CI8", "RGBA5551", "RGB(A)8", "I4", "I8", "kind 6", "kind 7",
                                          "kind 8", "kind 9", "kind 10", "kind 11", "kind 12", "kind 13", "kind 14", "kind 15"};
    return kinds[flags & 15];
}

bool DecodeRawPicture(const std::vector<uint8_t>& b, Image& out)
{
    if (b.size() < 0xc)
        return false;
    const uint16_t flags = (uint16_t)(b[0] | b[1] << 8);
    const int kind = flags & 15, w = b[4] | b[5] << 8, h = b[6] | b[7] << 8;
    if (kind > 5 || w <= 0 || h <= 0)
        return false;
    const size_t pal = (kind == 0 || kind == 1) ? (size_t)(kind == 0 ? 16 : 256) * (flags & 0x8000 ? 4 : 3) : 0;
    // the texture decoder reads a HalTexInfo: one made after the file, pointing into it
    std::vector<uint8_t> t(b);
    const size_t o = t.size();
    t.resize(o + 0x34, 0);
    auto put32 = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; i++) t[at + i] = (uint8_t)(v >> (8 * i)); };
    put32(o, (uint32_t)(0xc + pal));                    // texels
    put32(o + 0x20, 0xc);                               // palette
    t[o + 0x28] = (uint8_t)w;
    t[o + 0x29] = (uint8_t)(w >> 8);
    t[o + 0x2a] = (uint8_t)h;
    t[o + 0x2b] = (uint8_t)(h >> 8);
    t[o + 0x2e] = (uint8_t)(flags & 0x800f);
    t[o + 0x2f] = (uint8_t)((flags & 0x800f) >> 8);
    return DecodeTexture(t.data(), t.size(), o, out);
}

bool DecodeTexture(const uint8_t* b, size_t size, size_t o, Image& out)
{
    if (o + 0x34 > size)
        return false;
    uint32_t mip[8];
    for (int i = 0; i < 8; i++)
        mip[i] = U32(b, o + 4 * i);
    const uint32_t pal = U32(b, o + 0x20), name = U32(b, o + 0x24);
    const int w = U16(b, o + 0x28), h = U16(b, o + 0x2a);
    const int shift = b[o + 0x2d];
    const uint16_t flags = U16(b, o + 0x2e);
    const uint8_t* key = b + o + 0x30;
    if (w <= 0 || h <= 0 || w > 2048 || h > 2048 || shift > 8)
        return false;
    const int kind = flags & 15;
    const bool alpha = flags & 0x8000;
    // how many bytes the texels need, to check before reading
    size_t need;
    switch (kind) {
    case 0: case 4: need = alpha && kind == 4 ? (size_t)w * h : (size_t)(w + 1) / 2 * h; break;
    case 2: need = (size_t)w * h * 2; break;
    case 3: need = (size_t)w * h * (alpha ? 4 : 3); break;
    case 5: need = (size_t)w * h * (alpha ? 2 : 1); break;
    default: need = (size_t)w * h; break;
    }
    if (mip[0] == 0 || mip[0] + need > size)
        return false;
    if ((kind == 0 || kind == 1) && pal + (kind == 0 ? 16 : 256) * (alpha ? 4 : 3) > size)
        return false;

    // an alpha plane at a lower resolution (4 or 8 bits)
    std::vector<uint8_t> plane;
    if ((flags & 0xc00) && mip[1]) {
        const int pw = w >> shift, ph = h >> shift;
        const size_t pneed = (flags & 0x800) ? (size_t)(pw + 1) / 2 * ph : (size_t)pw * ph;
        if (pw > 0 && ph > 0 && mip[1] + pneed <= size) {
            plane.resize((size_t)w * h);
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    const int px = std::min(x >> shift, pw - 1), py = std::min(y >> shift, ph - 1);
                    uint8_t v;
                    if (flags & 0x800) {
                        const uint8_t c = b[mip[1] + (size_t)py * ((pw + 1) / 2) + px / 2];
                        v = (uint8_t)(((px & 1) ? c & 15 : c >> 4) * 17);
                    } else {
                        v = b[mip[1] + (size_t)py * pw + px];
                    }
                    plane[(size_t)y * w + x] = v;
                }
        }
    }
    auto nibble = [&](int x, int y) {
        const uint8_t c = b[mip[0] + (size_t)y * ((w + 1) / 2) + x / 2];
        return (x & 1) ? c & 15 : c >> 4;
    };
    out.name = name && name < size ? CStr(b, size, name, 16) : "";
    out.w = w;
    out.h = h;
    out.flags = flags;
    out.rgba.assign((size_t)w * h * 4, 255);
    bool useKey = flags & 0x4000;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t* px = &out.rgba[((size_t)y * w + x) * 4];
            const size_t i = (size_t)y * w + x;
            if (kind == 0 || kind == 1) {
                const int idx = kind == 0 ? nibble(x, y) : b[mip[0] + i];
                const int n = alpha ? 4 : 3;
                memcpy(px, b + pal + (size_t)idx * n, (size_t)n);
            } else if (kind == 2) {
                const uint16_t v = U16(b, mip[0] + i * 2);
                const int c[3] = {(v >> 10) & 31, (v >> 5) & 31, v & 31};
                for (int k = 0; k < 3; k++)
                    px[k] = (uint8_t)(c[k] << 3 | c[k] >> 2);
                px[3] = !plane.empty() ? plane[i] : !alpha ? 255 : (v >> 15) * 255;
            } else if (kind == 3) {
                memcpy(px, b + mip[0] + i * (alpha ? 4 : 3), alpha ? 4 : 3);
            } else {
                int in, a = 255;
                if (alpha) {
                    if (kind == 4) {
                        const uint8_t v = b[mip[0] + i];
                        in = (v >> 4) * 17;
                        a = (v & 15) * 17;
                    } else {
                        in = b[mip[0] + i * 2];
                        a = b[mip[0] + i * 2 + 1];
                    }
                } else {
                    in = kind == 4 ? nibble(x, y) * 17 : b[mip[0] + i];
                    if (!(flags & 0x2000) && !plane.empty())
                        a = plane[i];
                    else if (flags & 0x2000)
                        a = in;
                }
                px[0] = px[1] = px[2] = (uint8_t)in;
                px[3] = (uint8_t)a;
            }
        }
    }
    if ((kind == 2 && !plane.empty()) || (kind == 3 && alpha) || (kind >= 4 && (alpha || flags & 0x2000 || !plane.empty())))
        useKey = false;
    if (useKey)
        for (size_t i = 0; i < (size_t)w * h; i++) {
            uint8_t* px = &out.rgba[i * 4];
            px[3] = px[0] == key[0] && px[1] == key[1] && px[2] == key[2] ? 0 : 255;
        }
    return true;
}

bool DecodePictureList(const std::vector<uint8_t>& b, std::vector<Image>& out)
{
    out.clear();
    size_t o = 0;
    while (o + 4 <= b.size()) {
        const uint32_t z = U32(b.data(), o);
        if (z < 0x38 || z > b.size() - o - 4)
            break;
        Image im;
        if (!DecodeTexture(b.data() + o + 4, z, 0, im) || im.w > 512 || im.h > 512)
            break;
        out.push_back(std::move(im));
        o = (o + z + 7) & ~(size_t)3;
    }
    if (o < b.size() && b.size() - o >= 4)     // something follows that is not a picture
        out.clear();
    return !out.empty();
}

// ---- models ----

namespace {

struct Mtx {                    // out = r * v + t, r row-major
    float r[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
    float t[3] = {0, 0, 0};
    void Apply(const float v[3], float o[3]) const
    {
        for (int i = 0; i < 3; i++)
            o[i] = r[i * 3] * v[0] + r[i * 3 + 1] * v[1] + r[i * 3 + 2] * v[2] + t[i];
    }
};

Mtx Mul(const Mtx& a, const Mtx& b)     // a after b
{
    Mtx m;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++)
            m.r[i * 3 + j] = a.r[i * 3] * b.r[j] + a.r[i * 3 + 1] * b.r[3 + j] + a.r[i * 3 + 2] * b.r[6 + j];
        m.t[i] = a.r[i * 3] * b.t[0] + a.r[i * 3 + 1] * b.t[1] + a.r[i * 3 + 2] * b.t[2] + a.t[i];
    }
    return m;
}

// A node's own matrix (tools/extract/models.py node_matrix): about its pivot, scale, then turn, then move.
Mtx NodeMatrix(const uint8_t* b, size_t o)
{
    const uint32_t fl = U32(b, o + 0x4c);
    float f[13];
    for (int i = 0; i < 13; i++)
        f[i] = F32(b, o + 0x50 + 4 * i);
    Mtx m;
    float t[3] = {0, 0, 0};
    if (fl & 1)
        for (int i = 0; i < 3; i++)
            t[i] -= f[i];
    if (fl & 2)
        for (int i = 0; i < 3; i++) {
            m.r[i * 4] = f[3 + i];
            t[i] *= f[3 + i];
        }
    if (fl & 4) {
        const float w = f[6], x = f[7], y = f[8], z = f[9];
        const float n = w * w + x * x + y * y + z * z;
        const float s = n > 0 ? 2.0f / n : 0.0f;
        const float q[9] = {1 - s * (y * y + z * z), s * (x * y - z * w), s * (x * z + y * w),
                            s * (x * y + z * w), 1 - s * (x * x + z * z), s * (y * z - x * w),
                            s * (x * z - y * w), s * (y * z + x * w), 1 - s * (x * x + y * y)};
        Mtx a, c;
        memcpy(a.r, q, sizeof q);
        c = m;
        memcpy(c.t, t, sizeof t);
        c = Mul(a, c);
        memcpy(m.r, c.r, sizeof m.r);
        memcpy(t, c.t, sizeof t);
    }
    if (fl & 8)
        for (int i = 0; i < 3; i++)
            t[i] += f[10 + i];
    if (fl & 1)
        for (int i = 0; i < 3; i++)
            t[i] += f[i];
    memcpy(m.t, t, sizeof t);
    return m;
}

struct ModelReader {
    const uint8_t* b;
    size_t size;
    const std::vector<std::pair<std::string, int>>* mats;   // name, texture
    Model* m;
    std::map<uint32_t, int> batchOf;                         // material | textured << 16 | translucent << 17
    std::map<uint32_t, std::string> names;                   // node offset: its name (the model's name table)
    int node = 0;                                            // the bone being read
    int budget = 100000;                                     // a bad file cannot loop for ever

    bool In(size_t o, size_t n) const { return o + n <= size; }

    Batch& BatchFor(int mat, bool textured, bool translucent)
    {
        const uint32_t k = (uint32_t)mat | (textured ? 1u << 16 : 0) | (translucent ? 1u << 17 : 0);
        auto it = batchOf.find(k);
        if (it != batchOf.end())
            return m->batches[(size_t)it->second];
        Batch bt;
        bt.texture = textured && mat < (int)mats->size() ? (*mats)[(size_t)mat].second : -1;
        bt.translucent = translucent;
        batchOf[k] = (int)m->batches.size();
        m->batches.push_back(bt);
        return m->batches.back();
    }

    void Object(size_t ob, const Mtx& w)
    {
        if (!In(ob, 0x2c))
            return;
        const uint32_t flags = U32(b, ob + 0xc), nv = U32(b, ob + 0x14);
        uint32_t mesh = U32(b, ob + 0x20);
        const uint32_t vo = U32(b, ob + 0x24);
        if ((flags & 0xc0000000) || !mesh || !vo)
            return;
        const size_t stride = (flags & 1) ? 12 : 8;
        if (!In(vo, (size_t)nv * stride))
            return;
        std::vector<float> v((size_t)nv * 3), loc((size_t)nv * 3);
        for (uint32_t i = 0; i < nv; i++) {
            float p[3];
            for (int k = 0; k < 3; k++)
                p[k] = (flags & 1) ? F32(b, vo + i * 12 + k * 4) : S16(b, vo + i * 8 + k * 2) / 256.0f;
            w.Apply(p, &v[i * 3]);
            memcpy(&loc[i * 3], p, sizeof p);
        }
        while (mesh && In(mesh, 16) && budget-- > 0) {
            const uint32_t next = U32(b, mesh);
            size_t p = U32(b, mesh + 8);
            const uint32_t cnt = U32(b, mesh + 12);
            for (uint32_t c = 0; c < cnt && In(p, 12) && budget-- > 0; c++) {
                const uint32_t f = U32(b, p), w1 = U32(b, p + 4), w2 = U32(b, p + 8);
                const size_t len = ((w1 >> 24) & 63) * 4;
                if (len == 0 || !In(p, len))
                    break;
                if (!(f & 0x100)) {
                    const int k = (f & 8) ? 4 : 3;
                    const size_t vi = p + 4 * ((w1 >> 18) & 63), co = p + 4 * ((w1 >> 12) & 63), uv = p + 4 * (w1 & 63);
                    const bool perVertexColour = (f & 0x30) == 0x10 || (f & 0x30) == 0x30;
                    Vertex q[4];
                    bool ok = In(vi, (size_t)k * 2) && In(co, perVertexColour ? (size_t)k * 4 : 4) &&
                              (!(f & 4) || In(uv, (size_t)k * 4));
                    for (int i = 0; ok && i < k; i++) {
                        const uint16_t idx = U16(b, vi + i * 2);
                        if (idx >= nv) {
                            ok = false;
                            break;
                        }
                        // the game: x right, y down, z forward; here y up (a half turn about z, not a mirror)
                        q[i].pos[0] = -v[idx * 3];
                        q[i].pos[1] = -v[idx * 3 + 1];
                        q[i].pos[2] = v[idx * 3 + 2];
                        q[i].node = (uint16_t)node;
                        memcpy(q[i].local, &loc[idx * 3], sizeof q[i].local);
                        memcpy(q[i].rgba, b + co + (perVertexColour ? i * 4 : 0), 4);
                        q[i].uv[0] = (f & 4) ? S16(b, uv + i * 4) / 4096.0f : 0;
                        q[i].uv[1] = (f & 4) ? S16(b, uv + i * 4 + 2) / 4096.0f : 0;
                    }
                    if (ok) {
                        Batch& bt = BatchFor((int)(w2 >> 16), f & 4, f & 2);
                        bt.cull = bt.cull && !(f & 0x80);
                        for (int t = 0; t < k - 2; t++) {
                            bt.verts.push_back(q[0]);
                            bt.verts.push_back(q[t + 1]);
                            bt.verts.push_back(q[t + 2]);
                            m->triangles++;
                        }
                        for (int i = 0; i < k; i++)
                            for (int a = 0; a < 3; a++) {
                                m->lo[a] = std::min(m->lo[a], q[i].pos[a]);
                                m->hi[a] = std::max(m->hi[a], q[i].pos[a]);
                            }
                    }
                }
                p += len;
            }
            mesh = next;
        }
    }

    void Walk(uint32_t o, const Mtx& parent, int depth, int parentBone)
    {
        while (o && In(o, 0x84) && depth < 64 && budget-- > 0) {
            const Mtx local = NodeMatrix(b, o);
            const Mtx w = Mul(parent, local);
            m->nodes++;
            Bone bone;
            bone.parent = parentBone;
            auto nm = names.find(o);
            bone.name = nm != names.end() ? nm->second : parentBone < 0 ? m->name : "node_" + std::to_string(m->bones.size());
            memcpy(bone.rest, local.r, sizeof local.r);
            memcpy(bone.rest + 9, local.t, sizeof local.t);
            for (int k = 0; k < 3; k++)
                bone.pivot[k] = U32(b, o + 0x4c) & 1 ? F32(b, o + 0x50 + 4 * k) : 0;
            const int me = (int)m->bones.size();
            m->bones.push_back(bone);
            node = me;
            for (uint32_t ob = U32(b, o + 0x10); ob && In(ob, 4) && budget-- > 0; ob = U32(b, ob))
                Object(ob, w);
            Walk(U32(b, o + 0xc), w, depth + 1, me);
            o = U32(b, o);
        }
    }
};

std::map<std::string, std::unique_ptr<Package>> s_packages;
std::vector<PackageInfo> s_packageList;
bool s_packageListRead;

void ReadPackage(Package& pk)
{
    std::vector<uint8_t> hmt, hob;
    if (!ReadPath(pk.path + "_HMT", hmt) || hmt.size() < 8) {
        pk.error = "no " + pk.path + "_HMT";
        return;
    }
    if (!ReadPath(pk.path + "_HOB", hob) || hob.size() < 8) {
        pk.error = "no " + pk.path + "_HOB";
        return;
    }
    // materials: u16 count, u32 texture table; 0x24 bytes each from 8 (flags bit0: textured, +2 texture, +0x14 name)
    std::vector<std::pair<std::string, int>> mats;
    const uint16_t nm = U16(hmt.data(), 0);
    const uint32_t tab = U32(hmt.data(), 4);
    for (uint32_t i = 0; i < nm && 8 + (i + 1) * 0x24 <= hmt.size(); i++) {
        const size_t o = 8 + i * 0x24;
        mats.push_back({CStr(hmt.data(), hmt.size(), o + 0x14, 16), (hmt[o] & 1) ? U16(hmt.data(), o + 2) : -1});
        pk.materials.push_back(mats.back().first);
    }
    if (tab && tab + 4 <= hmt.size()) {
        const uint16_t nt = U16(hmt.data(), tab);
        for (uint32_t i = 0; i < nt; i++) {
            Image im;
            if (!DecodeTexture(hmt.data(), hmt.size(), tab + 4 + i * 0x34, im)) {
                im = Image();
                im.name = "(unreadable)";
            }
            if (im.name.empty())
                im.name = "texture " + std::to_string(i);
            pk.textures.push_back(std::move(im));
        }
    }
    // the models: u16 count, then 0x74 bytes each from 8 (+0 name, +0x10 the root node)
    const uint16_t n = U16(hob.data(), 0);
    for (uint32_t i = 0; i < n && 8 + (i + 1) * 0x74 <= hob.size(); i++) {
        const size_t d = 8 + i * 0x74;
        Model m;
        m.name = CStr(hob.data(), hob.size(), d, 16);
        for (int a = 0; a < 3; a++) {
            m.lo[a] = 1e30f;
            m.hi[a] = -1e30f;
        }
        ModelReader r{hob.data(), hob.size(), &mats, &m};
        // node names (tools/extract/models.py): {name[9], index} from +0x28, the index into the node table at +0x14
        {
            const uint8_t* hb = hob.data();
            std::map<int, std::string> byIndex;
            for (uint32_t p = U32(hb, d + 0x28); p && p + 10 <= hob.size() && hb[p]; p += 10)
                byIndex[hb[p + 9]] = CStr(hb, hob.size(), p, 9);
            const uint32_t skel = U32(hb, d + 0x14);
            if (skel && skel + 2 <= hob.size())
                for (uint32_t i = 0; i < U16(hb, skel) && skel + 8 + i * 8 + 4 <= hob.size(); i++) {
                    auto it = byIndex.find((int)i);
                    if (it != byIndex.end())
                        r.names[U32(hb, skel + 8 + i * 8)] = it->second;
                }
        }
        r.Walk(U32(hob.data(), d + 0x10), Mtx(), 0, -1);
        if (m.triangles == 0)
            for (int a = 0; a < 3; a++)
                m.lo[a] = m.hi[a] = 0;
        // drop empty batches, textures that do not exist
        for (Batch& bt : m.batches)
            if (bt.texture >= (int)pk.textures.size() || (bt.texture >= 0 && pk.textures[(size_t)bt.texture].w == 0))
                bt.texture = -1;
        pk.models.push_back(std::move(m));
    }
}

} // namespace

const Package* GetPackage(const std::string& path)
{
    auto it = s_packages.find(path);
    if (it != s_packages.end())
        return it->second.get();
    auto pk = std::make_unique<Package>();
    pk->path = path;
    ReadPackage(*pk);
    if (!pk->error.empty())
        re_LogAt(1, "assets: %s\n", pk->error.c_str());
    const Package* p = pk.get();
    s_packages[path] = std::move(pk);
    return p;
}

void RefreshMods()
{
    // the old ones are kept, someone may still look at them
    static std::vector<std::unique_ptr<Package>> old;
    for (auto it = s_packages.begin(); it != s_packages.end();)
        if (it->first.compare(0, 5, "mods/") == 0) {
            old.push_back(std::move(it->second));
            it = s_packages.erase(it);
        } else {
            ++it;
        }
    Files();
    ReadMods();
    s_packageListRead = false;
    s_packageList.clear();
}

const std::vector<PackageInfo>& PackageList()
{
    if (s_packageListRead)
        return s_packageList;
    s_packageListRead = true;
    std::vector<uint8_t> b;
    for (const File& f : Files()) {
        if (!EndsWith(f.path, "_HOB"))
            continue;
        PackageInfo pi;
        pi.path = f.path.substr(0, f.path.size() - 4);
        if (Read(f, b) && b.size() >= 8) {
            const uint16_t n = U16(b.data(), 0);
            for (uint32_t i = 0; i < n && 8 + (i + 1) * 0x74 <= b.size(); i++)
                pi.models.push_back(CStr(b.data(), b.size(), 8 + i * 0x74, 16));
        }
        s_packageList.push_back(std::move(pi));
    }
    return s_packageList;
}

std::string PackageOfModel(const std::string& model, const std::string& levelDir)
{
    std::string any;
    for (const PackageInfo& p : PackageList())
        for (const std::string& m : p.models)
            if (m == model) {
                if (!levelDir.empty() && p.path.compare(0, levelDir.size(), levelDir) == 0)
                    return p.path;
                // another level's own copy only when nothing else has it
                const bool otherLevel = p.path.compare(0, 6, "level/") == 0;
                if (any.empty() || (!otherLevel && any.compare(0, 6, "level/") == 0))
                    any = p.path;
            }
    return any;
}

// ---- animation clips ----

namespace {

std::map<std::string, std::unique_ptr<Clip>> s_clips;

const char* const kClipNames[] = {"_walk", "_die", "_start", "_stop"};     // the names the game loads (AnimSystem_Load)

// A value array of n s16 per value: count values from file offset o.
bool ReadS16(const std::vector<uint8_t>& b, uint32_t o, size_t count, std::vector<int16_t>& out)
{
    if (!o || o + count * 2 > b.size())
        return false;
    out.resize(count);
    for (size_t i = 0; i < count; i++)
        out[i] = S16(b.data(), o + i * 2);
    return true;
}

// The file (offsets from its start, as asys_Relocate turns them into pointers):
//   u32 tracks, u32 the track table; a track 0x10 bytes: u32 nodes, u32, u32, u16, u16 node count;
//   a node 0x1c bytes: u32 keys, u8 flags, 3 bytes, u32 key times, then the position, scale, rotation and offset arrays.
void ReadClip(Clip& c)
{
    std::vector<uint8_t> b;
    if (!ReadPath(c.path, b) || b.size() < 8) {
        c.error = "cannot read " + c.path;
        return;
    }
    ParseClip(b, c);
}

} // namespace

bool ParseClip(const std::vector<uint8_t>& b, Clip& c)
{
    c.tracks.clear();
    c.keys = 0;
    c.error.clear();
    const auto fail = [&](const char* why) {
        c.error = why;
        return false;
    };
    if (b.size() < 8)
        return fail("too short");
    const uint32_t nt = U32(b.data(), 0), tab = U32(b.data(), 4);
    if (nt == 0 || nt > 64 || tab + (size_t)nt * 16 > b.size())
        return fail("not an animation clip");
    for (uint32_t t = 0; t < nt; t++) {
        const size_t to = tab + t * 16;
        ClipTrack tr;
        const uint32_t nodes = U32(b.data(), to);
        tr.unk04 = U32(b.data(), to + 4);
        tr.unk08 = U32(b.data(), to + 8);
        tr.unk0c = U16(b.data(), to + 12);
        const uint16_t nn = U16(b.data(), to + 14);
        if (nn > 256 || (nn && nodes + (size_t)nn * 0x1c > b.size()))
            return fail("a track's nodes are outside the file");
        for (uint32_t n = 0; n < nn; n++) {
            const size_t no = nodes + n * 0x1c;
            ClipNode cn;
            const uint32_t keys = U32(b.data(), no);
            cn.flags = b[no + 4];
            if (keys > 4096)
                return fail("too many keys");
            const auto count = [&](int bit) { return (cn.flags & bit) && keys ? (size_t)keys : 1; };
            bool ok = ReadS16(b, U32(b.data(), no + 8), keys, cn.times) || keys == 0;
            ok = ok && ReadS16(b, U32(b.data(), no + 12), count(1) * 3, cn.pos);
            ok = ok && ReadS16(b, U32(b.data(), no + 16), count(2) * 3, cn.scale);
            ok = ok && ReadS16(b, U32(b.data(), no + 20), count(4) * 4, cn.rot);
            ok = ok && ReadS16(b, U32(b.data(), no + 24), count(8) * 3, cn.off);
            if (!ok)
                return fail("a node's keys are outside the file");
            c.keys += (int)keys;
            tr.nodes.push_back(std::move(cn));
        }
        c.tracks.push_back(std::move(tr));
    }
    return true;
}

namespace {

// hal_QuatSlerp as the game has it (src/hal/hal_misc.c): the sines' arguments are divided by sin(theta) and the result is
// not unit length; hal_QuatToMtx divides by its length, so only the ratio of the two weights matters.
void GameSlerp(const double a[4], const double b[4], double t, double out[4])  // xyzw
{
    const double dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3];
    if (dot + 1.0 > 1e-5) {
        double s1, s2;
        if (!(1.0 - dot > 1e-5)) {
            s1 = 1.0 - t;
            s2 = t;
        } else {
            const double theta = acos(dot), sn = sqrt(1.0 - dot * dot);
            s1 = sin((1.0 - t) * theta / sn);
            s2 = sin(t * theta / sn);
        }
        for (int i = 0; i < 4; i++)
            out[i] = a[i] * s1 + b[i] * s2;
        return;
    }
    const double q = 1.570796327, s1 = sin((1.0 - t) * q), s2 = sin(t * q);
    const double o[4] = {-a[1], a[0], -a[3], a[2]};
    out[0] = o[0] * s2 + a[0] * s1;
    out[1] = o[1] * s2 + a[1] * s1;
    out[2] = o[2] * s2 + a[2] * s1;
    out[3] = a[2];                  // the original leaves w as a.z
}

// The node's matrix at time t (0..4096), as asys_Sample finds the key and asys_Apply builds it.
Mtx ClipMatrix(const ClipNode& n, int t)
{
    int k0 = 0, k1 = 0;
    double f1 = 0;
    const int keys = (int)n.times.size();
    if (keys > 0) {
        // the key at or before t (before the first: the first), and the fraction to the next
        k0 = 0;
        while (k0 + 1 < keys && n.times[(size_t)k0 + 1] <= t)
            k0++;
        k1 = k0 + 1 < keys ? k0 + 1 : k0;
        if (k1 != k0 && n.times[(size_t)k1] != n.times[(size_t)k0])
            f1 = std::max(0.0, std::min(1.0, (double)(t - n.times[(size_t)k0]) / (n.times[(size_t)k1] - n.times[(size_t)k0])));
    }
    const double f0 = 1.0 - f1;
    const auto vec = [&](const std::vector<int16_t>& v, int bit, double k, double out[3]) {
        const bool per = (n.flags & bit) && v.size() >= (size_t)(k1 + 1) * 3;
        for (int i = 0; i < 3; i++)
            out[i] = per ? (v[(size_t)k0 * 3 + i] * f0 + v[(size_t)k1 * 3 + i] * f1) * k : v[(size_t)i] * k;
    };
    double pos[3], scl[3], off[3], q[4];
    vec(n.pos, 1, 1.0 / 256, pos);
    vec(n.scale, 2, 1.0 / 4096, scl);
    vec(n.off, 8, 1.0 / 256, off);
    if ((n.flags & 4) && n.rot.size() >= (size_t)(k1 + 1) * 4) {
        double a[4], b[4];
        for (int i = 0; i < 4; i++) {
            a[i] = n.rot[(size_t)k0 * 4 + i] / 4096.0;
            b[i] = n.rot[(size_t)k1 * 4 + i] / 4096.0;
        }
        GameSlerp(a, b, f1, q);
    } else
        for (int i = 0; i < 4; i++)
            q[i] = n.rot[(size_t)i] / 4096.0;
    const double x = q[0], y = q[1], z = q[2], w = q[3];
    const double nq = x * x + y * y + z * z + w * w, s = nq > 0 ? 2.0 / nq : 0.0;
    const double r[9] = {1 - s * (y * y + z * z), s * (x * y - z * w), s * (x * z + y * w),
                         s * (x * y + z * w), 1 - s * (x * x + z * z), s * (y * z - x * w),
                         s * (x * z - y * w), s * (y * z + x * w), 1 - s * (x * x + y * y)};
    Mtx m;
    for (int row = 0; row < 3; row++) {
        double sum = off[row] + pos[row];
        for (int col = 0; col < 3; col++) {
            m.r[row * 3 + col] = (float)(r[row * 3 + col] * scl[col]);
            sum -= r[row * 3 + col] * scl[col] * pos[col];
        }
        m.t[row] = (float)sum;
    }
    return m;
}

} // namespace

bool IsClipPath(const std::string& path)
{
    for (const char* tail : kClipNames) {
        const size_t n = strlen(tail);
        if (path.size() > n && path.compare(path.size() - n, n, tail) == 0)
            return GetClip(path)->error.empty();
    }
    return false;
}

const Clip* GetClip(const std::string& path)
{
    auto it = s_clips.find(path);
    if (it != s_clips.end())
        return it->second.get();
    auto c = std::make_unique<Clip>();
    c->path = path;
    ReadClip(*c);
    const Clip* p = c.get();
    s_clips[path] = std::move(c);
    return p;
}

void ReloadClip(const std::string& path) { s_clips.erase(path); }

namespace {

// "imp_stuff/atat_walk": "atat"
std::string ClipPrefix(const std::string& clipPath)
{
    const size_t slash = clipPath.rfind('/'), us = clipPath.rfind('_');
    const size_t from = slash == std::string::npos ? 0 : slash + 1;
    if (us == std::string::npos || us < from)
        return "";
    return clipPath.substr(from, us - from);
}

// The clip's prefix names the model, or a family of them (atpt: atpt_imp).
bool ClipFits(const std::string& prefix, const std::string& model)
{
    return !prefix.empty() && (model == prefix || model.compare(0, prefix.size() + 1, prefix + "_") == 0);
}

} // namespace

std::string ClipModel(const std::string& clipPath)
{
    const std::string prefix = ClipPrefix(clipPath);
    std::string found;
    for (const PackageInfo& p : PackageList())
        for (const std::string& m : p.models)
            if (m == prefix)
                return m;
            else if (found.empty() && ClipFits(prefix, m))
                found = m;
    return found;
}

std::vector<std::string> ClipsOfModel(const std::string& model)
{
    std::vector<std::string> out;
    for (const File& f : Files())
        if (f.group == "data" && ClipFits(ClipPrefix(f.path), model) && IsClipPath(f.path))
            out.push_back(f.path);
    return out;
}

static void MoveVertices(Model& m, const std::vector<Mtx>& world)     // one of each bone
{
    for (Batch& bt : m.batches)
        for (Vertex& v : bt.verts) {
            if (v.node >= world.size())
                continue;
            float p[3];
            world[v.node].Apply(v.local, p);
            v.pos[0] = -p[0];           // as the reader turns the game's axes
            v.pos[1] = -p[1];
            v.pos[2] = p[2];
        }
}

Model PoseModel(const Model& m, const Clip& c, int track, float u)
{
    Model out = m;
    if (track < 0 || track >= (int)c.tracks.size() || m.bones.empty())
        return out;
    const ClipTrack& tr = c.tracks[(size_t)track];
    // the game instances a clip on the root's children: clip node n is bone n + 1 (with as many nodes as the model)
    const int first = tr.nodes.size() + 1 == m.bones.size() ? 1 : 0;
    const int t = (int)(std::max(0.0f, std::min(1.0f, u)) * 4096.0f);
    std::vector<Mtx> world(m.bones.size());
    for (size_t i = 0; i < m.bones.size(); i++) {
        Mtx local;
        const int n = (int)i - first;
        if (n >= 0 && n < (int)tr.nodes.size())
            local = ClipMatrix(tr.nodes[(size_t)n], t);
        else {
            memcpy(local.r, m.bones[i].rest, sizeof local.r);
            memcpy(local.t, m.bones[i].rest + 9, sizeof local.t);
        }
        world[i] = m.bones[i].parent >= 0 ? Mul(world[(size_t)m.bones[i].parent], local) : local;
    }
    MoveVertices(out, world);
    return out;
}

static Mtx Rotation(const float degrees[3])     // hal_MtxRotateX, then Y, then Z
{
    Mtx m;
    for (int axis = 0; axis < 3; axis++) {
        const float s = sinf(degrees[axis] / 57.29578f), c = cosf(degrees[axis] / 57.29578f);
        const int a = axis == 0 ? 1 : 0, b = axis == 2 ? 1 : 2;
        Mtx r;
        r.r[a * 4] = r.r[b * 4] = c;
        r.r[a * 3 + b] = axis == 1 ? s : -s;
        r.r[b * 3 + a] = axis == 1 ? -s : s;
        m = Mul(r, m);
    }
    return m;
}

Model TurnParts(const Model& m, const std::vector<PartTurn>& parts)
{
    Model out = m;
    std::vector<Mtx> world(m.bones.size());
    for (size_t i = 0; i < m.bones.size(); i++) {
        Mtx local;
        memcpy(local.r, m.bones[i].rest, sizeof local.r);
        memcpy(local.t, m.bones[i].rest + 9, sizeof local.t);
        for (const PartTurn& p : parts)
            if (p.name == m.bones[i].name) {
                Mtx to, back;
                for (int k = 0; k < 3; k++) {
                    to.t[k] = -m.bones[i].pivot[k];
                    back.t[k] = m.bones[i].pivot[k];
                }
                local = Mul(local, Mul(back, Mul(Rotation(p.degrees), to)));
            }
        world[i] = m.bones[i].parent >= 0 ? Mul(world[(size_t)m.bones[i].parent], local) : local;
    }
    MoveVertices(out, world);
    return out;
}

// ---- editing a clip ----

namespace {

void PutU32(std::vector<uint8_t>& b, size_t o, uint32_t v)
{
    for (int i = 0; i < 4; i++)
        b[o + (size_t)i] = (uint8_t)(v >> (8 * i));
}

void PutU16(std::vector<uint8_t>& b, size_t o, uint16_t v)
{
    b[o] = (uint8_t)v;
    b[o + 1] = (uint8_t)(v >> 8);
}

// Appends the array; its offset (0 for an empty one).
uint32_t PutArray(std::vector<uint8_t>& b, const std::vector<int16_t>& v)
{
    if (v.empty())
        return 0;
    const size_t o = b.size();
    b.resize(o + v.size() * 2);
    for (size_t i = 0; i < v.size(); i++)
        PutU16(b, o + i * 2, (uint16_t)v[i]);
    return (uint32_t)o;
}

// The arrays of a channel: its values per key (flag set) or one for all, and their width.
std::vector<int16_t>& Channel(ClipNode& n, int channel, int& width)
{
    width = channel == CH_ROTATION ? 4 : 3;
    switch (channel) {
    case CH_PIVOT: return n.pos;
    case CH_SCALE: return n.scale;
    case CH_ROTATION: return n.rot;
    default: return n.off;
    }
}

const int kChannels[] = {CH_PIVOT, CH_SCALE, CH_ROTATION, CH_POSITION};

int16_t ToS16(double v)
{
    const double r = floor(v + 0.5);
    return (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
}

} // namespace

std::vector<uint8_t> WriteClip(const Clip& c)
{
    // header (tracks, the table at 0xc; 4 zero bytes between), the track table, then per track its nodes and their arrays
    std::vector<uint8_t> b(0xc + c.tracks.size() * 16, 0);
    PutU32(b, 0, (uint32_t)c.tracks.size());
    PutU32(b, 4, 0xc);
    for (size_t t = 0; t < c.tracks.size(); t++) {
        const ClipTrack& tr = c.tracks[t];
        const size_t to = 0xc + t * 16, nodes = b.size();
        PutU32(b, to, tr.nodes.empty() ? 0 : (uint32_t)nodes);
        PutU32(b, to + 4, tr.unk04);
        PutU32(b, to + 8, tr.unk08);
        PutU16(b, to + 12, tr.unk0c);
        PutU16(b, to + 14, (uint16_t)tr.nodes.size());
        b.resize(nodes + tr.nodes.size() * 0x1c, 0);
        for (size_t n = 0; n < tr.nodes.size(); n++) {
            const ClipNode& cn = tr.nodes[n];
            const size_t no = nodes + n * 0x1c;
            PutU32(b, no, (uint32_t)cn.times.size());
            b[no + 4] = cn.flags;
            const uint32_t times = PutArray(b, cn.times), pos = PutArray(b, cn.pos), scale = PutArray(b, cn.scale),
                           rot = PutArray(b, cn.rot), off = PutArray(b, cn.off);
            PutU32(b, no + 8, times);
            PutU32(b, no + 12, pos);
            PutU32(b, no + 16, scale);
            PutU32(b, no + 20, rot);
            PutU32(b, no + 24, off);
        }
    }
    return b;
}

KeyValues NodeValuesAt(const ClipNode& n, int key, int t)
{
    const int keys = (int)n.times.size();
    int k0 = 0, k1 = 0;
    double f = 0;
    if (key >= 0)
        k0 = k1 = std::min(key, std::max(keys - 1, 0));
    else if (keys > 0) {
        while (k0 + 1 < keys && n.times[(size_t)k0 + 1] <= t)
            k0++;
        k1 = k0 + 1 < keys ? k0 + 1 : k0;
        if (k1 != k0 && n.times[(size_t)k1] != n.times[(size_t)k0])
            f = std::max(0.0, std::min(1.0, (double)(t - n.times[(size_t)k0]) / (n.times[(size_t)k1] - n.times[(size_t)k0])));
    }
    KeyValues v;
    const auto vec = [&](const std::vector<int16_t>& a, int bit, double out[3]) {
        const bool per = (n.flags & bit) && a.size() >= (size_t)(k1 + 1) * 3;
        for (int i = 0; i < 3; i++)
            out[i] = per ? a[(size_t)k0 * 3 + i] * (1 - f) + a[(size_t)k1 * 3 + i] * f : a.size() > (size_t)i ? a[(size_t)i] : 0;
    };
    vec(n.pos, CH_PIVOT, v.pivot);
    vec(n.scale, CH_SCALE, v.scale);
    vec(n.off, CH_POSITION, v.pos);
    if ((n.flags & CH_ROTATION) && n.rot.size() >= (size_t)(k1 + 1) * 4) {
        double a[4], b[4], q[4];
        for (int i = 0; i < 4; i++) {
            a[i] = n.rot[(size_t)k0 * 4 + i] / 4096.0;
            b[i] = n.rot[(size_t)k1 * 4 + i] / 4096.0;
        }
        GameSlerp(a, b, f, q);
        const double len = sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
        for (int i = 0; i < 4; i++)
            v.rot[i] = len > 0 ? q[i] / len * 4096.0 : (i == 3 ? 4096 : 0);
    } else
        for (int i = 0; i < 4; i++)
            v.rot[i] = n.rot.size() > (size_t)i ? n.rot[(size_t)i] : (i == 3 ? 4096 : 0);
    return v;
}

int AddKey(ClipNode& n, int t)
{
    t = std::max(0, std::min(4096, t));
    size_t at = 0;
    while (at < n.times.size() && n.times[at] < t)
        at++;
    if (at < n.times.size() && n.times[at] == t)
        return (int)at;
    const KeyValues v = NodeValuesAt(n, -1, t);        // before inserting: what the node shows at t
    const double* vals[] = {v.pivot, v.scale, v.rot, v.pos};
    const bool first = n.times.empty();
    n.times.insert(n.times.begin() + (ptrdiff_t)at, (int16_t)t);
    for (int c = 0; c < 4; c++) {
        int w;
        std::vector<int16_t>& a = Channel(n, kChannels[c], w);
        if (!(n.flags & kChannels[c]) || first)
            continue;                                   // one value for all keys: nothing to add
        std::vector<int16_t> val((size_t)w);
        for (int i = 0; i < w; i++)
            val[(size_t)i] = ToS16(vals[c][i]);
        a.insert(a.begin() + (ptrdiff_t)at * w, val.begin(), val.end());
    }
    return (int)at;
}

bool DeleteKey(ClipNode& n, int k)
{
    if (k <= 0 || k >= (int)n.times.size())
        return false;                                   // the first key stays
    n.times.erase(n.times.begin() + k);
    for (int c : kChannels) {
        int w;
        std::vector<int16_t>& a = Channel(n, c, w);
        if ((n.flags & c) && a.size() >= (size_t)(k + 1) * w)
            a.erase(a.begin() + (ptrdiff_t)k * w, a.begin() + (ptrdiff_t)(k + 1) * w);
    }
    return true;
}

int MoveKey(ClipNode& n, int k, int t)
{
    if (k < 0 || k >= (int)n.times.size())
        return 0;
    if (k == 0)
        return n.times[0];
    const int lo = n.times[(size_t)k - 1] + 1, hi = k + 1 < (int)n.times.size() ? n.times[(size_t)k + 1] - 1 : 4096;
    n.times[(size_t)k] = (int16_t)std::max(lo, std::min(hi, t));
    return n.times[(size_t)k];
}

void SetKeyValue(ClipNode& n, int k, int channel, const double v[4])
{
    int w;
    std::vector<int16_t>& a = Channel(n, channel, w);
    const size_t keys = n.times.size();
    if (!(n.flags & channel) && keys > 1) {
        // one value for all keys: a copy of it for every key first
        std::vector<int16_t> one(a.begin(), a.begin() + std::min(a.size(), (size_t)w));
        one.resize((size_t)w, 0);
        a.clear();
        for (size_t i = 0; i < keys; i++)
            a.insert(a.end(), one.begin(), one.end());
        n.flags |= (uint8_t)channel;
    }
    const size_t at = (n.flags & channel) ? (size_t)std::max(k, 0) * w : 0;
    if (a.size() < at + (size_t)w)
        a.resize(at + (size_t)w, 0);
    for (int i = 0; i < w; i++)
        a[at + (size_t)i] = ToS16(v[i]);
}

std::string CheckClip(const Clip& c)
{
    for (size_t t = 0; t < c.tracks.size(); t++)
        for (size_t i = 0; i < c.tracks[t].nodes.size(); i++) {
            const ClipNode& n = c.tracks[t].nodes[i];
            const size_t keys = n.times.size();
            char where[48];
            snprintf(where, sizeof where, "track %d node %d: ", (int)t, (int)i);
            if (keys && n.times[0] != 0)
                return std::string(where) + "the first key is not at 0 (the game reads before it)";
            for (size_t k = 1; k < keys; k++)
                if (n.times[k] <= n.times[k - 1] || n.times[k] > 4096)
                    return std::string(where) + "key times are out of order";
            for (int ch : kChannels) {
                int w;
                const std::vector<int16_t>& a = Channel(const_cast<ClipNode&>(n), ch, w);
                if (a.size() != ((n.flags & ch) && keys ? keys : 1) * (size_t)w)
                    return std::string(where) + "a channel has the wrong number of values";
            }
        }
    return "";
}

// ---- sounds ----

namespace {
std::vector<Sample> s_samples;
bool s_samplesRead;
std::vector<uint8_t> s_samp;
bool s_sampRead;
} // namespace

const std::vector<Sample>& Samples()
{
    if (s_samplesRead)
        return s_samples;
    s_samplesRead = true;
    std::vector<uint8_t> d;
    if (!ReadPath("sound/sdir_SND", d))
        return s_samples;
    // 24 bytes each: u16 id, u16, u32 offset, u32 rate (low 24 bits), u32 length (low 24 bits), loop start, loop length
    for (size_t o = 0; o + 24 <= d.size() && U16(d.data(), o) != 0xffff; o += 24) {
        Sample s;
        s.id = U16(d.data(), o);
        s.offset = U32(d.data(), o + 4);
        s.rate = (int)(U32(d.data(), o + 8) & 0xffffff);
        s.frames = U32(d.data(), o + 12) & 0xffffff;
        s.loopStart = U32(d.data(), o + 16);
        s.loopLen = U32(d.data(), o + 20);
        s_samples.push_back(s);
    }
    return s_samples;
}

bool SamplePcm(const Sample& s, std::vector<int16_t>& out)
{
    if (!s_sampRead) {
        s_sampRead = true;
        ReadPath("sound/samp_SND", s_samp);
    }
    if (s.offset >= s_samp.size())
        return false;
    const size_t n = std::min<size_t>(s.frames, (s_samp.size() - s.offset) / 2);
    out.resize(n);
    for (size_t i = 0; i < n; i++)
        out[i] = S16(s_samp.data(), s.offset + i * 2);
    return n > 0;
}

std::string ReadWav(const std::string& path, std::vector<int16_t>& pcm, int& rate)
{
    std::vector<uint8_t> b;
    WavSound w = {};
    pcm.clear();
    rate = 0;
    const char* wrong = ReadPath(path, b) ? wav_Read(b.data(), (uint32_t)b.size(), &w) : "it cannot be read";
    if (wrong)
        return wrong;
    pcm.assign(w.pcm, w.pcm + w.samples);
    rate = (int)w.rate;
    free(w.pcm);
    return "";
}

namespace {
#ifdef ASSETS_SDL
SDL_AudioStream* s_stream;
bool s_audioTried, s_audioOk;
#endif
#ifdef ASSETS_SDL
std::vector<int16_t> s_pcm;
int s_rate = 0, s_loopFrom = -1;
int s_posLoopFrom = -1;         // the loop the position is counted round (kept when the loop is switched off)
uint64_t s_framesPut = 0;
#endif
int s_key = 0;
} // namespace

bool CanPlay()
{
#ifdef ASSETS_SDL
    if (!s_audioTried) {
        s_audioTried = true;
        s_audioOk = SDL_InitSubSystem(SDL_INIT_AUDIO);
        if (!s_audioOk)
            re_LogAt(1, "assets: no sound (%s)\n", SDL_GetError());
    }
    return s_audioOk;
#else
    return false;
#endif
}

void Stop()
{
#ifdef ASSETS_SDL
    if (s_stream)
        SDL_DestroyAudioStream(s_stream);
    s_stream = nullptr;
#endif
    s_key = 0;
}

void Play(const std::vector<int16_t>& pcm, int rate, int loopFrom, int key)
{
    Stop();
#ifdef ASSETS_SDL
    if (!CanPlay() || pcm.empty() || rate <= 0)
        return;
    const SDL_AudioSpec spec = {SDL_AUDIO_S16, 1, rate};
    s_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!s_stream) {
        re_LogAt(1, "assets: cannot play (%s)\n", SDL_GetError());
        return;
    }
    s_pcm = pcm;
    s_rate = rate;
    s_loopFrom = loopFrom >= 0 && loopFrom < (int)pcm.size() ? loopFrom : -1;
    s_posLoopFrom = s_loopFrom;
    s_key = key;
    SDL_PutAudioStreamData(s_stream, s_pcm.data(), (int)(s_pcm.size() * 2));
    s_framesPut = s_pcm.size();
    SDL_ResumeAudioStreamDevice(s_stream);
#else
    (void)pcm; (void)rate; (void)loopFrom; (void)key;
#endif
}

int Playing() { return s_key; }

void SetLoop(int loopFrom)
{
#ifdef ASSETS_SDL
    if (!s_stream)
        return;
    s_loopFrom = loopFrom >= 0 && loopFrom < (int)s_pcm.size() ? loopFrom : -1;
    if (s_loopFrom >= 0)
        s_posLoopFrom = s_loopFrom;
#else
    (void)loopFrom;
#endif
}

float PlayPosition()
{
#ifdef ASSETS_SDL
    if (!s_stream || s_rate <= 0)
        return 0;
    const int queued = SDL_GetAudioStreamQueued(s_stream);
    const uint64_t played = s_framesPut - (uint64_t)(queued > 0 ? queued / 2 : 0);
    uint64_t at = played;
    if (s_posLoopFrom >= 0 && at > s_pcm.size()) {  // inside the loop: show where in the sample
        const uint64_t len = s_pcm.size() - (uint64_t)s_posLoopFrom;
        at = (uint64_t)s_posLoopFrom + (at - s_pcm.size()) % len;
    }
    return (float)at / (float)s_rate;
#else
    return 0;
#endif
}

void Update()
{
#ifdef ASSETS_SDL
    if (!s_stream)
        return;
    const int queued = SDL_GetAudioStreamQueued(s_stream);
    if (s_loopFrom >= 0) {
        if (queued < s_rate / 2) {      // less than a quarter second (2 bytes a sample) left: the loop again
            const size_t n = s_pcm.size() - (size_t)s_loopFrom;
            SDL_PutAudioStreamData(s_stream, s_pcm.data() + s_loopFrom, (int)(n * 2));
            s_framesPut += n;
        }
    } else if (queued == 0) {
        Stop();
    }
#endif
}

// ---- a picture of a model: a small rasteriser, z-buffered, textured, lit from the viewer's upper left ----

void RenderModel(const Package& pkg, const Model& m, const View& v, int w, int h, uint32_t background,
                 std::vector<uint8_t>& out, const std::vector<Line3>* lines)
{
    // drawn twice the size, then averaged, for smooth edges; a big picture (a high-dpi screen) has small pixels already
    const int ss = (size_t)w * h > 300000 ? 1 : 2;
    const int W = w * ss, H = h * ss;
    std::vector<float> col((size_t)W * H * 4);
    std::vector<float> depth((size_t)W * H, 1e30f);
    const float bg[4] = {(float)(background & 255), (float)(background >> 8 & 255), (float)(background >> 16 & 255),
                         (float)(background >> 24)};
    for (size_t i = 0; i < (size_t)W * H; i++)
        memcpy(&col[i * 4], bg, sizeof bg);

    float c[3], radius = 0;
    for (int a = 0; a < 3; a++) {
        c[a] = (m.lo[a] + m.hi[a]) * 0.5f;
        radius += (m.hi[a] - m.lo[a]) * (m.hi[a] - m.lo[a]) * 0.25f;
    }
    radius = sqrtf(radius);
    if (radius < 1e-4f)
        radius = 1;
    // pitch > 0 looks down on the model (from above), as a grabbed model turns: drag down, see its top
    const float yaw = v.yaw * 3.14159265f / 180, pitch = -v.pitch * 3.14159265f / 180;
    const float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch);
    const float fov = 35.0f * 3.14159265f / 180;
    const float dist = radius / sinf(fov * 0.5f) / std::max(0.05f, v.zoom) * 1.05f;
    const float focal = (float)std::min(W, H) * 0.5f / tanf(fov * 0.5f);
    const float zNear = dist * 0.02f;

    struct P {
        float x, y, z;          // screen x, y; view depth z
        float u, t;             // texture coordinates
        float rgba[4];
        float view[3];
    };
    auto project = [&](const Vertex& in, P& o) {
        const float x = in.pos[0] - c[0], y = in.pos[1] - c[1], z = in.pos[2] - c[2];
        // turn about y by yaw, then about x by pitch; the viewer looks along +z from -dist
        const float x1 = cy * x - sy * z, z1 = sy * x + cy * z;
        const float y2 = cp * y - sp * z1, z2 = sp * y + cp * z1;
        o.view[0] = x1;
        o.view[1] = y2;
        o.view[2] = z2 + dist;
        o.z = o.view[2];
        o.x = W * 0.5f + x1 * focal / o.z;
        o.y = H * 0.5f - y2 * focal / o.z;
        o.u = in.uv[0];
        o.t = in.uv[1];
        for (int k = 0; k < 4; k++)
            o.rgba[k] = in.rgba[k] / 255.0f;
    };
    const float light[3] = {-0.45f, 0.6f, -0.66f};      // towards the light, in view space

    // a line in view space, cut where it passes behind the near plane, then stepped along pixel by pixel
    auto drawLine = [&](const Line3& ln) {
        float e[2][3];
        for (int k = 0; k < 2; k++) {
            const float* q = k ? ln.b : ln.a;
            const float x = q[0] - c[0], y = q[1] - c[1], z = q[2] - c[2];
            const float x1 = cy * x - sy * z, z1 = sy * x + cy * z;
            e[k][0] = x1;
            e[k][1] = cp * y - sp * z1;
            e[k][2] = sp * y + cp * z1 + dist;
        }
        if (e[0][2] < zNear && e[1][2] < zNear)
            return;
        for (int k = 0; k < 2; k++)
            if (e[k][2] < zNear) {
                const float t = (zNear - e[k][2]) / (e[1 - k][2] - e[k][2]);
                for (int a = 0; a < 3; a++)
                    e[k][a] += (e[1 - k][a] - e[k][a]) * t;
            }
        float sx[2], sy2[2], iz[2];
        for (int k = 0; k < 2; k++) {
            iz[k] = 1 / e[k][2];
            sx[k] = W * 0.5f + e[k][0] * focal * iz[k];
            sy2[k] = H * 0.5f - e[k][1] * focal * iz[k];
        }
        const float dx = sx[1] - sx[0], dy = sy2[1] - sy2[0];
        const int steps = (int)std::min(20000.0f, std::max(fabsf(dx), fabsf(dy))) + 1;
        const int thick = std::max(1, (int)(ln.width * ss + 0.5f));
        const float rgb[3] = {(float)(ln.rgba & 255), (float)(ln.rgba >> 8 & 255), (float)(ln.rgba >> 16 & 255)};
        for (int i = 0; i <= steps; i++) {
            const float t = (float)i / steps;
            const int px = (int)floorf(sx[0] + dx * t) - thick / 2, py = (int)floorf(sy2[0] + dy * t) - thick / 2;
            if (px + thick <= 0 || py + thick <= 0 || px >= W || py >= H)
                continue;
            const float z = 1 / (iz[0] + (iz[1] - iz[0]) * t);
            for (int yy = std::max(0, py); yy < std::min(H, py + thick); yy++)
                for (int xx = std::max(0, px); xx < std::min(W, px + thick); xx++) {
                    if (z > depth[(size_t)yy * W + xx] * 1.002f)
                        continue;           // behind the model (a little give: a foot on the floor's grid)
                    float* cp4 = &col[((size_t)yy * W + xx) * 4];
                    memcpy(cp4, rgb, sizeof rgb);
                    cp4[3] = 255.0f;
                }
        }
    };

    for (int pass = 0; pass < 2; pass++) {             // the solid first, then what is seen through
        if (pass == 1 && lines)
            for (const Line3& ln : *lines)
                drawLine(ln);
        for (const Batch& bt : m.batches) {
            if (bt.translucent != (pass == 1))
                continue;
            const Image* tex = bt.texture >= 0 ? &pkg.textures[(size_t)bt.texture] : nullptr;
            for (size_t i = 0; i + 2 < bt.verts.size(); i += 3) {
                P p[3];
                for (int k = 0; k < 3; k++)
                    project(bt.verts[i + k], p[k]);
                if (p[0].z < zNear || p[1].z < zNear || p[2].z < zNear)
                    continue;
                // the face's normal in view space: how much light it gets (both sides lit alike)
                const float e1[3] = {p[1].view[0] - p[0].view[0], p[1].view[1] - p[0].view[1], p[1].view[2] - p[0].view[2]};
                const float e2[3] = {p[2].view[0] - p[0].view[0], p[2].view[1] - p[0].view[1], p[2].view[2] - p[0].view[2]};
                float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
                const float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
                if (nl < 1e-12f)
                    continue;
                float d = (n[0] * light[0] + n[1] * light[1] + n[2] * light[2]) / nl;
                // facing away from the viewer: turn the normal round
                if (n[0] * p[0].view[0] + n[1] * p[0].view[1] + n[2] * p[0].view[2] > 0)
                    d = -d;
                const float shade = 0.55f + 0.6f * std::max(0.0f, d);

                const float area = (p[1].x - p[0].x) * (p[2].y - p[0].y) - (p[2].x - p[0].x) * (p[1].y - p[0].y);
                if (fabsf(area) < 1e-6f)
                    continue;
                const int x0 = std::max(0, (int)floorf(std::min({p[0].x, p[1].x, p[2].x})));
                const int x1 = std::min(W - 1, (int)ceilf(std::max({p[0].x, p[1].x, p[2].x})));
                const int y0 = std::max(0, (int)floorf(std::min({p[0].y, p[1].y, p[2].y})));
                const int y1 = std::min(H - 1, (int)ceilf(std::max({p[0].y, p[1].y, p[2].y})));
                const float iz[3] = {1 / p[0].z, 1 / p[1].z, 1 / p[2].z};
                for (int y = y0; y <= y1; y++) {
                    for (int x = x0; x <= x1; x++) {
                        const float px = x + 0.5f, py = y + 0.5f;
                        float b0 = (p[1].x - px) * (p[2].y - py) - (p[2].x - px) * (p[1].y - py);
                        float b1 = (p[2].x - px) * (p[0].y - py) - (p[0].x - px) * (p[2].y - py);
                        float b2 = (p[0].x - px) * (p[1].y - py) - (p[1].x - px) * (p[0].y - py);
                        b0 /= area;
                        b1 /= area;
                        b2 /= area;
                        if (b0 < 0 || b1 < 0 || b2 < 0)
                            continue;
                        // perspective-correct: interpolate in 1 / z
                        const float wz = b0 * iz[0] + b1 * iz[1] + b2 * iz[2];
                        const float z = 1 / wz;
                        float* dp = &depth[(size_t)y * W + x];
                        if (z >= *dp)
                            continue;
                        const float k0 = b0 * iz[0] * z, k1 = b1 * iz[1] * z, k2 = b2 * iz[2] * z;
                        float rgba[4];
                        for (int k = 0; k < 4; k++)
                            rgba[k] = k0 * p[0].rgba[k] + k1 * p[1].rgba[k] + k2 * p[2].rgba[k];
                        if (tex) {
                            const float u = k0 * p[0].u + k1 * p[1].u + k2 * p[2].u;
                            const float t = k0 * p[0].t + k1 * p[1].t + k2 * p[2].t;
                            int tx = (int)floorf(u * tex->w), ty = (int)floorf(t * tex->h);
                            tx %= tex->w;
                            ty %= tex->h;
                            if (tx < 0) tx += tex->w;
                            if (ty < 0) ty += tex->h;
                            const uint8_t* tp = &tex->rgba[((size_t)ty * tex->w + tx) * 4];
                            if (!bt.translucent && tp[3] < 128)
                                continue;           // a hole (colour key, alpha)
                            // the game's texture times the vertex colour, which is about half bright for "as is"
                            for (int k = 0; k < 3; k++)
                                rgba[k] = std::min(1.0f, rgba[k] * 2.0f) * tp[k] / 255.0f;
                            rgba[3] *= tp[3] / 255.0f;
                        }
                        for (int k = 0; k < 3; k++)
                            rgba[k] = std::min(1.0f, rgba[k] * shade) * 255.0f;
                        float* cp4 = &col[((size_t)y * W + x) * 4];
                        if (bt.translucent) {
                            const float a = std::min(1.0f, std::max(0.0f, rgba[3]));
                            for (int k = 0; k < 3; k++)
                                cp4[k] = cp4[k] * (1 - a) + rgba[k] * a;
                            cp4[3] = std::max(cp4[3], a * 255.0f);
                        } else {
                            *dp = z;
                            memcpy(cp4, rgba, sizeof(float) * 3);
                            cp4[3] = 255.0f;
                        }
                    }
                }
            }
        }
    }
    out.resize((size_t)w * h * 4);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            for (int k = 0; k < 4; k++) {
                float s = 0;
                for (int j = 0; j < ss; j++)
                    for (int i = 0; i < ss; i++)
                        s += col[(((size_t)(y * ss + j)) * W + (x * ss + i)) * 4 + k];
                out[((size_t)y * w + x) * 4 + k] = (uint8_t)std::min(255.0f, s / (ss * ss) + 0.5f);
            }
}

} // namespace assets
