// Twisted (TWP-F03): host tests of CRAFTY Mutate (core/synth/engines/CraftyMutate.h) on every factory and library
// preset. Not part of the firmware.
//   mutate_test <library patches.bin> <out mutated.bin> [<out dc sweep.bin> [<out guarded sweep.bin>]]
// Checks, for each preset as a part would hold it (PRESET + knobs): 0 % changes nothing; locked groups never
// change; the gain (VOLUME, AMP EG) never changes; a result is always held exactly by PRESET + knobs; every result
// is a valid patch (cr_patch_check changes nothing); CRAFTY's rules hold (chords, destinations, ranges); revert is
// bit-exact; undo and keep behave; the same seed gives the same result; any amount above 0 changes something.
// Writes mutated patches (25, 50 and 100 %) for the audio checks (mutate_audio.py). Exit 1 on a failure.
// The guarded sweep (review of f6e931a): the same sweep through the page's DC check (Session::mutateGuarded with
// CraftyDc.h's measure, as the firmware runs it); mutate_dc.py --guarded checks every result it took, measuring again
// its own way. Next to it, <guarded sweep.bin>.dc: the check's own DC of each patch (float32).
#include "CraftyMutate.h"
#include "CraftyDc.h"

extern "C" {
#include "cr_inst.h"
}

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace polysynth::crafty_model;
namespace M = polysynth::crafty_mutate;
using namespace twisted::mutate;

static int failures = 0;
#define CHECK(c, ...)                                                                                                  \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(c))                                                                                                      \
        {                                                                                                              \
            if (failures++ < 20)                                                                                       \
            {                                                                                                          \
                printf("FAIL: " __VA_ARGS__);                                                                          \
                printf("\n");                                                                                          \
            }                                                                                                          \
        }                                                                                                              \
    } while (0)

static std::vector<cr_patch_t> load(const char* path)
{
    std::vector<cr_patch_t> v;
    FILE* f = fopen(path, "rb");
    cr_patch_t p;
    while (f && fread(&p, sizeof p, 1, f) == 1)
        v.push_back(p);
    if (f)
        fclose(f);
    return v;
}

