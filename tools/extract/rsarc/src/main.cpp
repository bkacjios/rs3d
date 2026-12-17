// rsarc: lossless extractor/repacker for Star Wars: Rogue Squadron 3D (PC) archives.
// The formats: docs/formats.md and the comments in each file.
//
//   rsarc list    <file>
//   rsarc extract <file> <outdir>
//   rsarc pack    <dir>  <file>
//
// <file> may be a BUND bundle (BUNDLE.000/.001/.002), an "ifpr" effect file (BUNDLE.003), or
// DATA.HDR / DATA.DAT (the pair is located by replacing the extension).
#include <cstdio>
#include <cstring>
#include <fstream>

#include "common.hpp"

using namespace rsarc;

namespace {

enum class Kind { Bundle, Dat, Ifpr };

bool ieq_ext(const fs::path& p, const char* ext) {
    auto e = p.extension().string();
    if (e.size() != std::strlen(ext)) return false;
    for (std::size_t i = 0; i < e.size(); ++i)
        if (std::toupper(static_cast<unsigned char>(e[i])) != ext[i]) return false;
    return true;
}

fs::path sibling(const fs::path& p, const char* ext_upper) {
    fs::path up = p, low = p;
    up.replace_extension(ext_upper);
    std::string l = ext_upper;
    for (auto& c : l) c = char(std::tolower(static_cast<unsigned char>(c)));
    low.replace_extension(l);
    return fs::exists(low) && !fs::exists(up) ? low : up;
}

Kind detect_file(const fs::path& p) {
    if (ieq_ext(p, ".HDR") || ieq_ext(p, ".DAT")) return Kind::Dat;
    std::ifstream f(p, std::ios::binary);
    char m[4] = {};
    f.read(m, 4);
    if (std::memcmp(m, "BUND", 4) == 0) return Kind::Bundle;
    if (std::memcmp(m, "ifpr", 4) == 0) return Kind::Ifpr;
    throw Error("unrecognized archive: " + p.string());
}

Kind detect_dir(const fs::path& d) {
    std::ifstream f(d / "manifest.txt");
    std::string first;
    f >> first;
    if (first == "rsarc-bundle") return Kind::Bundle;
    if (first == "rsarc-dat") return Kind::Dat;
    if (first == "rsarc-ifpr") return Kind::Ifpr;
    throw Error("no recognizable manifest.txt in " + d.string());
}

int usage() {
    std::fprintf(stderr,
                 "usage:\n  rsarc list <file>\n  rsarc extract <file> <outdir>\n  rsarc pack <dir> <file>\n"
                 "<file>: BUNDLE.00x (BUND or ifpr) or DATA.HDR/DATA.DAT (pair located by extension)\n");
    return 2;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return usage();
    std::string cmd = argv[1];
    try {
        if (cmd == "list" && argc == 3) {
            fs::path f = argv[2];
            switch (detect_file(f)) {
                case Kind::Bundle: return bundle_list(f);
                case Kind::Ifpr: return ifpr_list(f);
                case Kind::Dat: return dat_list(sibling(f, ".HDR"), sibling(f, ".DAT"));
            }
        } else if (cmd == "extract" && argc == 4) {
            fs::path f = argv[2], o = argv[3];
            switch (detect_file(f)) {
                case Kind::Bundle: return bundle_extract(f, o);
                case Kind::Ifpr: return ifpr_extract(f, o);
                case Kind::Dat: return dat_extract(sibling(f, ".HDR"), sibling(f, ".DAT"), o);
            }
        } else if (cmd == "pack" && argc == 4) {
            fs::path d = argv[2], f = argv[3];
            switch (detect_dir(d)) {
                case Kind::Bundle: return bundle_pack(d, f);
                case Kind::Ifpr: return ifpr_pack(d, f);
                case Kind::Dat: {
                    fs::path h = f, t = f;
                    h.replace_extension(".HDR");
                    t.replace_extension(".DAT");
                    return dat_pack(d, h, t);
                }
            }
        }
        return usage();
    } catch (const std::exception& e) {
        std::fprintf(stderr, "rsarc: error: %s\n", e.what());
        return 1;
    }
}
