#pragma once
// Twisted (review of f6e931a: Mutate may not worsen DC). A CRAFTY patch's DC as Mutate's check measures it: one note
// (48, velocity 100) on a freshly set up instance, its wavetables built as the main loop builds them, and the mean of
// both channels from 0.1 s to 1.0 s at 44.1 kHz: the measure of tools/crafty_library/mutate_dc.py (crafty_render).
// The firmware runs it in the main loop on a free instance of the pool (craftyMeasureDc); the host tests run the
// same code. About 345 blocks of CRAFTY's own rendering.

extern "C" {
#include "crafty/cr_inst.h"
}

#include <cstdint>

namespace polysynth::crafty_dc
{
constexpr uint32_t kNote = 48, kVelocity = 100;
constexpr uint32_t kFrom = 4410, kTo = 44100; // samples: 0.1 s .. 1.0 s
constexpr uint32_t kBlocks = (kTo + CR_INST_FRAMES - 1) / CR_INST_FRAMES;

// `in`: an instance just set up by cr_inst_init (its state after the call is used; set it up again before reuse)
inline float measure(cr_inst_t* in, const uint8_t* user, const cr_patch_t& patch, void (*between)() = nullptr)
{
    cr_patch_t p = patch;
    cr_inst_set_user(in, user);
    cr_inst_use(in, &p);
    cr_inst_transport(in, -1.0, 120.0f, 0);
    while (cr_inst_tables_pending(in))
        cr_inst_tables(in);
    float lr[2 * CR_INST_FRAMES];
    double sum = 0.0;
    for (uint32_t b = 0; b < kBlocks; b++)
    {
        if (between != nullptr && b % 8 == 7)
            between();
        if (b == 0)
            cr_inst_note(in, kNote, kVelocity);
        while (cr_inst_tables_pending(in))
            cr_inst_tables(in);
        cr_inst_render(in, lr, CR_INST_FRAMES);
        float block = 0.0f;
        for (uint32_t i = 0; i < CR_INST_FRAMES; i++)
        {
            const uint32_t s = b * CR_INST_FRAMES + i;
            if (s >= kFrom && s < kTo)
                block += lr[2 * i] + lr[2 * i + 1];
        }
        sum += block;
    }
    return static_cast<float>(sum / (2.0 * (kTo - kFrom)));
}
} // namespace polysynth::crafty_dc