int main(int argc, char** argv)
{
    if (argc < 3)
        return 2;
    // the parts: each factory preset as itself (knobs 0), each library preset as INIT + knobs
    struct Part
    {
        cr_patch_t preset;
        float knob[CR_NP];
    };
    std::vector<Part> parts;
    for (uint32_t s = 0; s < CR_NFACTORY; s++)
    {
        Part p{};
        (void)cr_preset_get(nullptr, s, &p.preset);
        parts.push_back(p);
    }
    cr_patch_t init;
    (void)cr_preset_get(nullptr, 0, &init);
    for (const auto& lib : load(argv[1]))
    {
        Part p{};
        p.preset = init;
        CHECK(knobsFor(init, lib, p.knob) == 0, "library preset not reachable");
        parts.push_back(p);
    }
    printf("parts: %zu (64 factory, %zu library)\n", parts.size(), parts.size() - 64);

    const ParamDef* d = M::defs();
    const int amounts[] = { 0, 1, 5, 15, 25, 35, 50, 60, 85, 100 };
    const uint32_t groupSets[] = { kDefaultGroups, kAllGroups, kOscillators, kFilter | kFilterEnv, kMatrix | kLfoMod,
                                   kAmpEnv, kDrive | kEffects };
    double changedSum[10] = {};
    int changedN[10] = {};
    FILE* out = fopen(argv[2], "wb");
    for (size_t pi = 0; pi < parts.size(); pi++)
    {
        const Part& part = parts[pi];
        cr_patch_t eff;
        effectivePatch(part.preset, part.knob, eff);
        for (int ai = 0; ai < 10; ai++)
        {
            for (uint32_t g : groupSets)
            {
                for (uint32_t seed = 1; seed <= 3; seed++)
                {
                    const int a = amounts[ai];
                    uint8_t res[CR_NP];
                    const uint32_t sd = seed * 2654435761u + static_cast<uint32_t>(pi) * 40503u + static_cast<uint32_t>(a);
                    const int changed = mutate(d, CR_NP, eff.p, res, g, a, sd, M::constrain);
                    if (g == kDefaultGroups && seed == 1)
                    {
                        changedSum[ai] += changed;
                        changedN[ai]++;
                    }
                    if (a == 0)
                        CHECK(changed == 0 && !memcmp(res, eff.p, CR_NP), "0 %% changed preset %zu", pi);
                    // same seed, same result
                    uint8_t again[CR_NP];
                    mutate(d, CR_NP, eff.p, again, g, a, sd, M::constrain);
                    CHECK(!memcmp(res, again, CR_NP), "not deterministic");
                    for (int id = 0; id < CR_NP; id++)
                    {
                        const bool open = (d[id].group & g) && !(d[id].group & kNever);
                        if (!open)
                            CHECK(res[id] == eff.p[id], "locked value %s changed (preset %zu, %d %%)", CR_P[id].name, pi, a);
                        float k;
                        CHECK(knobFor(id, part.preset.p[id], res[id], k), "%s=%d not reachable", CR_P[id].name, res[id]);
                    }
                    CHECK(res[CR_VOL] == eff.p[CR_VOL] && res[CR_AEGAMT] == eff.p[CR_AEGAMT], "gain changed");
                    // CRAFTY's rules
                    if (eff.p[CR_SPREAD] >= 64)
                        CHECK(res[CR_SPREAD] == eff.p[CR_SPREAD], "chord changed");
                    else
                        CHECK(res[CR_SPREAD] < 64, "unison became a chord");
                    for (int s = 0; s < CR_NSRC; s++)
                        CHECK(cr_dest_ok(static_cast<uint32_t>(s), res[CR_DST0 + s]), "bad destination");
                    CHECK(res[CR_DFB] <= (eff.p[CR_DFB] > 90 ? eff.p[CR_DFB] : 90), "delay feedback past 90");
                    CHECK(res[CR_VDECAY] <= (eff.p[CR_VDECAY] > 110 ? eff.p[CR_VDECAY] : 110), "reverb decay past 110");
                    CHECK(res[CR_AR] <= (eff.p[CR_AR] > 104 ? eff.p[CR_AR] : 104), "release past 104");
                    CHECK(res[CR_RES] <= (eff.p[CR_RES] > 100 ? eff.p[CR_RES] : 100), "resonance past 100");
                    cr_patch_t chk = eff;
                    memcpy(chk.p, res, CR_NP);
                    cr_patch_t before = chk;
                    CHECK(cr_patch_check(&chk) == 0 && !memcmp(&chk, &before, sizeof chk), "not a clean patch");
                    if (a > 0)
                        CHECK(changed > 0 || g != kDefaultGroups, "%d %% changed nothing (preset %zu)", a, pi);
                    if (out && seed == 1 && g == kDefaultGroups && (a == 25 || a == 50 || a == 100) && pi >= 64)
                        fwrite(&chk, sizeof chk, 1, out);
                }
            }
        }
        // the session: mutate, undo, revert, keep, as the page drives it
        M::Session s;
        s.begin(part.preset, part.knob);
        float k1[CR_NP], k2[CR_NP];
        memcpy(k1, s.mutate(50, kDefaultGroups, false), sizeof k1);
        cr_patch_t e1, want;
        s.effective(e1);
        memcpy(k2, s.mutate(50, kDefaultGroups, false), sizeof k2);
        CHECK(!memcmp(s.undo(), k1, sizeof k1), "undo did not give the previous result");
        s.effective(want);
        CHECK(!memcmp(&want, &e1, sizeof want), "undo's patch differs");
        CHECK(!memcmp(s.revert(), part.knob, sizeof k1), "revert is not exact");
        CHECK(!memcmp(s.mutate(0, kDefaultGroups, false), part.knob, sizeof k1), "0 %% session changed knobs");
        s.mutate(35, kDefaultGroups, true);
        s.mutate(35, kDefaultGroups, true); // cumulative: from the last result
        float kept[CR_NP];
        memcpy(kept, s.knobs(), sizeof kept);
        s.keep();
        CHECK(!memcmp(s.revert(), kept, sizeof kept), "keep did not make a new starting point");
    }
    if (out)
        fclose(out);
    // the DC sweep (mutate_dc.py): each part, then its results at 1, 5, 10 .. 100 %, default groups and all groups
    if (argc > 3)
    {
        FILE* sw = fopen(argv[3], "wb");
        const int sweep[] = { 1, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100 };
        for (size_t pi = 0; sw && pi < parts.size(); pi++)
        {
            cr_patch_t eff;
            effectivePatch(parts[pi].preset, parts[pi].knob, eff);
            fwrite(&eff, sizeof eff, 1, sw);
            for (uint32_t g : { kDefaultGroups, kAllGroups })
                for (int a : sweep)
                {
                    cr_patch_t r = eff;
                    mutate(d, CR_NP, eff.p, r.p, g, a, 977u * static_cast<uint32_t>(pi) + static_cast<uint32_t>(a), M::constrain);
                    fwrite(&r, sizeof r, 1, sw);
                }
        }
        if (sw)
            fclose(sw);
    }
    // the guarded sweep: as the page runs Mutate (from the start each time), with the DC check
    if (argc > 4)
    {
        static cr_inst_t inst;
        int measured = 0;
        auto dcOf = [&](const cr_patch_t& p, float& dc)
        {
            cr_inst_init(&inst);
            dc = polysynth::crafty_dc::measure(&inst, nullptr, p);
            measured++;
            return true;
        };
        FILE* gw = fopen(argv[4], "wb");
        std::string dcPath = std::string(argv[4]) + ".dc";
        FILE* gd = fopen(dcPath.c_str(), "wb");
        const int sweep[] = { 1, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100 };
        int taken = 0, refused = 0, results = 0;
        for (size_t pi = 0; gw && gd && pi < parts.size(); pi++)
        {
            M::Session s;
            s.begin(parts[pi].preset, parts[pi].knob, 977u * static_cast<uint32_t>(pi) + 1u);
            cr_patch_t eff;
            s.effective(eff);
            float d0;
            dcOf(eff, d0);
            fwrite(&eff, sizeof eff, 1, gw);
            fwrite(&d0, sizeof d0, 1, gd);
            for (uint32_t g : { kDefaultGroups, kAllGroups })
                for (int a : sweep)
                {
                    const auto r = s.mutateGuarded(a, g, false, dcOf);
                    CHECK(r != M::Session::Guarded::kUnmeasured, "unmeasured");
                    cr_patch_t out;
                    s.effective(out);
                    float d = r == M::Session::Guarded::kTaken ? s.resultDc() : d0;
                    if (r == M::Session::Guarded::kTaken)
                    {
                        taken++;
                        const float lim = std::max(std::fabs(s.startingDc()), M::Session::kDcLimit);
                        CHECK(std::fabs(d) <= lim, "taken past the limit (part %zu, %d %%)", pi, a);
                    }
                    else
                    {
                        refused++;
                        CHECK(!memcmp(s.knobs(), parts[pi].knob, sizeof parts[pi].knob), "a refused result changed the part");
                    }
                    CHECK(std::fabs(s.startingDc() - d0) == 0.0f, "starting DC differs");
                    results++;
                    fwrite(&out, sizeof out, 1, gw);
                    fwrite(&d, sizeof d, 1, gd);
                    if (r == M::Session::Guarded::kTaken) // Undo gives the start back exactly
                        CHECK(!memcmp(s.undo(), parts[pi].knob, sizeof parts[pi].knob), "undo after a checked result");
                }
        }
        if (gw)
            fclose(gw);
        if (gd)
            fclose(gd);
        printf("guarded sweep: %d results, %d taken, %d refused after %d draws each; %d measurements\n", results, taken,
               refused, M::Session::kDcTries, measured);
    }
    printf("values changed on average (default groups: oscillators, filter, envelopes, LFOs, matrix, drive):\n");
    for (int ai = 0; ai < 10; ai++)
        printf("  %3d %%: %5.1f of %d\n", amounts[ai], changedSum[ai] / changedN[ai], CR_NP);
    printf("%s: %d failures\n", failures ? "FAILED" : "PASSED", failures);
    return failures ? 1 : 0;
}
