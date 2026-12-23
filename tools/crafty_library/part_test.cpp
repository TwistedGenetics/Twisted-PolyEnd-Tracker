// Twisted (TWP-074): a part, saved to a bank and loaded again, on the firmware's own code (CraftyLibrary.cpp, the
// CRAFTY voice's presets, CraftyBanks.cpp, CraftyTables.cpp) with a stand-in patch and SD card.
//   part_test <scratch folder>
#define main bank_test_main
#include "bank_test.cpp"
#undef main

#include "CraftyLibrary.h"
#include "CraftyPatchModel.h"
#include "CraftySynthVoice.h"
#include "PolySynth/Patch.h"

#include <map>
#include <random>

using namespace crafty_library;
void disableAudioInterrupt() {}
void enableAudioInterrupt() {}

struct FakePatch : polysynth::Patch
{
    using S = ParamChangeSource;
    using O = optional_paramvalue_t;
    Metadata m;
    std::map<int, float> v;
    const Metadata& getMetadata() const override { return m; }
    O getParamValue(int id) const override
    {
        auto i = v.find(id);
        if (i == v.end())
            return {};
        return i->second;
    }
    O getParamFinalValue(int id) const override { return getParamValue(id); }
    void setParamValue(int id, O x, S) override
    {
        if (x)
            v[id] = *x;
        else
            v.erase(id);
    }
    tiny_optional<float> getParamValueEditMapped(int) const override { return {}; }
    void setParamValueEditMapped(int, tiny_optional<float>, S) override {}
    void subscribeParamUpdates(std::weak_ptr<ParamChangeListener>) override {}
    void unsubscribeParamUpdates(const ParamChangeListener&) override {}
    void startBatchUpdate() override {}
    void finishBatchUpdate() override {}
    O getMacroValue(int) const override { return {}; }
    void setMacroValue(int, O, tiny_optional<int>) override {}
    void setMacroModifier(int, int, tiny_optional<int>) override {}
    void setMacroModifierAmount(int, int, float) override {}
    tiny_optional<float> getMacroModifierAmount(int, int) override { return {}; }
    void clearMacroModifiers() override {}
    void changeMacroModifierAmount(int, int, paramvalue_t) override {}
    void setMacroBipolar(int, bool) override {}
    void setMacroDisplayName(int, std::string) override {}
    const polysynth::Sample* getSample(int) const override { return nullptr; }
    polysynth::LoadStatus loadSample(int, const std::string&) override { return {}; }
    const Sequencer& getSequencer() const override { abort(); }
    void setSequence(const Sequencer::Sequence&, int) override {}
    void setSequencerConfig(const Sequencer::Config&) override {}
};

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
            // a modulation slot aimed at its own source: the engine plays it as no target, and a bank refuses it, in
            // 9254890 too (TWP-075, not part of this change): kept out here
            cr_patch_t w;
            effectivePatch(p, w);
            for (int k = 0; k < static_cast<int>(CR_NSRC); k++)
                if (!cr_dest_ok(k, w.p[CR_DST0 + k]))
                    p.v[CR_DST0 + k + 1] = 0.0f;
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
            int ta[2], tb[2];
            tableFiles(p, ta);
            tableFiles(q, tb);
            EXPECT(sameSound(a, b) && ta[0] == tb[0] && ta[1] == tb[1], "slot %d pair %d: another sound came back", slot, pair);
            parts++;
        }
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
