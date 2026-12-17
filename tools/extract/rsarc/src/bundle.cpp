// BUND container (BUNDLE.000/.001/.002, DATA/BUNDLE.000/.001).
// Layout:
//   "BUND" be32 size, then chunks (tag[4] + be32 size + payload, no padding).
//   BNHD: 34-byte header (LE fields), u16 LE hash table, 252-byte LE entry records.
//   BNDT: concatenated entry payloads; entry offsets are relative to BNDT payload start.
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <numeric>

#include "common.hpp"

namespace rsarc {
namespace {

constexpr std::size_t kHeaderSize = 34;
constexpr std::size_t kEntrySize = 252;
constexpr std::size_t kNameField = 200;
constexpr std::size_t kReservedSize = 44;   // observed all zero

struct Chunk {
    std::string tag;
    std::size_t data_off;  // absolute file offset of payload
    std::uint32_t size;
};

struct Entry {
    std::string name;     // decoded name, e.g. \SCOUNDREL\DATA\...
    Bytes name_tail;      // raw on-disk bytes after the terminator (stale buffer bytes), zero-trimmed
    std::uint32_t size = 0;
    std::uint32_t off = 0;
    Bytes reserved;       // trailing 44 bytes, zero-trimmed
    std::uint32_t bucket = 0;
};

struct Bundle {
    Bytes file;
    std::uint32_t bund_size = 0;
    Bytes trailing;  // bytes after the BUND chunk (none observed)
    std::vector<Chunk> chunks;
    Bytes header;    // 34 bytes
    std::vector<Entry> entries;
    std::uint32_t bucket_count = 0;
    std::uint8_t key = 0;
    const Chunk* bndt = nullptr;
};

Bundle parse(const fs::path& path) {
    Bundle b;
    b.file = read_file(path);
    const auto& f = b.file;
    if (f.size() < 8 || std::string(f.begin(), f.begin() + 4) != "BUND") throw Error("not a BUND file");
    b.bund_size = rd_be32(f, 4);
    std::size_t end = 8 + std::size_t(b.bund_size);
    if (end > f.size()) throw Error("BUND size exceeds file");
    b.trailing.assign(f.begin() + end, f.end());
    for (std::size_t o = 8; o < end;) {
        if (o + 8 > end) throw Error("truncated chunk header");
        Chunk c{std::string(f.begin() + o, f.begin() + o + 4), o + 8, rd_be32(f, o + 4)};
        if (c.data_off + c.size > end) throw Error("chunk " + c.tag + " exceeds BUND");
        b.chunks.push_back(c);
        o = c.data_off + c.size;
    }
    const Chunk* hd = nullptr;
    for (auto& c : b.chunks) {
        if (c.tag == "BNHD") hd = &c;
        if (c.tag == "BNDT") b.bndt = &c;
    }
    if (!hd) throw Error("no BNHD chunk");
    std::span<const std::uint8_t> h(f.data() + hd->data_off, hd->size);
    if (h.size() < kHeaderSize) throw Error("BNHD too small");
    b.header.assign(h.begin(), h.begin() + kHeaderSize);
    b.bucket_count = rd_le16(h, 6);              // +0x06 bucket count
    std::uint32_t count = rd_le16(h, 10);        // +0x0A entry count
    b.key = h[14];                               // +0x0E name XOR key
    std::size_t tab = kHeaderSize, ents = tab + 2 * std::size_t(b.bucket_count);
    if (ents + count * kEntrySize != h.size()) throw Error("BNHD size does not match header counts");
    b.entries.resize(count);
    for (std::uint32_t i = 0; i < b.bucket_count; ++i) {
        std::uint16_t v = rd_le16(h, tab + 2 * i);
        if (v == count) continue;  // empty bucket marker = entry count
        if (v > count) throw Error("hash table value out of range");
        b.entries[v].bucket = i;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        auto e = h.subspan(ents + i * kEntrySize, kEntrySize);
        Entry& en = b.entries[i];
        std::size_t n = 0;
        while (n < kNameField && (e[n] ^ b.key) != 0) en.name.push_back(char(e[n++] ^ b.key));
        if (n == kNameField) throw Error("unterminated name");
        auto tail = trim_zeros(e.subspan(n + 1, kNameField - n - 1));
        en.name_tail.assign(tail.begin(), tail.end());
        en.size = rd_le32(e, 200);
        en.off = rd_le32(e, 204);
        auto rsv = trim_zeros(e.subspan(208, kReservedSize));
        en.reserved.assign(rsv.begin(), rsv.end());
    }
    return b;
}

fs::path entry_path(const std::string& name) {
    fs::path p = "files";
    std::size_t s = 0;
    while (s <= name.size()) {
        std::size_t e = name.find('\\', s);
        if (e == std::string::npos) e = name.size();
        if (e > s) p /= safe_component(name.substr(s, e - s));
        s = e + 1;
    }
    return p;
}

}  // namespace

int bundle_list(const fs::path& file) {
    Bundle b = parse(file);
    std::printf("BUND size=%u chunks:", b.bund_size);
    for (auto& c : b.chunks) std::printf(" %s(%u)", c.tag.c_str(), c.size);
    std::printf("\nentries=%zu buckets=%u key=0x%02x data=%s\n", b.entries.size(), b.bucket_count, b.key,
                b.bndt ? "present" : "absent (index-only bundle)");
    std::printf("%-6s %-6s %10s %10s  %s\n", "index", "bucket", "offset", "size", "name");
    for (std::size_t i = 0; i < b.entries.size(); ++i) {
        auto& e = b.entries[i];
        std::printf("%-6zu %-6u %10u %10u  %s\n", i, e.bucket, e.off, e.size, e.name.c_str());
    }
    return 0;
}

int bundle_extract(const fs::path& file, const fs::path& outdir) {
    Bundle b = parse(file);
    fs::create_directories(outdir);
    std::ofstream m(outdir / "manifest.txt");
    m << "rsarc-bundle version=1\n";
    m << "# BUND container. Do not reorder 'entry' lines unless you also want a different on-disk order.\n";
    m << "bund size=" << b.bund_size << " trailing=" << (b.trailing.empty() ? "-" : to_hex(b.trailing)) << "\n";
    m << "header hex=" << to_hex(b.header) << "\n";
    int raw_idx = 0;
    for (auto& c : b.chunks) {
        if (c.tag == "BNHD" || c.tag == "BNDT") {
            m << "chunk tag=" << c.tag << " size=" << c.size << "\n";
        } else {
            std::string rp = "raw/chunk" + std::to_string(raw_idx++) + ".bin";
            write_file(outdir / rp, std::span(b.file.data() + c.data_off, c.size));
            m << "chunk tag=" << pct_encode(c.tag) << " size=" << c.size << " path=" << rp << "\n";
        }
    }
    std::size_t written = 0;
    for (auto& e : b.entries) {
        fs::path rel = entry_path(e.name);
        if (b.bndt) {
            if (std::size_t(e.off) + e.size > b.bndt->size) throw Error("entry data out of range: " + e.name);
            write_file(outdir / rel, std::span(b.file.data() + b.bndt->data_off + e.off, e.size));
            ++written;
        }
        m << "entry bucket=" << e.bucket << " off=" << e.off << " size=" << e.size
          << " tail=" << (e.name_tail.empty() ? "-" : to_hex(e.name_tail))
          << " rsv=" << (e.reserved.empty() ? "-" : to_hex(e.reserved)) << " name=" << pct_encode(e.name)
          << " path=" << rel.generic_string() << "\n";
    }
    std::printf("%s: %zu entries, %zu files written to %s\n", file.string().c_str(), b.entries.size(), written,
                outdir.string().c_str());
    return 0;
}

int bundle_pack(const fs::path& dir, const fs::path& file) {
    auto lines = read_manifest(dir / "manifest.txt");
    if (lines.empty() || lines[0].kind != "rsarc-bundle") throw Error("not a bundle manifest");
    Bytes header, trailing;
    std::uint32_t stored_bund = 0;
    struct ChunkSpec { std::string tag; std::string path; std::uint32_t size; };
    std::vector<ChunkSpec> chunks;
    struct E { Entry e; std::string path; };
    std::vector<E> ents;
    for (auto& l : lines) {
        if (l.kind == "bund") {
            stored_bund = l.num("size");
            trailing = from_hex(l.get("trailing"));
        } else if (l.kind == "header") {
            header = from_hex(l.get("hex"));
        } else if (l.kind == "chunk") {
            chunks.push_back({pct_decode(l.get("tag")), l.has("path") ? l.get("path") : "", l.num("size")});
        } else if (l.kind == "entry") {
            E x;
            x.e.bucket = l.num("bucket");
            x.e.off = l.num("off");
            x.e.size = l.num("size");
            x.e.name_tail = from_hex(l.get("tail"));
            x.e.reserved = from_hex(l.get("rsv"));
            x.e.name = pct_decode(l.get("name"));
            x.path = l.get("path");
            ents.push_back(std::move(x));
        }
    }
    if (header.size() != kHeaderSize) throw Error("bad header in manifest");
    const std::uint8_t key = header[14];
    const std::uint32_t buckets = rd_le16(header, 6);
    // Entry count is re-derived from the manifest.
    header[10] = std::uint8_t(ents.size());
    header[11] = std::uint8_t(ents.size() >> 8);
    bool has_data = std::any_of(chunks.begin(), chunks.end(), [](auto& c) { return c.tag == "BNDT"; });

    // Data layout: payloads are packed back to back with no padding, in ascending
    // order of their original offsets (ties keep manifest order). Sizes come from the files.
    std::vector<std::size_t> order(ents.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](auto a, auto c) { return ents[a].e.off < ents[c].e.off; });
    Bytes bndt;
    if (has_data) {
        for (auto i : order) {
            Bytes d = read_file(dir / ents[i].path);
            if (d.size() != ents[i].e.size)
                std::fprintf(stderr, "note: %s size changed %u -> %zu\n", ents[i].path.c_str(), ents[i].e.size,
                             d.size());
            std::uint32_t off = std::uint32_t(bndt.size());
            if (off != ents[i].e.off)
                std::fprintf(stderr, "note: %s offset relocated %u -> %u\n", ents[i].path.c_str(), ents[i].e.off, off);
            ents[i].e.off = off;
            ents[i].e.size = std::uint32_t(d.size());
            bndt.insert(bndt.end(), d.begin(), d.end());
        }
    }

