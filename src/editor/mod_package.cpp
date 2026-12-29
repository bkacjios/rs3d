// RE_EDITOR: mods as packages (see mod_package.h).
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <filesystem>

#include "editor/mod_package.h"
#include "main/wav.h"

// Only its inflate is used; static, as asset_ui.cpp has a copy of its own.
#define STB_IMAGE_STATIC
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_NO_FAILURE_STRINGS
#include "../../third_party/bimg/3rdparty/stb/stb_image.h"

namespace modpack {

namespace {

uint32_t Get(const Bytes& b, size_t o, int n)
{
    uint32_t v = 0;
    for (int i = 0; i < n; i++)
        v |= (uint32_t)b[o + (size_t)i] << (8 * i);
    return v;
}

void Put(Bytes& b, uint32_t v, int n)
{
    for (int i = 0; i < n; i++)
        b.push_back((uint8_t)(v >> (8 * i)));
}

uint32_t Crc(const Bytes& b)
{
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++)
                c = c & 1 ? 0xedb88320u ^ c >> 1 : c >> 1;
            table[i] = c;
        }
    uint32_t c = ~0u;
    for (uint8_t x : b)
        c = table[(c ^ x) & 255] ^ c >> 8;
    return ~c;
}

std::string Lower(std::string s)
{
    for (char& c : s)
        c = (char)tolower((unsigned char)c);
    return s;
}

std::string Trim(const std::string& s)
{
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == std::string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

bool ReadDisk(const std::string& path, Bytes& out)
{
    FILE* f = assets::Open(path, "rb");
    if (!f)
        return false;
    out.clear();
    uint8_t buf[65536];
    for (size_t n; (n = fread(buf, 1, sizeof buf, f)) > 0;)
        out.insert(out.end(), buf, buf + n);
    fclose(f);
    return true;
}

const size_t kMaxSize = 256u << 20;     // of all files of a package, unpacked

} // namespace

// ---- zip ----

Bytes ZipWrite(const std::vector<ZipFile>& files)
{
    Bytes out, dir;
    const uint32_t date = (2000 - 1980) << 9 | 1 << 5 | 1;
    for (const ZipFile& f : files) {
        const uint32_t at = (uint32_t)out.size(), crc = Crc(f.bytes), size = (uint32_t)f.bytes.size();
        auto common = [&](Bytes& b) {
            Put(b, 20, 2);          // the version that can read it
            Put(b, 0x800, 2);       // the name is UTF-8
            Put(b, 0, 2);           // stored
            Put(b, 0, 2);
            Put(b, date, 2);
            Put(b, crc, 4);
            Put(b, size, 4);
            Put(b, size, 4);
            Put(b, (uint32_t)f.name.size(), 2);
            Put(b, 0, 2);
        };
        Put(out, 0x04034b50, 4);
        common(out);
        out.insert(out.end(), f.name.begin(), f.name.end());
        out.insert(out.end(), f.bytes.begin(), f.bytes.end());
        Put(dir, 0x02014b50, 4);
        Put(dir, 20, 2);
        common(dir);
        Put(dir, 0, 2);
        Put(dir, 0, 2);
        Put(dir, 0, 2);
        Put(dir, 0, 4);
        Put(dir, at, 4);
        dir.insert(dir.end(), f.name.begin(), f.name.end());
    }
    const uint32_t at = (uint32_t)out.size();
    out.insert(out.end(), dir.begin(), dir.end());
    Put(out, 0x06054b50, 4);
    Put(out, 0, 4);
    Put(out, (uint32_t)files.size(), 2);
    Put(out, (uint32_t)files.size(), 2);
    Put(out, (uint32_t)dir.size(), 4);
    Put(out, at, 4);
    Put(out, 0, 2);
    return out;
}

