// Twisted (TWP-074): a part, saved to a bank and loaded again, on the firmware's own code (CraftyLibrary.cpp, the
// CRAFTY voice's presets, CraftyBanks.cpp, CraftyTables.cpp) with a stand-in patch and SD card.
//   part_test <scratch folder>
#define main bank_test_main
#include "bank_test.cpp"
#undef main

#include "CraftyLibrary.h"
#include "CraftyPatchModel.h"
#include "CraftySynthVoice.h"
#include "CraftyUser.h"
#include "CraftyDc.h"
#include "KeepStreaming.h"
#include "PolySynth/Patch.h"
#include "fake_patch.h"

extern "C" {
#include "cr_inst.h"
}

#include <map>
#include <random>

using namespace crafty_library;
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}


// what the engine plays for a part, set value by value as the voice does (CraftySynthVoice apply): a chord with every
// controller moving, so that all eight modulation sources are at work
static std::vector<float> played(const FakePatch& p)
{
    static cr_inst_t in;
    std::memset(static_cast<void*>(&in), 0, sizeof in);
    cr_inst_init(&in);
    int preset;
    float knobs[CR_NP];
    readPart(p, preset, knobs);
    cr_patch_t e;
    effectivePatch(p, e);
    cr_inst_load(&in, static_cast<uint32_t>(preset));
    for (int id = 0; id < CR_NP; id++)
        cr_inst_param(&in, static_cast<uint32_t>(id), e.p[id]);
    std::vector<float> out;
    float lr[256];
    for (int b = 0; b < 48; b++)
    {
        const uint8_t at[2] = { 0xD0, static_cast<uint8_t>(20 + b * 2) }, mw[3] = { 0xB0, 1, static_cast<uint8_t>(127 - b) },
                      ex[3] = { 0xB0, 11, static_cast<uint8_t>(40 + b) };
        cr_inst_midi(&in, at, 2);
        cr_inst_midi(&in, mw, 3);
        cr_inst_midi(&in, ex, 3);
        if (b == 0 || b == 12)
            cr_inst_note(&in, b ? 55 : 43, b ? 60 : 110);
        if (b == 36)
            cr_inst_note(&in, 43, 0), cr_inst_note(&in, 55, 0);
        while (cr_inst_tables_pending(&in))
            cr_inst_tables(&in);
        cr_inst_render(&in, lr, 128);
        out.insert(out.end(), lr, lr + 256);
    }
    return out;
}

// TWP-077: long work lets streamed samples be refilled, and gives the same result
static int refills = 0;
void twKeepStreaming() { refills++; }
static void streaming()
{
    cr_patch_t p;
    polysynth::craftyPresetPatch(3, &p);
    refills = 0;
    float dc = 0.0f;
    EXPECT(polysynth::craftyMeasureDc(&p, dc) && refills >= 40, "Mutate's check: %d refills", refills);
    static cr_inst_t in;
    std::memset(static_cast<void*>(&in), 0, sizeof in);
    cr_inst_init(&in);
    const float plain = polysynth::crafty_dc::measure(&in, nullptr, p);
    EXPECT(plain == dc, "another result: %g, %g", static_cast<double>(plain), static_cast<double>(dc));
}

// TG-112, 113: the wave on the screen is the oscillator's: between two of the table's five, at the position that plays
static void waveView()
{
    int8_t points[64];
    uint8_t place = 0, waves = 0;
    for (int bank = 0; bank < static_cast<int>(CR_NBANK); bank++)
        for (int table = 0; table < 2; table++)
            for (int pos : { 0, 31, 32, 64, 100, 127 })
            {
                FakePatch p;
                p.v[0] = 1;
                cr_patch_t preset, now;
                polysynth::craftyPresetPatch(1, &preset);
                const int bankId = table ? CR_W2BANK : CR_W1BANK, posId = table ? CR_W2POS : CR_W1POS;
                p.v[posId + 1] = static_cast<float>(pos - preset.p[posId]);
                for (int v = -127; v <= 127; v++) // the knob that gives this bank
                {
                    p.v[bankId + 1] = static_cast<float>(v);
                    effectivePatch(p, now);
                    if (static_cast<int>(cr_bank_of(now.p[bankId], table)) == bank)
                        break;
                }
                if (static_cast<int>(cr_bank_of(now.p[bankId], table)) != bank)
                    continue; // noise is on Wave 2 only
                EXPECT(twistedCraftyWave(p, table, points, 64, place, waves), "bank %d: no wave", bank);
                EXPECT(place == now.p[posId] && waves == (bank == static_cast<int>(CR_BANK_NOISE) ? 1 : 5), "bank %d: place %d of %d, %d waves", bank, place, now.p[posId], waves);
                const auto* w = cr_wt_factory(static_cast<uint32_t>(bank));
                const float at = waves == 1 ? 0.0f : static_cast<float>(place) * 4.0f / 127.0f;
                const int k = std::min(3, static_cast<int>(at));
                int peak = 1, worst = 0, high = 0;
                const auto sample = [&](int i) { return static_cast<float>(w[k][i]) + (static_cast<float>(w[k + 1][i]) - static_cast<float>(w[k][i])) * (at - static_cast<float>(k)); };
                for (int i = 0; i < static_cast<int>(CR_WT_N); i++)
                    peak = std::max(peak, static_cast<int>(std::abs(sample(i))));
                for (int i = 0; i < 64; i++)
                {
                    worst = std::max(worst, std::abs(points[i] - static_cast<int>(std::lround(sample(i * static_cast<int>(CR_WT_N) / 64) * 127.0f / static_cast<float>(peak)))));
                    high = std::max(high, std::abs(static_cast<int>(points[i])));
                }
                EXPECT(worst <= 1 && high > 20, "bank %d table %d pos %d: %d off, highest %d", bank, table, pos, worst, high);
            }
    FakePatch p;
    p.v[0] = 1;
    EXPECT(twistedCraftyTableOfParam(p, CR_W1POS + 1) == 0 && twistedCraftyTableOfParam(p, CR_W2POS + 1) == 1 && twistedCraftyTableOfParam(p, CR_NP + 2) == 1 && twistedCraftyTableOfParam(p, CR_CUT + 1) == -1, "which table");
}

