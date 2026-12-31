// The editor's asset reader (src/editor/asset_db.cpp) on the game's archive, without the game:
//   t_assets GAME_DATA_DIR OUT_DIR [package ...]
// GAME_DATA_DIR holds DATA.HDR / DATA.DAT (the game's DATA/OUT). Checks that every package, picture list and sample reads,
// and writes a contact sheet of model previews and textures as OUT_DIR/*.ppm to look at. Exit 1 on a failure.
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

#include "editor/asset_db.h"

static const char* s_dir;
extern "C" const char* ed_ArchiveDir(void) { return s_dir; }
extern "C" void re_Log(const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}
extern "C" void re_LogAt(int, const char* fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
}

static void WritePpm(const std::string& path, int w, int h, const std::vector<uint8_t>& rgba)
{
    FILE* f = fopen(path.c_str(), "wb");
    if (!f)
        return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++)
        fwrite(&rgba[(size_t)i * 4], 1, 3, f);
    fclose(f);
}

int main(int argc, char** argv)
{
    if (argc < 3) {
        fprintf(stderr, "usage: t_assets GAME_DATA_DIR OUT_DIR [package ...]\n");
        return 2;
    }
    s_dir = argv[1];
    const std::string out = argv[2];
    int bad = 0, models = 0, tris = 0, textures = 0, empty = 0;
    printf("%u files\n", (unsigned)assets::Files().size());
    for (const assets::PackageInfo& pi : assets::PackageList()) {
        const assets::Package* pk = assets::GetPackage(pi.path);
        if (!pk->error.empty()) {
            printf("FAIL %s: %s\n", pi.path.c_str(), pk->error.c_str());
            bad++;
            continue;
        }
        for (const assets::Image& im : pk->textures)
            textures += im.w > 0;
        for (const assets::Model& m : pk->models) {
            models++;
            tris += m.triangles;
            empty += m.triangles == 0;
        }
    }
    printf("%u packages, %d models (%d without triangles), %d triangles, %d textures, %d failed\n",
           (unsigned)assets::PackageList().size(), models, empty, tris, textures, bad);
    int lists = 0, frames = 0;
    std::vector<uint8_t> b;
    for (const assets::File& f : assets::Files()) {
        std::vector<assets::Image> v;
        if (assets::Read(f, b) && assets::DecodePictureList(b, v)) {
            lists++;
            frames += (int)v.size();
        }
    }
    printf("%d picture lists, %d pictures\n", lists, frames);
    int samples = 0;
    double secs = 0;
    for (const assets::Sample& s : assets::Samples()) {
        std::vector<int16_t> pcm;
        if (!assets::SamplePcm(s, pcm)) {
            printf("FAIL sample %d\n", s.id);
            bad++;
            continue;
        }
        samples++;
        secs += (double)pcm.size() / s.rate;
    }
    printf("%d samples, %.1f s\n", samples, secs);

    // animation clips: each read, its model found, and a strip of 8 poses (160 px) written
    int clips = 0;
    for (const assets::File& f : assets::Files()) {
        if (f.group != "data" || !assets::IsClipPath(f.path))
            continue;
        const assets::Clip* c = assets::GetClip(f.path);
        clips++;
        // written back byte for byte; the game's own clips pass the check
        {
            std::vector<uint8_t> orig;
            assets::ReadPath(f.path, orig);
            const std::vector<uint8_t> again = assets::WriteClip(*c);
            if (again != orig) {
                size_t at = 0;
                while (at < again.size() && at < orig.size() && again[at] == orig[at])
                    at++;
                printf("FAIL %s written back differs (%zu vs %zu bytes, first at 0x%zx)\n", f.path.c_str(), again.size(),
                       orig.size(), at);
                bad++;
            }
            const std::string why = assets::CheckClip(*c);
            if (!why.empty()) {
                printf("FAIL %s: %s\n", f.path.c_str(), why.c_str());
                bad++;
            }
            // a key added halfway between two keys keeps the motion; deleting it again gives the file back
            assets::Clip e = *c;
            for (assets::ClipNode& n : e.tracks[0].nodes) {
                if (n.times.size() < 2)
                    continue;
                const int t = (n.times[0] + n.times[1]) / 2;
                if (t == n.times[0])
                    continue;
                const assets::KeyValues before = assets::NodeValuesAt(n, -1, t + 1);
                const int k = assets::AddKey(n, t);
                const assets::KeyValues after = assets::NodeValuesAt(n, -1, t + 1);
                double worst = 0;
                for (int i = 0; i < 3; i++)
                    worst = std::max({worst, fabs(before.pos[i] - after.pos[i]), fabs(before.pivot[i] - after.pivot[i]),
                                      fabs(before.scale[i] - after.scale[i])});
                if (worst > 1.0) {
                    printf("FAIL %s: adding a key moved the node by %.1f\n", f.path.c_str(), worst);
                    bad++;
                }
                if (!assets::CheckClip(e).empty()) {
                    printf("FAIL %s after adding a key: %s\n", f.path.c_str(), assets::CheckClip(e).c_str());
                    bad++;
                }
                assets::DeleteKey(n, k);
            }
            if (assets::WriteClip(e) != orig) {
                printf("FAIL %s: add and delete did not give the file back\n", f.path.c_str());
                bad++;
            }
        }
        const std::string model = assets::ClipModel(f.path);
        const std::string pkPath = assets::PackageOfModel(model, "");
        const assets::Package* pk = pkPath.empty() ? nullptr : assets::GetPackage(pkPath);
        const assets::Model* m = nullptr;
        for (size_t i = 0; pk && i < pk->models.size(); i++)
            if (pk->models[i].name == model)
                m = &pk->models[i];
        printf("clip %-22s %zu tracks", f.path.c_str(), c->tracks.size());
        for (const assets::ClipTrack& t : c->tracks)
            printf(" [%zu nodes, %08x %08x %04x]", t.nodes.size(), t.unk04, t.unk08, t.unk0c);
        printf(" %d keys, model %s (%zu bones)\n", c->keys, model.c_str(), m ? m->bones.size() : 0);
        if (!m) {
            printf("FAIL no model for %s\n", f.path.c_str());
            bad++;
            continue;
        }
        if (c->tracks.empty() || (c->tracks[0].nodes.size() + 1 != m->bones.size() && c->tracks[0].nodes.size() != m->bones.size())) {
            printf("FAIL %s: the track's nodes do not match the model's\n", f.path.c_str());
            bad++;
        }
        const int cell = 160, n = 8;
        std::vector<uint8_t> strip((size_t)cell * n * cell * 4, 0);
        assets::View v;
        v.yaw = 90;                 // from the side: the legs' swing shows
        v.pitch = 5;
        for (int i = 0; i < n; i++) {
            const assets::Model posed = assets::PoseModel(*m, *c, 0, i / (float)(n - 1));
            std::vector<uint8_t> px;
            assets::RenderModel(*pk, posed, v, cell, cell, 0xff262524, px);
            for (int y = 0; y < cell; y++)
                memcpy(&strip[(((size_t)y) * cell * n + (size_t)i * cell) * 4], &px[(size_t)y * cell * 4], (size_t)cell * 4);
        }
        std::string name = f.path;
        for (char& ch : name)
            if (ch == '/')
                ch = '_';
        WritePpm(out + "/clip_" + name + ".ppm", cell * n, cell, strip);
    }
    printf("%d clips\n", clips);

    // previews: a sheet of 6 x N models (160 px) of the named packages, and their textures
    std::vector<std::string> want;
    for (int i = 3; i < argc; i++)
        want.push_back(argv[i]);
    if (want.empty())
        want = {"pl_crafts/xwing", "level/lv_0/opkg"};
    for (const std::string& p : want) {
        const assets::Package* pk = assets::GetPackage(p);
        if (!pk->error.empty())
            continue;
        const int cell = 160, cols = 6;
        const int n = (int)pk->models.size(), rows = (n + cols - 1) / cols;
        std::vector<uint8_t> sheet((size_t)cell * cols * cell * rows * 4, 0);
        for (int i = 0; i < n; i++) {
            std::vector<uint8_t> px;
            assets::RenderModel(*pk, pk->models[(size_t)i], assets::View(), cell, cell, 0xff262524, px);
            const int ox = (i % cols) * cell, oy = (i / cols) * cell;
            for (int y = 0; y < cell; y++)
                memcpy(&sheet[(((size_t)(oy + y)) * cell * cols + ox) * 4], &px[(size_t)y * cell * 4], (size_t)cell * 4);
            printf("  %-16s %5d tris %3d nodes %zu batches\n", pk->models[(size_t)i].name.c_str(),
                   pk->models[(size_t)i].triangles, pk->models[(size_t)i].nodes, pk->models[(size_t)i].batches.size());
        }
        std::string name = p;
        for (char& c : name)
            if (c == '/')
                c = '_';
        if (n)
            WritePpm(out + "/" + name + "_models.ppm", cell * cols, cell * rows, sheet);
        // textures side by side, 64 px a cell
        const int tc = 64, tcols = 12, tn = (int)pk->textures.size(), trows = (tn + tcols - 1) / tcols;
        if (tn) {
            std::vector<uint8_t> ts((size_t)tc * tcols * tc * trows * 4, 0);
            for (int i = 0; i < tn; i++) {
                const assets::Image& im = pk->textures[(size_t)i];
                if (im.w == 0)
                    continue;
                for (int y = 0; y < tc; y++)
                    for (int x = 0; x < tc; x++) {
                        const uint8_t* s = &im.rgba[(((size_t)(y * im.h / tc)) * im.w + (size_t)(x * im.w / tc)) * 4];
                        uint8_t* d = &ts[(((size_t)((i / tcols) * tc + y)) * tc * tcols + (size_t)((i % tcols) * tc + x)) * 4];
                        const int a = s[3], bg = ((x / 8 + y / 8) & 1) ? 90 : 60;
                        for (int k = 0; k < 3; k++)
                            d[k] = (uint8_t)((s[k] * a + bg * (255 - a)) / 255);
                    }
            }
            WritePpm(out + "/" + name + "_textures.ppm", tc * tcols, tc * trows, ts);
        }
    }
    return bad ? 1 : 0;
}