bool ZipRead(const Bytes& z, std::vector<ZipFile>& out, std::string& wrong)
{
    out.clear();
    wrong = "it is not a zip file, or it is damaged";
    if (z.size() < 22)
        return false;
    size_t end = z.size() - 22;
    while (end > 0 && z.size() - end < 65557 && Get(z, end, 4) != 0x06054b50)
        end--;
    if (Get(z, end, 4) != 0x06054b50)
        return false;
    const uint32_t count = Get(z, end + 10, 2);
    size_t at = Get(z, end + 16, 4), total = 0;
    for (uint32_t i = 0; i < count; i++) {
        if (at > z.size() || z.size() - at < 46 || Get(z, at, 4) != 0x02014b50)
            return false;
        const uint32_t flags = Get(z, at + 8, 2), method = Get(z, at + 10, 2), crc = Get(z, at + 16, 4), packed = Get(z, at + 20, 4),
                       size = Get(z, at + 24, 4), nameLen = Get(z, at + 28, 2), local = Get(z, at + 42, 4);
        const size_t next = at + 46 + nameLen + Get(z, at + 30, 2) + Get(z, at + 32, 2);
        if (next > z.size())
            return false;
        ZipFile f;
        f.name.assign((const char*)&z[at + 46], nameLen);
        std::replace(f.name.begin(), f.name.end(), '\\', '/');
        at = next;
        if (f.name.empty() || f.name.back() == '/')
            continue;                       // a folder
        if (flags & 1) {
            wrong = "it has a password";
            return false;
        }
        if (local > z.size() || z.size() - local < 30)
            return false;
        const size_t data = (size_t)local + 30 + Get(z, local + 26, 2) + Get(z, local + 28, 2);
        if (data > z.size() || z.size() - data < packed)
            return false;
        total += size;
        if (total > kMaxSize) {
            wrong = "it is too large for a mod";
            return false;
        }
        if (method == 0 && packed == size) {
            f.bytes.assign(z.begin() + (long)data, z.begin() + (long)(data + size));
        } else if (method == 8) {
            f.bytes.resize(size);
            uint8_t none = 0;
            const int n = stbi_zlib_decode_noheader_buffer((char*)(size ? f.bytes.data() : &none), (int)size,
                                                           (const char*)&z[data], (int)packed);
            if (n != (int)size)
                return false;
        } else {
            wrong = f.name + " is packed in a way that cannot be read here";
            return false;
        }
        if (Crc(f.bytes) != crc)
            return false;
        out.push_back(std::move(f));
    }
    wrong.clear();
    return true;
}

// ---- ship.ini ----

namespace {

struct IniLine {
    size_t at, end;             // in the text, end: at the line's end
    size_t value, valueEnd;     // the value without what is round it
};

// The last line that says it, as the game takes that. insert: where a new line of the section goes, npos without the section.
bool FindIni(const std::string& text, const std::string& name, IniLine& line, size_t& insert)
{
    const size_t dot = name.find('.');
    const std::string section = Lower(name.substr(0, dot)), key = Lower(name.substr(dot + 1));
    std::string here;
    bool found = false;
    insert = std::string::npos;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        const size_t next = end == std::string::npos ? text.size() : end + 1;
        if (end == std::string::npos)
            end = text.size();
        if (end > at && text[end - 1] == '\r')
            end--;
        size_t code = std::min(text.find(';', at), end);
        const std::string s = Trim(text.substr(at, code - at));
        if (!s.empty() && s[0] == '[' && s.find(']') != std::string::npos) {
            here = Lower(s.substr(1, s.find(']') - 1));
            if (here == section)
                insert = next;
        } else if (!s.empty() && here == section) {
            insert = next;
            const size_t eq = text.find('=', at);
            if (eq < code && Lower(Trim(text.substr(at, eq - at))) == key) {
                size_t v = eq + 1, e = code;
                while (v < e && isspace((unsigned char)text[v]))
                    v++;
                while (e > v && isspace((unsigned char)text[e - 1]))
                    e--;
                line = {at, next, v, e};
                found = true;
            }
        }
        at = next;
    }
    return found;
}

} // namespace

