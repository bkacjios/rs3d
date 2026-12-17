// "ifpr" force-feedback effect file (BUNDLE.003). Layout:
//   char magic[4] = "ifpr"; u32le effect_count; then effect_count records:
//   { u32le record_size (includes these 4 bytes); char name[]\0; char type[]\0; u8 0;
//     u32le id_block_size (includes these 4 bytes); key\0value\0 pairs (ID, ContainedObjects);
//     key\0value\0 parameter pairs to end of record }
#include <cstdio>
#include <fstream>

#include "common.hpp"

namespace rsarc {
namespace {

struct Rec {
    std::size_t off;  // offset of size field
    std::uint32_t size;
};

std::vector<Rec> parse(const Bytes& f, Bytes& trailing) {
    if (f.size() < 8 || std::string(f.begin(), f.begin() + 4) != "ifpr") throw Error("not an ifpr file");
    std::uint32_t n = rd_le32(f, 4);
    std::vector<Rec> r;
    std::size_t o = 8;
    for (std::uint32_t i = 0; i < n; ++i) {
        std::uint32_t sz = rd_le32(f, o);
        if (sz < 4 || o + sz > f.size()) throw Error("bad ifpr record size");
        r.push_back({o, sz});
        o += sz;
    }
    trailing.assign(f.begin() + o, f.end());
    return r;
}

std::vector<std::string> strings(std::span<const std::uint8_t> b) {
    std::vector<std::string> v;
    std::string cur;
    for (auto c : b) {
        if (!c) {
            v.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(char(c));
        }
    }
    return v;
}

}  // namespace

int ifpr_list(const fs::path& file) {
    Bytes f = read_file(file), tr;
    auto recs = parse(f, tr);
    std::printf("ifpr effects=%zu trailing=%zu\n", recs.size(), tr.size());
    for (auto& r : recs) {
        std::span<const std::uint8_t> p(f.data() + r.off + 4, r.size - 4);
        auto s = strings(p);
        std::string name = s.size() > 0 ? s[0] : "?", type = s.size() > 1 ? s[1] : "?";
        std::size_t q = name.size() + type.size() + 3;
        std::uint32_t idsz = q + 4 <= p.size() ? rd_le32(p, q) : 0;
        std::printf("  %-22s %-13s size=%u\n", name.c_str(), type.c_str(), r.size);
        if (q + idsz <= p.size() && idsz >= 4) {
            auto ids = strings(p.subspan(q + 4, idsz - 4));
            for (std::size_t i = 0; i + 1 < ids.size(); i += 2) std::printf("      [%s] %s\n", ids[i].c_str(), ids[i + 1].c_str());
            auto kv = strings(p.subspan(q + idsz));
            for (std::size_t i = 0; i + 1 < kv.size(); i += 2) std::printf("      %s = %s\n", kv[i].c_str(), kv[i + 1].c_str());
        }
    }
    return 0;
}

int ifpr_extract(const fs::path& file, const fs::path& outdir) {
    Bytes f = read_file(file), tr;
    auto recs = parse(f, tr);
    fs::create_directories(outdir);
    std::ofstream m(outdir / "manifest.txt");
    m << "rsarc-ifpr version=1\n";
    m << "trailing hex=" << (tr.empty() ? "-" : to_hex(tr)) << "\n";
    for (std::size_t i = 0; i < recs.size(); ++i) {
        std::span<const std::uint8_t> p(f.data() + recs[i].off + 4, recs[i].size - 4);
        auto s = strings(p);
        char idx[24];
        std::snprintf(idx, sizeof idx, "%03zu", i);
        std::string rel = std::string("files/") + idx + "_" + safe_component(s.empty() ? "effect" : s[0]) + ".ifrec";
        write_file(outdir / rel, p);
        m << "record path=" << rel << "\n";
    }
    std::printf("%s: %zu effect records written to %s\n", file.string().c_str(), recs.size(), outdir.string().c_str());
    return 0;
}

int ifpr_pack(const fs::path& dir, const fs::path& file) {
    auto lines = read_manifest(dir / "manifest.txt");
    if (lines.empty() || lines[0].kind != "rsarc-ifpr") throw Error("not an ifpr manifest");
    Bytes out = {'i', 'f', 'p', 'r', 0, 0, 0, 0}, tr;
    std::uint32_t n = 0;
    for (auto& l : lines) {
        if (l.kind == "trailing") tr = from_hex(l.get("hex"));
        if (l.kind == "record") {
            Bytes p = read_file(dir / l.get("path"));
            put_le32(out, std::uint32_t(p.size() + 4));
            out.insert(out.end(), p.begin(), p.end());
            ++n;
        }
    }
    set_le32(out, 4, n);
    out.insert(out.end(), tr.begin(), tr.end());
    write_file(file, out);
    std::printf("wrote %s (%zu bytes, %u effects)\n", file.string().c_str(), out.size(), n);
    return 0;
}

}  // namespace rsarc
