// Twisted (review of f6e931a): a project recalls a library preset exactly without the SD-card banks. Not part of the
// firmware.
//   recall_test <bank.crbank>...
// A part holds a library preset as its PRESET (the entry's factory base, built into the firmware) and knobs. For each
// entry: the knobs on its base reach every value and the arp-seq pattern (nothing missed); every knob is a whole
// number within -127..127, so the project keeps it exactly whatever precision it stores values in (half precision
// included); and the base with those knobs plays the entry's own patch, with no user area and no bank loaded.
// Exit 1 on a failure.
#include "CraftyBanks.h"
#include "CraftyPatchModel.h"

extern "C" {
#include "cr_inst.h"
}

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace polysynth::crafty_model;

int main(int argc, char** argv)
{
    int entries = 0, failures = 0;
    for (int a = 1; a < argc; a++)
    {
        FILE* f = fopen(argv[a], "rb");
        if (!f)
        {
            printf("FAIL: cannot open %s\n", argv[a]);
            return 1;
        }
        std::vector<unsigned char> d;
        unsigned char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0)
            d.insert(d.end(), buf, buf + n);
        fclose(f);
        crafty_banks::Header h;
        std::memcpy(&h, d.data(), sizeof h);
        for (int i = 0; i < h.count; i++)
        {
            crafty_banks::Entry e;
            std::memcpy(&e, d.data() + h.headerBytes + static_cast<size_t>(i) * h.entryBytes, sizeof e);
            entries++;
            cr_patch_t base;
            (void)cr_preset_get(nullptr, e.base, &base); // the firmware's own factory preset: no SD card
            float knob[CR_NP];
            bool patternDiffers = false;
            const int missed = knobsFor(base, e.patch, knob, &patternDiffers);
            bool ok = e.base < CR_NFACTORY && missed == 0 && !patternDiffers;
            for (int id = 0; id < CR_NP; id++)
                ok = ok && knob[id] == std::nearbyint(knob[id]) && std::fabs(knob[id]) <= 127.0f;
            cr_patch_t played;
            effectivePatch(base, knob, played);
            ok = ok && std::memcmp(played.p, e.patch.p, CR_NP) == 0 && played.steps == e.patch.steps &&
                 played.pad == e.patch.pad &&
                 std::memcmp(played.step, e.patch.step, e.patch.steps < CR_NSTEP ? e.patch.steps : CR_NSTEP) == 0;
            if (!ok && failures++ < 20)
                printf("FAIL: %s entry %d (%.11s): base %d, %d missed%s\n", argv[a], i, e.patch.name, e.base, missed,
                       patternDiffers ? ", pattern differs" : "");
        }
    }
    printf("%d library presets: %s (%d failures)\n", entries, failures ? "FAILED" : "recalled exactly from PRESET + knobs",
           failures);
    return failures || entries == 0 ? 1 : 0;
}