std::string IniGet(const std::string& text, const std::string& name, bool* said)
{
    IniLine l;
    size_t insert;
    const bool found = FindIni(text, name, l, insert);
    if (said)
        *said = found;
    return found ? text.substr(l.value, l.valueEnd - l.value) : "";
}

void IniSet(std::string& text, const std::string& name, const std::string& value)
{
    IniLine l;
    size_t insert;
    if (FindIni(text, name, l, insert)) {
        text.replace(l.value, l.valueEnd - l.value, text[l.value - 1] == '=' ? " " + value : value);
        return;
    }
    const std::string nl = text.find("\r\n") != std::string::npos || text.empty() ? "\r\n" : "\n";
    const size_t dot = name.find('.');
    const std::string line = name.substr(dot + 1) + " = " + value + nl;
    if (!text.empty() && text.back() != '\n')
        text += nl;
    if (insert == std::string::npos)
        text += (text.empty() ? "" : nl) + "[" + name.substr(0, dot) + "]" + nl + line;
    else
        text.insert(std::min(insert, text.size()), line);
}

void IniRemove(std::string& text, const std::string& name)
{
    IniLine l;
    size_t insert;
    while (FindIni(text, name, l, insert))
        text.erase(l.at, l.end - l.at);
}

// ---- the icon ----

Bytes IconFromModel(const assets::Package& pkg, const assets::Model& m)
{
    // from straight above, larger than needed; the lines are where the picture changes, and round it
    const int k = 6, w = ICON_W * k, h = ICON_H * k;
    assets::View v;
    v.yaw = 0;
    v.pitch = 89.9f;
    Bytes px;
    assets::RenderModel(pkg, m, v, w, h, 0, px);
    int x0 = w, x1 = 0, y0 = h, y1 = 0;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (px[((size_t)y * w + x) * 4 + 3] > 127) {
                x0 = std::min(x0, x), x1 = std::max(x1, x + 1);
                y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
            }
    Bytes out = {0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, ICON_W, 0, ICON_H, 0, 32, 0x28};      // rows from the top
    out.resize(18 + ICON_W * ICON_H * 4, 0);
    if (x1 <= x0 || y1 <= y0)
        return out;
    const float scale = std::max((float)(x1 - x0) / (ICON_W - 4), (float)(y1 - y0) / (ICON_H - 4));
    const float ox = (x0 + x1) * 0.5f - ICON_W * 0.5f * scale, oy = (y0 + y1) * 0.5f - ICON_H * 0.5f * scale;
    std::vector<float> grey(ICON_W * ICON_H), cover(ICON_W * ICON_H);
    float least = 1e9f, most = 0;
    for (int y = 0; y < ICON_H; y++)
        for (int x = 0; x < ICON_W; x++) {
            float g = 0, c = 0;
            const int n = 4;
            for (int j = 0; j < n; j++)
                for (int i = 0; i < n; i++) {
                    const int sx = (int)(ox + (x + (i + 0.5f) / n) * scale), sy = (int)(oy + (y + (j + 0.5f) / n) * scale);
                    if (sx < 0 || sy < 0 || sx >= w || sy >= h)
                        continue;
                    const uint8_t* p = &px[((size_t)sy * w + sx) * 4];
                    if (p[3] > 127) {
                        c += 1;
                        g += p[0] * 0.3f + p[1] * 0.59f + p[2] * 0.11f;
                    }
                }
            const size_t at = (size_t)y * ICON_W + x;
            cover[at] = c / (n * n);
            grey[at] = c > 0 ? g / c : 0;
            if (cover[at] >= 0.5f) {
                least = std::min(least, grey[at]);
                most = std::max(most, grey[at]);
            }
        }
    auto in = [&](int x, int y) { return x >= 0 && y >= 0 && x < ICON_W && y < ICON_H && cover[(size_t)y * ICON_W + x] >= 0.5f; };
    for (int y = 0; y < ICON_H; y++)
        for (int x = 0; x < ICON_W; x++) {
            if (!in(x, y))
                continue;
            const float g = (grey[(size_t)y * ICON_W + x] - least) / std::max(1.0f, most - least);
            float step = 0;
            for (int d = 0; d < 2; d++) {
                const int a = x + (d == 0), b = y + (d == 1);
                if (in(a, b))
                    step = std::max(step, fabsf(grey[(size_t)b * ICON_W + a] - grey[(size_t)y * ICON_W + x]) / std::max(1.0f, most - least));
            }
            const bool rim = !in(x - 1, y) || !in(x + 1, y) || !in(x, y - 1) || !in(x, y + 1);
            const float shown = rim ? 1.0f : std::min(0.95f, 0.18f + 0.42f * g + (step > 0.12f ? 0.25f + step : 0.0f));
            uint8_t* o = &out[18 + ((size_t)y * ICON_W + x) * 4];
            o[0] = o[1] = o[2] = (uint8_t)(shown * 15 + 0.5f) * 17;
            o[3] = 255;
        }
    return out;
}