// TWP-075: modulation slots aimed at their own source
static void selfTargets(FileSystem& fs, const std::string& scratch)
{
    const char* path = "/Crafty/Banks/User/My Presets.crbank";
    fs.remove(path);
    const auto withRoute = [](int slot, int src, int dst)
    {
        FakePatch p;
        p.v[0] = static_cast<float>(slot);
        cr_patch_t preset;
        polysynth::craftyPresetPatch(slot, &preset);
        for (int id = 0; id < CR_NP; id++)
            p.v[id + 1] = 0.0f;
        p.v[CR_DST0 + src + 1] = static_cast<float>(dst + 1);                       // the choice, as the screen sets it
        p.v[CR_DEP0 + src + 1] = static_cast<float>(120 - preset.p[CR_DEP0 + src]); // well away from no depth
        return p;
    };
    // save, write, check, read, load into another part; the part saved must not change
    int saved = 0;
    const auto roundTrip = [&](const FakePatch& p, const char* what, int src, int dst) -> FakePatch
    {
        const std::map<int, float> before = p.v;
        Entry e, back;
        TableRefs refs, backRefs;
        Fit f;
        makeEntry(&fs, p, "SELF", e, refs, f);
        EXPECT(p.v == before, "%s %d -> %d: the part changed", what, src, dst);
        EXPECT(f.exact(), "%s %d -> %d: a warning", what, src, dst);
        const Status s = append(&fs, path, "My Presets", e, 77, &refs);
        EXPECT(s == Status::kOk, "%s %d -> %d: %s", what, src, dst, statusText(s));
        Header h{};
        EXPECT(check(&fs, path, &h) == Status::kOk && readEntry(&fs, path, h.count - 1, back, &backRefs) == Status::kOk, "%s: reads", what);
        FakePatch q;
        float knobs[CR_NP];
        int tables[2];
        const Fit g = fitEntry(&fs, back, backRefs, knobs, tables);
        EXPECT(g.exact(), "%s %d -> %d: a warning on loading", what, src, dst);
        applyToPart(q, g.base, knobs, tables);
        if (++saved % 200 == 0) // a small bank again
            fs.remove(path);
        return q;
    };
    int self = 0, valid = 0, heard = 0;
    for (int slot = 0; slot < static_cast<int>(CR_NFACTORY); slot++)
        for (int src = 0; src < static_cast<int>(CR_NSRC); src++)
            for (int dst = 0; dst < static_cast<int>(CR_ND); dst++)
            {
                const bool ok = cr_dest_ok(src, dst);
                if (ok && slot != 1) // every valid routing once; every self-aimed one on every preset
                    continue;
                const FakePatch p = withRoute(slot, src, dst);
                const FakePatch q = roundTrip(p, ok ? "valid" : "self", src, dst);
                cr_patch_t a, b;
                effectivePatch(p, a);
                effectivePatch(q, b);
                EXPECT(b.p[CR_DST0 + src] == (ok ? dst : static_cast<int>(CR_D_NONE)), "%d -> %d came back as %d", src, dst, b.p[CR_DST0 + src]);
                b.p[CR_DST0 + src] = a.p[CR_DST0 + src];
                EXPECT(sameSound(a, b), "%d -> %d: another value changed", src, dst);
                if (ok)
                {
                    valid++;
                    // the control: the comparison hears every source, on destinations any preset plays
                    if (dst == CR_D_PITCH || dst == CR_D_VOL || dst == CR_D_CUT)
                    {
                        const bool h = played(p) != played(withRoute(slot, src, CR_D_NONE));
                        EXPECT(h, "the listening control: source %d -> %d is not heard", src, dst);
                        heard += h;
                    }
                }
                else
                {
                    self++;
                    EXPECT(played(p) == played(q), "slot %d, %d -> %d: it sounds different", slot, src, dst);
                }
            }
    // all eight at once
    const int own[CR_NSRC] = { CR_D_L1RATE, CR_D_L2DEP, CR_D_MA, CR_D_NOTEDEP, CR_D_VELODEP, CR_D_MODWDEP, CR_D_EXPRDEP, CR_D_AFTTDEP };
    for (int slot = 0; slot < static_cast<int>(CR_NFACTORY); slot++)
    {
        FakePatch p = withRoute(slot, 0, own[0]);
        for (int k = 0; k < static_cast<int>(CR_NSRC); k++)
            p.v[CR_DST0 + k + 1] = static_cast<float>(own[k] + 1);
        EXPECT(played(p) == played(roundTrip(p, "all eight", 0, 0)), "slot %d, all eight: it sounds different", slot);
    }
    EXPECT(self == 20 * static_cast<int>(CR_NFACTORY), "self-aimed routings %d", self);
    // a bank that really holds one, or any other fault, is still refused, and not written over
    Entry e = anEntry("RAW", 0, 10);
    fs.remove(path);
    EXPECT(append(&fs, path, "x", e, 5) == Status::kOk, "a good bank");
    const std::vector<uint8_t> good = slurp(scratch + path);
    for (int src = 0; src < static_cast<int>(CR_NSRC); src++)
    {
        Entry raw = e;
        raw.patch.p[CR_DST0 + src] = static_cast<uint8_t>(own[src]);
        EXPECT(append(&fs, path, "x", raw, 5) == Status::kBadEntry && slurp(scratch + path) == good, "a raw entry was taken");
        std::vector<uint8_t> v = good;
        v[kHeaderBytes + 12 + CR_DST0 + src] = static_cast<uint8_t>(own[src]);
        spit(scratch + "/bad.crbank", v);
        EXPECT(check(&fs, "/bad.crbank", nullptr) == Status::kBadCrc, "damaged: the CRC");
        restamp(v);
        spit(scratch + "/bad.crbank", v);
        EXPECT(check(&fs, "/bad.crbank", nullptr) == Status::kBadEntry, "written wrongly: the entry");
    }
    std::printf("self-aimed slots: %d routings and all eight at once saved, reloaded, sound bit-identical; "
                "%d valid routings unchanged; control: %d of 24 working routings heard when removed\n", self, valid, heard);
}


