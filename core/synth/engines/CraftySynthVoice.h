#pragma once

#include "PolySynth/sdk/InstrumentType.h"
#include <memory>

namespace polysynth
{
// Twisted: CRAFTY, Crafty Synth (the FM-1's CRAFTsynth 2.0-style wavetable synth) as a synth engine.
std::unique_ptr<InstrumentType> createCraftySynth();

// Twisted (Phase 2, TWP-F02 / TWP-F03): a whole patch at once. Between begin and commit, every CRAFTY voice holds the
// values it is given instead of playing them; at its next audio block each voice applies them all together, before
// it renders. Loading a library preset and applying a Mutate result use this, so no audio block plays half a patch,
// and the audio interrupt is never held off. Outside a staged update a voice plays each value at once, as before.
void craftyBeginStagedUpdate();
void craftyCommitStagedUpdate();

// Twisted (Phase 2, TWP-F02): preset `slot` (0..191) as CRAFTY plays it: 128 bytes, a Crafty cr_patch_t. False: an
// empty user slot (which plays INIT, as out then holds).
bool craftyPresetPatch(int slot, void* out);

// Twisted (review of f6e931a): the DC of `patch` (a cr_patch_t) as Mutate's check measures it (CraftyDc.h), on a
// free instance of the pool, which is set up again before it is given back. Main loop only. False when every
// instance is in use (four CRAFTY parts).
bool craftyMeasureDc(const void* patch, float& dc);
} // namespace polysynth