// ---- packing ----

std::string CheckFolderName(const std::string& n)
{
    if (n.empty() || n.size() > 32)
        return "the name needs 1 to 32 letters";
    for (char c : n)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_'))
            return "the name may only have small letters, digits and _";
    if (n[0] == '_')
        return "the game leaves folders with _ in front alone";
    if (n == "editor")
        return "\"editor\" is the folder that the editor saves levels in";
    return "";
}

bool WriteFile(const std::string& path, const Bytes& bytes)
{
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(assets::HostPath(path)).parent_path(), ec);
    FILE* f = assets::Open(path, "wb");
    if (!f)
        return false;
    const bool ok = fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
    return fclose(f) == 0 && ok;
}

namespace {

// Is it a file of the game, under whatever name?
bool IsGames(const Bytes& b)
{
    Bytes game;
    for (const assets::File& f : assets::Files())
        if (f.group != "mods" && f.size == b.size() && b.size() >= 16 && assets::ReadGameFile(f.group, f.path, game) && game == b)
            return true;
    return false;
}

// A sound that tools/extract/leader_speech.py took from a disc: it says so at its beginning.
bool IsFromDisc(const Bytes& b)
{
    static const char mark[] = "From a game disc: never publish";
    const auto end = b.begin() + (std::ptrdiff_t)std::min<size_t>(b.size(), 512);
    return std::search(b.begin(), end, mark, mark + sizeof mark - 1) != end;
}

} // namespace

static bool IsProgram(const std::string& low);