    // BNHD
    Bytes bnhd = header;
    std::vector<std::uint16_t> table(buckets, std::uint16_t(ents.size()));
    for (std::size_t i = 0; i < ents.size(); ++i) {
        auto bk = ents[i].e.bucket;
        if (bk >= buckets) throw Error("bucket out of range for " + ents[i].e.name);
        if (table[bk] != ents.size()) throw Error("bucket collision for " + ents[i].e.name);
        table[bk] = std::uint16_t(i);
    }
    for (auto v : table) put_le16(bnhd, v);
    for (auto& x : ents) {
        const Entry& e = x.e;
        if (e.name.size() + 1 + e.name_tail.size() > kNameField) throw Error("name too long: " + e.name);
        Bytes nf(kNameField, 0);
        for (std::size_t i = 0; i < e.name.size(); ++i) nf[i] = std::uint8_t(e.name[i]) ^ key;
        nf[e.name.size()] = key;  // terminator, XORed like the name
        std::copy(e.name_tail.begin(), e.name_tail.end(), nf.begin() + e.name.size() + 1);
        bnhd.insert(bnhd.end(), nf.begin(), nf.end());
        put_le32(bnhd, e.size);
        put_le32(bnhd, e.off);
        Bytes rsv(kReservedSize, 0);
        if (e.reserved.size() > kReservedSize) throw Error("reserved too long");
        std::copy(e.reserved.begin(), e.reserved.end(), rsv.begin());
        bnhd.insert(bnhd.end(), rsv.begin(), rsv.end());
    }

    Bytes out = {'B', 'U', 'N', 'D', 0, 0, 0, 0};
    for (auto& c : chunks) {
        Bytes payload;
        if (c.tag == "BNHD") payload = bnhd;
        else if (c.tag == "BNDT") payload = bndt;
        else payload = read_file(dir / c.path);
        if (c.tag.size() != 4) throw Error("bad chunk tag");
        out.insert(out.end(), c.tag.begin(), c.tag.end());
        put_be32(out, std::uint32_t(payload.size()));
        out.insert(out.end(), payload.begin(), payload.end());
    }
    std::uint32_t bund = std::uint32_t(out.size() - 8);
    if (bund != stored_bund) std::fprintf(stderr, "note: BUND size %u -> %u\n", stored_bund, bund);
    set_be32(out, 4, bund);
    out.insert(out.end(), trailing.begin(), trailing.end());
    write_file(file, out);
    std::printf("wrote %s (%zu bytes, %zu entries)\n", file.string().c_str(), out.size(), ents.size());
    return 0;
}

}  // namespace rsarc