// morphing between two parts on presets of their own (TG-109): the ends are the two parts, nothing continuous jumps anywhere
static int morphTest(std::mt19937& rng)
{
    int bad = 0;
    for (int round = 0; round < 400; round++)
    {
        FakePatch a, b;
        for (FakePatch* p : { &a, &b })
        {
            p->v[0] = static_cast<float>(rng() % 160);
            for (int id = 0; id < CR_NP; id++)
            {
                const int n = polysynth::crafty_model::choiceCount(id);
                p->v[id + 1] = rng() % 3 ? 0.0f : static_cast<float>(n > 0 ? static_cast<int>(rng() % (n + 1)) : static_cast<int>(rng() % 255) - 127);
            }
            p->v[CR_NP + 1] = static_cast<float>(rng() % 3);
            p->v[CR_NP + 2] = 0.0f;
        }
        PartValues va, vb, v;
        readValues(a, va);
        readValues(b, vb);
        cr_patch_t ea, eb, was, e;
        effectivePatch(a, ea);
        effectivePatch(b, eb);
        FakePatch m = a;
        was = ea;
        for (int t = 0; t <= 100; t++)
        {
            morph(m, va.v, vb.v, static_cast<float>(t) / 100.0f);
            effectivePatch(m, e);
            readValues(m, v);
            bad += (t == 0 && std::memcmp(&v, &va, sizeof v) != 0) || (t == 100 && std::memcmp(&v, &vb, sizeof v) != 0);
            for (int id = 0; id < CR_NP; id++)
            {
                if (polysynth::crafty_model::choiceCount(id) > 0)
                    bad += e.p[id] != (t < 50 ? ea : eb).p[id];
                else
                    bad += std::abs(e.p[id] - was.p[id]) > 4; // at most 127 in 50 clicks, and rounding
            }
            if (t == 50)
            {
                for (int k = 0; k < 8; k++)
                    bad += ea.p[CR_DST0 + k] != eb.p[CR_DST0 + k] && e.p[CR_DEP0 + k] != 64;
                bad += ea.p[CR_OMMODE] != eb.p[CR_OMMODE] && e.p[CR_OMAMT] != 0;
            }
            was = e;
        }
    }
    printf("morph between presets: %d wrong\n", bad);
    return bad;
}

