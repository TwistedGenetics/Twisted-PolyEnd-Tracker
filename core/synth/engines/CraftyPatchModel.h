#pragma once
// Twisted (Phase 2, TWP-F02 / TWP-F03): CRAFTY's patch as the Tracker keeps it, shared by the voice, the preset
// library (SD banks) and Mutate, and by the offline library tools (tools/crafty_library), so all of them agree.
//
// A CRAFTY part is PRESET (a slot 0..191) plus one knob per patch value:
//   - a continuous value: an offset from the preset's value, -127..127 (the result clamped to 0..127);
//   - a stepped value: 0 = the preset's own value, n = choice n-1 (choiceValue: the middle of its band).
// The effective patch is the preset with every knob applied (effectivePatch). knobFor() is the inverse: the knob
// that gives a wanted value on a given preset, when one exists. It exists for every continuous value, and for a
// stepped value when the wanted value is the preset's own or a choice's ("canonical"). Stepped values can be
// modulation destinations (the engine bands value + modulation), so only an equal value sounds the same.
//
// choiceCount, choiceValue and finalValue are CraftySynthVoice.cpp's own (moved here unchanged).

extern "C" {
#include "crafty/cr_patch.h"
}

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace polysynth::crafty_model
{
// internal linkage, as the voice's own functions had: each user gets its own copy and the voice compiles as before
namespace
{

// how many choices a stepped parameter has (0: continuous) and the patch value of choice i
int choiceCount(int id)
{
    switch (CR_P[id].kind)
    {
        case CR_K_BANK: return id == CR_W2BANK ? CR_BANKS : CR_BANKS - 1; // factory + the 32 user banks
        case CR_K_OMMODE: return CR_NOM;
        case CR_K_OCT: return 7;
        case CR_K_LSHAPE: return 5;
        case CR_K_LMODE: return 3;
        case CR_K_ONOFF: return 2;
        case CR_K_ARPRATE: return 6;
        case CR_K_DEST: return CR_ND;
        case CR_K_BMODE: return 5;
        case CR_K_FTYPE: return 12;
        case CR_K_VMODE: return 6;
        case CR_K_ERA: return 6;
        case CR_K_SUBOCT: return 2;
        case CR_K_SUBWAVE: return 3;
        default: return 0;
    }
}
int choiceValue(int id, int i)
{
    switch (CR_P[id].kind)
    {
        case CR_K_BANK:
        {
            // Wave 1 has no sine / noise bank: its choices skip it
            uint32_t bank = static_cast<uint32_t>(i);
            if (id != CR_W2BANK && bank >= CR_BANK_NOISE)
                bank++;
            return static_cast<int>(cr_bank_val(bank, id == CR_W2BANK));
        }
        case CR_K_OMMODE: return i * 8 + 4;
        case CR_K_LSHAPE: return (i * 127) / 4;
        case CR_K_LMODE: return i == 0 ? 20 : (i == 1 ? 63 : 105);
        case CR_K_ONOFF: return i ? 127 : 0;
        case CR_K_DEST: return i;
        default: return static_cast<int>(cr_band_val(static_cast<uint32_t>(i), static_cast<uint32_t>(choiceCount(id))));
    }
}
// a parameter's final patch value: the preset's, moved by an offset or replaced by a choice
int finalValue(int id, int presetValue, float knob)
{
    const int k = static_cast<int>(std::lround(knob));
    if (choiceCount(id) > 0)
        return k <= 0 ? presetValue : choiceValue(id, k - 1);
    return std::clamp(presetValue + k, 0, 127);
}

// the knob that makes value `id` equal `wanted` on a preset whose value is `presetValue`; false: none does
[[maybe_unused]] bool knobFor(int id, int presetValue, int wanted, float& knob)
{
    if (wanted == presetValue)
    {
        knob = 0.0f;
        return true;
    }
    const int n = choiceCount(id);
    if (n > 0)
    {
        for (int i = 0; i < n; i++)
        {
            if (choiceValue(id, i) == wanted)
            {
                knob = static_cast<float>(i + 1);
                return true;
            }
        }
        return false;
    }
    if (wanted < 0 || wanted > 127)
        return false;
    knob = static_cast<float>(wanted - presetValue);
    return true;
}

// the patch that sounds: the preset with every knob applied (name, arp-seq pattern and root are the preset's)
[[maybe_unused]] void effectivePatch(const cr_patch_t& preset, const float* knob, cr_patch_t& out)
{
    out = preset;
    for (int id = 0; id < CR_NP; id++)
        out.p[id] = static_cast<uint8_t>(finalValue(id, preset.p[id], knob[id]));
}

// the knobs that turn `preset` into `wanted` exactly. Returns the number of values that cannot be reached (0: the
// whole patch is reached); those keep knob 0. The arp-seq pattern is the preset's: `patternDiffers` says whether
// `wanted` has another one.
[[maybe_unused]] int knobsFor(const cr_patch_t& preset, const cr_patch_t& wanted, float* knob, bool* patternDiffers = nullptr)
{
    int missed = 0;
    for (int id = 0; id < CR_NP; id++)
    {
        if (!knobFor(id, preset.p[id], wanted.p[id], knob[id]))
        {
            knob[id] = 0.0f;
            missed++;
        }
    }
    if (patternDiffers)
    {
        bool d = wanted.steps != preset.steps || wanted.pad != preset.pad;
        for (uint32_t s = 0; !d && s < wanted.steps && s < CR_NSTEP; s++)
            d = wanted.step[s] != preset.step[s];
        *patternDiffers = d;
    }
    return missed;
}

} // namespace
} // namespace polysynth::crafty_model