Plan MakePlan(const std::string& folder)
{
    Plan p;
    p.folder = folder;
    const std::string bad = CheckFolderName(folder);
    if (!bad.empty())
        p.wrong.push_back("The folder cannot be called " + folder + ": " + bad);
    const std::string root = "mods/" + folder + "/";
    std::string ini;
    bool changed = false, disc = false;
    for (const assets::File& f : assets::Files()) {
        if (f.group != "mods" || f.path.compare(0, root.size(), root) != 0)
            continue;
        Item it;
        it.path = f.path;
        it.name = f.path.substr(root.size());
        it.size = f.size;
        Bytes b;
        if (!ReadDisk(f.path, b)) {
            p.wrong.push_back("Cannot read " + f.path);
            continue;
        }
        const std::string low = Lower(it.name);
        if (IsProgram(low)) {
            p.notes.push_back(it.name + " stays out: a mod has no programs in it.");
            continue;
        }
        if (low == "ship.ini")
            ini.assign(b.begin(), b.end());
        const size_t slash = it.name.find('/');
        Bytes game;
        const bool wav = low.size() > 4 && low.compare(low.size() - 4, 4, ".wav") == 0;
        if (wav && IsFromDisc(b)) {
            it.origin = GAME;
            disc = true;
        } else if (wav) {
            WavSound w = {};
            if (const char* wrong = wav_Read(b.data(), (uint32_t)b.size(), &w))
                p.notes.push_back("The game cannot play " + it.name + ": " + wrong + ".");
            free(w.pcm);
        }
        if (low == "data.dat" || low == "data.hdr" || IsGames(b))
            it.origin = GAME;
        else if (slash != std::string::npos && assets::ReadGameFile(low.substr(0, slash), it.name.substr(slash + 1), game))
            it.origin = CHANGED;
        it.take = it.origin == OWN && low.find("thumbs.db") == std::string::npos && it.name[0] != '.';
        changed |= it.origin == CHANGED;
        p.items.push_back(std::move(it));
    }
    if (p.items.empty()) {
        p.wrong.push_back("There are no files in mods/" + folder);
        return p;
    }
    if (changed)
        p.notes.push_back("Files that change one of the game's are left out unless you tick them: what is in them may still be the game's, "
                          "and that is not yours to give away.");
    if (disc)
        p.notes.push_back("The sounds taken from a game's disc stay out. Everyone can take them from their own with tools/extract/leader_speech.py; "
                          "without them the ship is just not described.");
    if (ini.empty())
        return p;
    // what the ship names
    p.package = Trim(IniGet(ini, "ship.package"));
    std::replace(p.package.begin(), p.package.end(), '\\', '/');
    for (const char* tail : {"_HMT", "_HOB"}) {
        const std::string name = "data/" + p.package + tail;
        bool here = false;
        for (Item& it : p.items)
            here |= Lower(it.name) == Lower(name);
        Bytes b;
        if (here || p.package.empty())
            continue;
        const assets::File* other = nullptr;
        for (const assets::File& f : assets::Files()) {
            const size_t slash = f.group == "mods" ? f.path.find('/', 5) : std::string::npos;
            if (slash != std::string::npos && !other && Lower(f.path.substr(slash + 1)) == Lower(name))
                other = &f;
        }
        if (assets::ReadGameFile("data", p.package + tail, b)) {
            if (!strcmp(tail, "_HOB"))
                p.notes.push_back("The model is the game's own (" + p.package + "). The package names it, everyone has it already.");
        } else if (other && ReadDisk(other->path, b)) {
            Item it;
            it.path = other->path;
            it.name = name;
            it.size = other->size;
            it.origin = IsGames(b) ? GAME : OTHER_MOD;
            it.take = it.origin == OTHER_MOD;
            p.items.push_back(std::move(it));
            p.notes.push_back(name + " is taken from " + other->path.substr(0, other->path.find('/', 5)) + ".");
        } else {
            p.wrong.push_back("The ship's " + name + " is not there.");
        }
    }
    for (const char* key : {"icon.file", "icon.shield_file"}) {
        std::string icon = IniGet(ini, key);
        std::replace(icon.begin(), icon.end(), '\\', '/');
        bool here = icon.empty();
        for (const Item& it : p.items)
            here |= Lower(it.name) == Lower(icon);
        if (!here)
            p.wrong.push_back("The ship's picture " + icon + " is not there.");
    }
    if (IniGet(ini, "icon.file").empty())
        p.notes.push_back("The ship has no icon of its own, the game shows the TIE Fighter's.");
    return p;
}

std::string WritePackage(const Plan& plan, std::string& path)
{
    std::vector<ZipFile> files;
    for (const Item& it : plan.items) {
        if (!it.take || it.origin == GAME)
            continue;
        ZipFile f;
        f.name = plan.folder + "/" + it.name;
        f.bytes = it.bytes;
        if (!it.path.empty() && !ReadDisk(it.path, f.bytes))
            return "cannot read " + it.path;
        files.push_back(std::move(f));
    }
    if (files.empty())
        return "nothing is chosen";
    path = "mods/_packages/" + plan.folder + ".zip";
    return WriteFile(path, ZipWrite(files)) ? "" : "cannot write " + path;
}

// ---- unpacking ----