int main(int argc, char** argv)
{
    const std::string scratch = argv[1];
    wipe(scratch);
    MockFs fs(scratch);
    makeFolders(&fs);
    makeWav(scratch, "Basses/Growl.wav", 300000, 1);
    makeWav(scratch, "Pads/Air.wav", 5000, 2);
    boot(fs);
    const int file[3] = { 0, twisted_tables::idOf("Basses/Growl.wav"), twisted_tables::idOf("Pads/Air.wav") };
    std::mt19937 r(7);
    int parts = 0;
    // every factory preset, with each pairing of no file, file 1 and file 2; values moved at random
    for (int slot = 0; slot < static_cast<int>(CR_NFACTORY); slot++)
        for (int pair = 0; pair < 9; pair++)
        {
            FakePatch p, q;
            p.v[0] = static_cast<float>(slot);
            for (int id = 0; id < CR_NP; id++)
            {
                const int n = polysynth::crafty_model::choiceCount(id);
                p.v[id + 1] = r() % 3 ? 0.0f : static_cast<float>(n ? static_cast<int>(r() % (n + 1)) : static_cast<int>(r() % 255) - 127);
            }
            p.v[CR_NP + 1] = static_cast<float>(file[pair % 3]);
            p.v[CR_NP + 2] = static_cast<float>(file[pair / 3]);
            Entry e, back;
            TableRefs refs, backRefs;
            Fit f;
            makeEntry(&fs, p, "PART", e, refs, f);
            EXPECT(f.exact(), "slot %d pair %d: Save As says it is not exact", slot, pair);
            const char* path = "/Crafty/Banks/User/part.crbank";
            EXPECT(writeOne(&fs, path, "PART", e, &refs) == Status::kOk && readEntry(&fs, path, 0, back, &backRefs) == Status::kOk, "write, read");
            Header h;
            EXPECT(check(&fs, path, &h) == Status::kOk && h.version == (pair ? 2 : 1), "version %d for pair %d", h.version, pair);
            float knobs[CR_NP];
            int tables[2];
            q.v[CR_NP + 1] = 5; // the part had another file before
            const Fit g = fitEntry(&fs, back, backRefs, knobs, tables);
            EXPECT(g.exact(), "slot %d pair %d: the load says it is not exact", slot, pair);
            applyToPart(q, g.base, knobs, tables);
            cr_patch_t a, b;
            effectivePatch(p, a);
            effectivePatch(q, b);
            for (uint32_t k = 0; k < CR_NSRC; k++) // aimed at its own source: no target (TWP-075, below)
                if (!cr_dest_ok(k, a.p[CR_DST0 + k]))
                    a.p[CR_DST0 + k] = CR_D_NONE;
            int ta[2], tb[2];
            tableFiles(p, ta);
            tableFiles(q, tb);
            EXPECT(sameSound(a, b) && ta[0] == tb[0] && ta[1] == tb[1], "slot %d pair %d: another sound came back", slot, pair);
            parts++;
        }
    selfTargets(fs, scratch);
    waveView();
    streaming();
    // what a part cannot hold is still said, and named
    cr_patch_t w;
    polysynth::craftyPresetPatch(0, &w);
    float knobs[CR_NP];
    int stepped = 0;
    while (polysynth::crafty_model::choiceCount(stepped) != 12)
        stepped++;
    w.p[stepped] = w.p[stepped] == 1 ? 2 : 1;
    Fit f = fitOn(0, w, knobs);
    EXPECT(f.missed == 1 && f.missedId == stepped && !f.exact(), "a value between its choices: missed %d, id %d", f.missed, f.missedId);
    polysynth::craftyPresetPatch(0, &w);
    w.steps = w.steps == 3 ? 4 : 3;
    f = fitOn(0, w, knobs);
    EXPECT(f.patternDiffers && !f.exact(), "another arp pattern");
    EXPECT(morphTest(r) == 0, "morphing between two parts");
    // a file gone from the card is said on saving, and is not written
    FakePatch p;
    p.v[0] = 1;
    p.v[CR_NP + 1] = static_cast<float>(file[1]);
    fs.remove("/Crafty/Wavetables/Basses/Growl.wav");
    Entry e;
    TableRefs refs;
    makeEntry(&fs, p, "GONE", e, refs, f);
    EXPECT(f.tables[0] == TableFit::kMissing && !f.exact() && f.valuesExact() && !refs.any(), "a missing file on Save As");
    std::printf("%d parts saved and loaded\n%s\n", parts, g_fail ? "part_test: FAILED" : "part_test: PASSED");
    return g_fail != 0;
}
