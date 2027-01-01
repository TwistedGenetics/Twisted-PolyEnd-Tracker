#pragma once
// Twisted (Phase 2, TWP-F02 / TWP-F03): a CRAFTY part and the preset library. A part keeps a library preset as its
// PRESET (a factory preset, the entry's base) and knobs (CraftyPatchModel.h), so a project recalls it exactly with
// no new project format. Main loop only.

#include "CraftyBanks.h"
#include "CraftyTableRefs.h"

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
// the wavetable files the part plays in place of its banks (0: the bank)
void tableFiles(const polysynth::Patch& patch, int ids[2]);
// the patch the part plays (its preset with its knobs)
void effectivePatch(const polysynth::Patch& patch, cr_patch_t& out);

// the part becomes `preset` with `knobs` and wavetable files `tables` (0: the bank's own) all at once: every CRAFTY
// voice takes the whole patch at its next audio block (craftyBeginStagedUpdate). The audio interrupt is held off only while
// the values are handed over, as for any patch edit.
void applyToPart(polysynth::Patch& patch, int preset, const float* knobs, const int tables[2]);

// Twisted (TG-109): t of the way from one sound of this part to another, both with every value of the patch
void morph(polysynth::Patch& patch, const float* a, const float* b, float t);

// Twisted (review of f6e931a): a part's values exactly as its patch holds them: the preset, the CR_NP values and the
// two table files. Mutate keeps the part's at its start, so Undo and Revert give it back exactly. (A value the patch
// leaves unset reads as its default, 0, and is written back as 0: CRAFTY's patches set every value.)
constexpr int kPartValues = CR_NP + 3;
struct PartValues
{
    float v[kPartValues];
};
void readValues(const polysynth::Patch& patch, PartValues& out);
// applyToPart for Mutate: `knobs`, with the preset and the table files exactly as `start` holds them (the part keeps
// its wavetable files, even one that is not on the card)
void applyOnStart(polysynth::Patch& patch, const PartValues& start, const float* knobs);

struct Fit
{
    int base = 0;               // the factory preset the knobs are relative to
    int missed = 0;             // patch values the knobs cannot reach (they keep the base's)
    bool patternDiffers = false; // the arp-seq pattern is the base's, not the wanted one
    int missedId = -1;           // the first of the missed values
    TableFit tables[2] = { TableFit::kNone, TableFit::kNone }; // the wavetable files
    bool valuesExact() const { return missed == 0 && !patternDiffers; }
    bool tablesExact() const { return tableExact(tables[0]) && tableExact(tables[1]); }
    bool exact() const { return valuesExact() && tablesExact(); }
};
// the knobs that make `wanted` from factory preset `base`
Fit fitOn(int base, const cr_patch_t& wanted, float* knobs);
// the best factory base for `wanted`: `preferred` if it is exact, else the first exact one, else the closest
Fit bestFit(const cr_patch_t& wanted, int preferred, float* knobs);

// the values and arp-seq pattern of two patches are the same (names aside)
bool sameSound(const cr_patch_t& a, const cr_patch_t& b);

// the entry Save As writes for the part (named `name`) and its wavetable files; `fit` says what a load of it will
// reproduce
void makeEntry(FileSystem* fs, const polysynth::Patch& patch, const char* name, crafty_banks::Entry& out,
               crafty_banks::TableRefs& refs, Fit& fit);
// what a load of an entry gives back on this card: its knobs and its wavetable files' numbers
Fit fitEntry(FileSystem* fs, const crafty_banks::Entry& entry, const crafty_banks::TableRefs& refs, float* knobs,
             int tables[2]);

} // namespace crafty_library