std::vector<std::string> FindPackages()
{
    std::vector<std::string> out;
    for (const char* dir : {"mods", "mods/_packages"}) {
        std::error_code ec;
        for (std::filesystem::directory_iterator it(assets::HostPath(dir), ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = it->path().filename().string();
            if (name.size() > 4 && Lower(name.substr(name.size() - 4)) == ".zip")
                out.push_back(std::string(dir) + "/" + name);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

static bool IsProgram(const std::string& low)
{
    static const char* const ends[] = {".exe", ".dll", ".com", ".scr", ".bat", ".cmd", ".ps1", ".vbs", ".js", ".wsf", ".hta", ".msi", ".lnk",
                                       ".pif", ".reg", ".jar", ".sh", ".so", ".py", ".url"};
    for (const char* e : ends) {
        const size_t n = strlen(e);
        if (low.size() >= n && low.compare(low.size() - n, n, e) == 0)
            return true;
    }
    return false;
}

Import OpenPackage(const std::string& path)
{
    Import in;
    Bytes z;
    if (!ReadDisk(path, z)) {
        in.wrong = "it cannot be read";
        return in;
    }
    if (!ZipRead(z, in.files, in.wrong))
        return in;
    for (size_t i = in.files.size(); i-- > 0;)
        if (in.files[i].name.compare(0, 9, "__MACOSX/") == 0)
            in.files.erase(in.files.begin() + (long)i);
    if (in.files.empty()) {
        in.wrong = "it is empty";
        return in;
    }
    // one folder with the mod in it, or the mod's files themselves: then the zip's name is the mod's
    std::string root = in.files[0].name.substr(0, in.files[0].name.find('/') + 1);
    for (const ZipFile& f : in.files)
        if (root.empty() || f.name.compare(0, root.size(), root) != 0)
            root.clear();
    if (Lower(root) == "data/" || Lower(root) == "data2/")
        root.clear();
    if (root.empty()) {
        const std::string file = path.substr(path.rfind('/') + 1);
        in.folder = Lower(file.substr(0, file.size() - 4));
    } else {
        in.folder = root.substr(0, root.size() - 1);
        for (ZipFile& f : in.files)
            f.name = f.name.substr(root.size());
    }
    const std::string bad = CheckFolderName(in.folder);
    if (!bad.empty()) {
        in.wrong = "its folder is called \"" + in.folder + "\": " + bad;
        return in;
    }
    bool useful = false;
    for (const ZipFile& f : in.files) {
        // nothing may leave the folder, on any system
        const std::string n = "/" + f.name + "/";
        bool ok = !f.name.empty() && f.name.size() < 200 && n.find("//") == std::string::npos && n.find("/../") == std::string::npos &&
                  n.find("/./") == std::string::npos;
        for (char c : f.name)
            ok &= (unsigned char)c >= 32 && !strchr(":*?\"<>|", c);
        if (!ok) {
            in.wrong = "it has a file that does not belong into a mod: " + f.name;
            return in;
        }
        const std::string low = Lower(f.name);
        if (IsProgram(low)) {                   // a mod is data only
            in.wrong = "it has a program in it, which a mod never needs: " + f.name;
            return in;
        }
        useful |= low == "ship.ini" || low.compare(0, 5, "data/") == 0 || low.compare(0, 6, "data2/") == 0 ||
                  (low.compare(0, 7, "speech/") == 0 && low.size() > 4 && low.compare(low.size() - 4, 4, ".wav") == 0);
    }
    if (!useful)
        in.wrong = "it has neither a ship.ini nor a folder \"data\" or \"speech\": this is not a mod";
    for (const std::string& m : assets::ModFolders())
        in.there |= Lower(m) == Lower(in.folder);
    return in;
}

std::string Install(const Import& in)
{
    if (!in.wrong.empty())
        return in.wrong;
    for (const ZipFile& f : in.files)
        if (!WriteFile("mods/" + in.folder + "/" + f.name, f.bytes))
            return "cannot write mods/" + in.folder + "/" + f.name;
    return "";
}

} // namespace modpack
