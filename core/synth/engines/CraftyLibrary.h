#pragma once
// Twisted (Phase 2, TWP-F02 / TWP-F03): a CRAFTY part and the preset library. A part keeps a library preset as its
// PRESET (a factory preset, the entry's base) and knobs (CraftyPatchModel.h), so a project recalls it exactly with
// no new project format. Main loop only.

#include "CraftyBanks.h"

namespace polysynth
{
class Patch;
}

namespace crafty_library
{

// a part's patch: CRAFTY's?
bool isCrafty(const polysynth::Patch& patch);

// the part as it is: its preset slot and its knob for each patch value (CR_NP of them)
void readPart(const polysynth::Patch& patch, int& preset, float* knobs);
// whether the part plays a wavetable file in place of a bank (a library preset cannot hold one)
bool usesTableFiles(const polysynth::Patch& patch);
// the patch the part plays (its preset with its knobs)
void effectivePatch(const polysynth::Patch& patch, cr_patch_t& out);

// the part becomes `preset` with `knobs` (and the banks' own wavetables, no files) all at once: every CRAFTY voice
// takes the whole patch at its next audio block (craftyBeginStagedUpdate). The audio interrupt is held off only while
// the values are handed over, as for any patch edit.
void applyToPart(polysynth::Patch& patch, int preset, const float* knobs);

struct Fit
{
    int base = 0;               // the factory preset the knobs are relative to
    int missed = 0;             // patch values the knobs cannot reach (they keep the base's)
    bool patternDiffers = false; // the arp-seq pattern is the base's, not the wanted one
    bool exact() const { return missed == 0 && !patternDiffers; }
};
// the knobs that make `wanted` from factory preset `base`
Fit fitOn(int base, const cr_patch_t& wanted, float* knobs);
// the best factory base for `wanted`: `preferred` if it is exact, else the first exact one, else the closest
Fit bestFit(const cr_patch_t& wanted, int preferred, float* knobs);

// the values and arp-seq pattern of two patches are the same (names aside)
bool sameSound(const cr_patch_t& a, const cr_patch_t& b);

// the entry Save As writes for the part (named `name`); `fit` says what a load of it will reproduce
void makeEntry(const polysynth::Patch& patch, const char* name, crafty_banks::Entry& out, Fit& fit);

} // namespace crafty_library
