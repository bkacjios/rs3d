// RE_EDITOR_SELFTEST: the editor tries its own edits on the level it opens and logs each check (rogue_re.log,
// "selftest:"). Included by editor_ui.cpp, whose undo stack and edits it drives as the menus do.
//   1: transforms (compose / decompose, a turn, a scale), undo / redo, add / delete, save, reload from the mod, export
//      of the whole archive; it then removes the loose file it saved and quits.
//   2: run after 1 with the same -mod: the level now comes out of the mod's DATA.HDR / DATA.DAT alone; is it the one
//      saved? Then it quits.
// Run on a mod of its own (-mod selftest): it saves into it.

namespace selftest {

int s_mode = -1;      // RE_EDITOR_SELFTEST, 0 off
int s_step = 0;
int s_wait = 0;       // frames to wait (a level loading)
int s_fails = 0;
std::vector<uint8_t> s_saved;

void Check(bool ok, const char* what, const char* detail = "")
{
    re_Log("selftest: %s %s%s%s\n", ok ? "PASS" : "FAIL", what, *detail ? ": " : "", detail);
    if (!ok)
        s_fails++;
}

std::string ExpectedPath()
{
    return std::string("mods\\") + Ed()->mod + "\\selftest_expected.bin";
}

std::string DatPath()
{
    char c = (char)(Ed()->docLevel < 10 ? '0' + Ed()->docLevel : 'a' + Ed()->docLevel - 10);
    return std::string("mods\\") + Ed()->mod + "\\data\\level\\lv_" + c + "\\dat";
}

bool ReadFile(const std::string& path, std::vector<uint8_t>& out)
{
    FILE* f = fopen(path.c_str(), "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    out.resize(n > 0 ? (size_t)n : 0);
    bool ok = n <= 0 || fread(out.data(), 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    return ok;
}

bool WriteFile(const std::string& path, const std::vector<uint8_t>& v)
{
    FILE* f = fopen(path.c_str(), "wb");
    if (!f)
        return false;
    bool ok = fwrite(v.data(), 1, v.size(), f) == v.size();
    return fclose(f) == 0 && ok;
}

float MaxDiff(const float a[16], const float b[16])
{
    float d = 0;
    for (int i = 0; i < 16; i++)
        d = std::max(d, fabsf(a[i] - b[i]));
    return d;
}

float Scale(const float m[16])
{
    return std::max(1e-6f, sqrtf(m[0] * m[0] + m[1] * m[1] + m[2] * m[2]));
}

// m' = A * m (A 3x3 acting on the axes, column-major m; the position kept)
void Turn(const float A[9], const float m[16], float out[16])
{
    memcpy(out, m, 16 * sizeof(float));
    for (int col = 0; col < 3; col++)
        for (int row = 0; row < 3; row++)
            out[col * 4 + row] = A[row * 3 + 0] * m[col * 4 + 0] + A[row * 3 + 1] * m[col * 4 + 1] +
                                 A[row * 3 + 2] * m[col * 4 + 2];
}

// The first actor that is not the player's start: what the tests move.
int TestActor()
{
    for (int i = 0; i < Ed()->doc.count[0]; i++)
        if (LevelDat_Type(Rec(0, i)) != 1)
            return i;
    return Ed()->doc.count[0] > 0 ? 0 : -1;
}

void Transforms()
{
    char buf[160];
    int bad = 0, n = Ed()->doc.count[0];
    float worst = 0;
    for (int i = 0; i < n; i++) {   // what a drag that changes nothing writes back: the same matrix
        LevelDatRec* r = Rec(0, i);
        float m[16], m2[16];
        Compose(r, m);
        LevelDatRec copy = *r;
        std::vector<uint8_t> bytes(r->fixed, r->fixed + r->fixedSize);
        copy.fixed = bytes.data();
        Decompose(m, &copy, true, true);
        Compose(&copy, m2);
        const float d = MaxDiff(m, m2) / Scale(m);
        worst = std::max(worst, d);
        if (d > 1e-4f)
            bad++;
    }
    snprintf(buf, sizeof buf, "%d actors, %d off, worst %.2g", n, bad, worst);
    Check(bad == 0, "compose/decompose of every actor gives its matrix back", buf);

    const int i = TestActor();
    if (i < 0)
        return;
    LevelDatRec* r = Rec(0, i);
    std::vector<uint8_t> keep(r->fixed, r->fixed + r->fixedSize);
    float m[16], want[16], got[16];
    Compose(r, m);
    const float a = 30 * kDeg;   // a turn of 30 degrees about the world's up (y)
    const float A[9] = {cosf(a), 0, sinf(a), 0, 1, 0, -sinf(a), 0, cosf(a)};
    Turn(A, m, want);
    Decompose(want, r, true, false);
    Compose(r, got);
    snprintf(buf, sizeof buf, "off by %.2g", MaxDiff(want, got) / Scale(want));
    Check(MaxDiff(want, got) / Scale(want) < 1e-4f, "rotate 30 degrees about y", buf);
    memcpy(r->fixed, keep.data(), keep.size());

    Compose(r, m);
    memcpy(want, m, sizeof want);
    for (int col = 0; col < 3; col++)
        for (int row = 0; row < 3; row++)
            want[col * 4 + row] *= 2;
    Decompose(want, r, false, true);
    Compose(r, got);
    snprintf(buf, sizeof buf, "off by %.2g, scale %.3f -> %.3f", MaxDiff(want, got) / Scale(want),
             *(float*)(keep.data() + 0x28), LevelDat_F32(r, 0x28));
    Check(MaxDiff(want, got) / Scale(want) < 1e-4f, "scale x2", buf);
    memcpy(r->fixed, keep.data(), keep.size());
    ed_ActorChanged(0, i);
}

void UndoRedo()
{
    s_ui.undo.clear();
    s_ui.redo.clear();
    const std::vector<uint8_t> s0 = Snapshot();
    const int i = TestActor();
    if (i < 0)
        return;
    PushUndo();
    LevelDat_SetF32(Rec(0, i), 0x10, LevelDat_F32(Rec(0, i), 0x10) + 5);
    const std::vector<uint8_t> s1 = Snapshot();
    Check(s1 != s0, "a move changes the file");
    Restore(s_ui.undo, s_ui.redo);
    Check(Snapshot() == s0, "undo puts the move back");
    Restore(s_ui.redo, s_ui.undo);
    Check(Snapshot() == s1, "redo does it again");
    Restore(s_ui.undo, s_ui.redo);
    Check(Snapshot() == s0, "undo again");

    char buf[160];
    const int n = Ed()->doc.count[0];
    float p[3];
    Pos(Rec(0, i), p);
    p[0] += 3;
    AddCopy(0, Rec(0, i), p);
    const LevelDatRec* added = Rec(0, Ed()->doc.count[0] - 1);
    const char* name = LevelDat_Name(added);
    const char* srcName = LevelDat_Name(Rec(0, i));
    snprintf(buf, sizeof buf, "%d -> %d actors, \"%s\" from \"%s\"", n, Ed()->doc.count[0], name ? name : "",
             srcName ? srcName : "");
    Check(Ed()->doc.count[0] == n + 1 && added && LevelDat_Type(added) == LevelDat_Type(Rec(0, i)) &&
              (!srcName || (name && strcmp(name, srcName) != 0)),
          "duplicate adds a copy with a name of its own", buf);
    // the copy survives being written and read back
    {
        uint32_t size;
        uint8_t* bytes = LevelDat_Write(&Ed()->doc, &size);
        LevelDat back;
        memset(&back, 0, sizeof back);
        const int ok = LevelDat_Parse(&back, bytes, size);
        Check(ok && back.count[0] == n + 1, "the file with the copy reads back");
        if (ok)
            LevelDat_Free(&back);
        free(bytes);
    }
    Delete(0, Ed()->doc.count[0] - 1);
    Check(Ed()->doc.count[0] == n, "delete takes it out");
    Check(Snapshot() == s0, "add then delete leaves the file as it was");
    Restore(s_ui.undo, s_ui.redo);
    Check(Ed()->doc.count[0] == n + 1, "undo of the delete brings it back");
    Restore(s_ui.undo, s_ui.redo);
    Check(Snapshot() == s0, "undo of the add: the file as it was");
}

extern "C" uint8_t* ed_ReadResource(const char* path, uint32_t* size);   // editor.c

float s_terX, s_terZ, s_terRaised;   // where the terrain test raised the ground, and to what height

void Terrain()
{
    char buf[160];
    Check(ter_Loaded(), "the terrain is read for editing");
    if (!ter_Loaded())
        return;
    char path[32];
    const int lv = Ed()->docLevel;
    snprintf(path, sizeof path, "level/lv_%c/hmp", lv < 10 ? '0' + lv : 'a' + lv - 10);
    uint32_t origSize = 0, size = 0;
    uint8_t* orig = ed_ReadResource(path, &origSize);
    uint8_t* out = ter_Write(&size);
    Check(orig && out && size == origSize && memcmp(orig, out, size) == 0, "unedited terrain writes the file as it was");
    free(orig);
    free(out);

    const int i = TestActor();
    float p[3] = {0, 0, 0};
    if (i >= 0)
        Pos(Rec(0, i), p);
    s_terX = p[0] + 6;
    s_terZ = p[2] + 6;
    const float before = ed_GroundHeight(s_terX, s_terZ);
    PushUndo();
    TerBrush b = {};
    b.mode = TER_RAISE;
    b.x = s_terX;
    b.z = s_terZ;
    b.radius = 3;
    b.strength = 2;
    for (int k = 0; k < 10; k++)
        ter_Brush(&b, 0.05f);
    s_terSnapStale = true;
    const float after = ed_GroundHeight(s_terX, s_terZ);
    snprintf(buf, sizeof buf, "y %.3f -> %.3f (up is -y)", before, after);
    Check(after < before - 0.3f, "raise lifts the ground (World_GetHeight sees it)", buf);
    Check(ter_AnyEdited() && ter_Changed(), "the terrain is marked edited");
    Restore(s_ui.undo, s_ui.redo);
    snprintf(buf, sizeof buf, "y %.3f", ed_GroundHeight(s_terX, s_terZ));
    Check(fabsf(ed_GroundHeight(s_terX, s_terZ) - before) < 1e-4f, "undo puts the ground back", buf);
    Check(!ter_AnyEdited(), "after the undo no cell differs from the file");
    Restore(s_ui.redo, s_ui.undo);
    s_terRaised = ed_GroundHeight(s_terX, s_terZ);
    Check(fabsf(s_terRaised - after) < 1e-4f, "redo raises it again");

    // long strokes leave records behind; the map must clear them out, not fill up
    {
        PushUndo();
        TerBrush w = b;
        w.radius = 6;
        bool all = true;
        for (int k = 0; k < 300; k++) {
            w.x = p[0] - 40 + (k % 20) * 4;
            w.z = p[2] - 40 + (k / 20) * 4;
            w.lower = k & 1;
            all &= ter_Brush(&w, 0.05f) != 0;
        }
        snprintf(buf, sizeof buf, "%d of %d records in use after", ter_RecordsUsed(), ter_RecordsMax());
        Check(all, "300 brush passes never run out of records", buf);
        Restore(s_ui.undo, s_ui.redo);
        s_terSnapStale = true;
        Check(fabsf(ed_GroundHeight(s_terX, s_terZ) - s_terRaised) < 1e-4f, "and undo puts it all back");
    }
}

void SaveIt()
{
    const int i = TestActor();
    if (i >= 0) {   // a change to see after the reload
        PushUndo();
        LevelDat_SetF32(Rec(0, i), 0x10, LevelDat_F32(Rec(0, i), 0x10) + 1.5f);
        ed_ActorChanged(0, i);
    }
    s_saved = Snapshot();
    Check(ed_Save() == 1, "save");
    std::vector<uint8_t> file;
    Check(ReadFile(DatPath(), file) && file == s_saved, "the saved file is the level as edited", DatPath().c_str());
    Check(!Ed()->dirty, "saved: no longer marked changed");
}

void Step()
{
    if (s_wait > 0) {
        s_wait--;
        return;
    }
    if (Ed()->docLevel < 0 || !editor_Editing())
        return;
    if (s_mode == 2) {
        std::vector<uint8_t> want;
        Check(ReadFile(ExpectedPath(), want), "stage 2: what stage 1 saved", ExpectedPath().c_str());
        std::vector<uint8_t> loose;
        Check(!ReadFile(DatPath(), loose), "no loose file: the level can only come from the mod's archive");
        Check(Snapshot() == want, "the level read from the exported DATA.HDR / DATA.DAT is the one saved");
        {
            float x = 0, z = 0, y = 0;
            FILE* f = fopen((ExpectedPath() + ".terrain").c_str(), "r");
            const bool have = f && fscanf(f, "%f %f %f", &x, &z, &y) == 3;
            if (f)
                fclose(f);
            char buf[96];
            snprintf(buf, sizeof buf, "y %.3f, saved %.3f", ed_GroundHeight(x, z), y);
            Check(have && fabsf(ed_GroundHeight(x, z) - y) < 1e-3f, "the terrain from the archive is the one edited", buf);
        }
        re_Log("selftest: done, %d failed\n", s_fails);
        s_mode = 0;
        ed_RequestQuit();
        return;
    }
    switch (s_step++) {
    case 0:
        re_Log("selftest: level %d (%s), mod %s\n", Ed()->docLevel, ed_LevelName(Ed()->docLevel), Ed()->mod);
        Transforms();
        UndoRedo();
        Terrain();
        SaveIt();
        ed_RequestLevel(Ed()->docLevel);   // read back from the mod
        s_wait = 30;
        break;
    case 1: {
        Check(Snapshot() == s_saved, "reloaded level is the one saved (from the mod's loose file)");
        {
            char buf[96];
            snprintf(buf, sizeof buf, "y %.3f, saved %.3f", ed_GroundHeight(s_terX, s_terZ), s_terRaised);
            Check(fabsf(ed_GroundHeight(s_terX, s_terZ) - s_terRaised) < 1e-4f,
                  "reloaded terrain is the one edited (kept over the reload)", buf);
        }
        Check(ed_ExportArchive() == 1, "export DATA.HDR / DATA.DAT");
        std::vector<uint8_t> hdr, dat;
        const std::string dir = std::string("mods\\") + Ed()->mod;
        char buf[96];
        const bool have = ReadFile(dir + "\\DATA.HDR", hdr) && ReadFile(dir + "\\DATA.DAT", dat);
        snprintf(buf, sizeof buf, "HDR %u bytes, DAT %u bytes", (unsigned)hdr.size(), (unsigned)dat.size());
        Check(have && !hdr.empty() && !dat.empty(), "the archive's files are there", buf);
        Check(WriteFile(ExpectedPath(), s_saved), "keep what was saved for stage 2");
        {
            FILE* f = fopen((ExpectedPath() + ".terrain").c_str(), "w");
            if (f) {
                fprintf(f, "%.6f %.6f %.6f\n", s_terX, s_terZ, s_terRaised);
                fclose(f);
            }
        }
        Check(remove(DatPath().c_str()) == 0, "remove the loose file (stage 2 reads the archive alone)");
        remove((DatPath().substr(0, DatPath().size() - 3) + "hmp").c_str());
        re_Log("selftest: stage 1 done, %d failed; next: RE_EDITOR_SELFTEST=2 with the same -mod\n", s_fails);
        s_mode = 0;
        ed_RequestQuit();
        break;
    }
    }
}

// 3: the asset panels, one after another, each held for a while to be looked at (logged as "selftest: showing ..."):
// a model, a texture, a sound playing, picture frames, an actor's Model field with its preview, the model picker. Quits.
void ShowAssets()
{
    struct Show { const char* path; const char* name; const char* what; };
    static const Show shows[] = {
        {"pl_crafts/xwing", "xwing", "model"},
        {"imp_stuff/atat", "atat", "model with nodes"},
        {"imp_stuff", "atat_walk", "animation clip"},
        {"imp_stuff/atat", "atat", "model playing its clip"},
        {"pl_crafts/xwing", "*TEX", "texture"},
        {"sound/samples", "*SND", "sound"},
        {"", "*PIC", "pictures"},
        {"", "*TXT", "text"},
        {"actor", "", "actor"},
        {"ping", "", "ping"},
        {"picker", "", "picker"},
        {"anim", "open", "animation window"},
        {"anim", "key", "a key selected"},
        {"anim", "edit", "the key turned"},
        {"anim", "add", "a key added"},
        {"anim", "undo", "undone"},
        {"anim", "save", "saved into the mod"},
        {"anim", "clean", "the game's clip again"},
        {"media", "jpeg", "backdrops"},
        {"media", "speech", "speech"},
        {"media", "song", "a song playing"},
        {"media", "songstop", "the song still playing, stopped"},
    };
    if (s_step >= (int)(sizeof shows / sizeof shows[0])) {
        re_Log("selftest: done, %d failed\n", s_fails);
        s_mode = 0;
        ed_RequestQuit();
        return;
    }
    const Show& sh = shows[s_step++];
    bool ok = true;
    if (!strcmp(sh.path, "actor")) {
        // the first actor whose model the level names (its Model field is not chosen by its type)
        ok = false;
        for (int i = 0; i < Ed()->doc.count[0] && !ok; i++) {
            LevelDatRec* r = Rec(0, i);
            char m[64];
            const char* named = r ? LevelDat_String(r, 0x5c) : nullptr;
            if (named && named[0] && ed_ActorModel(0, i, m, sizeof m)) {
                Select(0, i);
                ok = true;
            }
        }
    } else if (!strcmp(sh.path, "ping")) {     // the selected actor's model, as a click on its Model field
        char m[64] = "";
        ok = Ed()->selIndex >= 0 && ed_ActorModel(Ed()->selKind, Ed()->selIndex, m, sizeof m) &&
             asset_ui::TestShow("ping", m);
    } else if (!strcmp(sh.path, "anim"))
        ok = asset_ui::TestAnim(sh.name);
    else if (!strcmp(sh.path, "media"))
        ok = asset_ui::TestAudio(sh.name);
    else
        ok = asset_ui::TestShow(sh.path, sh.name);
    Check(ok, "show an asset", sh.what);
    re_Log("selftest: showing %s\n", sh.what);
    s_wait = 600;
}

void Frame()
{
    if (s_mode == 3) {
        if (s_wait > 0)
            s_wait--;
        else
            ShowAssets();
        return;
    }
    if (s_mode < 0) {
        const char* env = getenv("RE_EDITOR_SELFTEST");
        s_mode = env ? atoi(env) : 0;
        s_wait = s_mode == 3 ? 180 : 10;
    }
    if (s_mode > 0)
        Step();
}

} // namespace selftest
