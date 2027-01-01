// Twisted (Phase 2, TWP-F02 / TWP-F03): a CRAFTY part and the preset library (CraftyLibrary.h).
#include "config.h"
#ifdef FEATURE_SYNTH

#include "CraftyLibrary.h"

#include "CraftyPatchModel.h"
#include "CraftySynthVoice.h"
#include "PolySynth/Patch.h"
#include "PolySynth/config.h"
#include "interruptsControl.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace crafty_library
{
namespace
{
// the CRAFTY parameter ids (CraftySynthVoice.cpp): 0 the preset, 1 + n patch value n, then the two table files
constexpr int kPresetParam = 0;
constexpr int kTable1FileParam = CR_NP + 1;
constexpr int kTable2FileParam = CR_NP + 2;

float valueOf(const polysynth::Patch& patch, int id)
{
    const auto v = patch.getParamValue(id);
    return v ? static_cast<float>(*v) : 0.0f;
}

cr_patch_t presetPatch(int slot)
{
    cr_patch_t t;
    (void)polysynth::craftyPresetPatch(slot, &t);
    return t;
}

// Twisted (TWP-075): a modulation slot aimed at its own source plays as no target (cr_synth_param), and a bank holds it
// as that: a patch with the slot as it was set is refused there. Every other routing is left alone
void playedTargets(cr_patch_t& p)
{
    for (uint32_t src = 0; src < CR_NSRC; src++)
        if (p.p[CR_DST0 + src] >= CR_ND || !cr_dest_ok(src, p.p[CR_DST0 + src]))
            p.p[CR_DST0 + src] = CR_D_NONE;
}
} // namespace

bool isCrafty(const polysynth::Patch& patch)
{
    return patch.getMetadata().instrumentTypeId == static_cast<int>(polysynth::InstrumentTypeId::kCraftySynth);
}

void readPart(const polysynth::Patch& patch, int& preset, float* knobs)
{
    preset = std::clamp<int>(static_cast<int>(std::lround(valueOf(patch, kPresetParam))), 0, CR_NPRESET - 1);
    for (int id = 0; id < CR_NP; id++)
        knobs[id] = valueOf(patch, id + 1);
}

void tableFiles(const polysynth::Patch& patch, int ids[2])
{
    ids[0] = static_cast<int>(std::max(0l, std::lround(valueOf(patch, kTable1FileParam))));
    ids[1] = static_cast<int>(std::max(0l, std::lround(valueOf(patch, kTable2FileParam))));
}

void effectivePatch(const polysynth::Patch& patch, cr_patch_t& out)
{
    int preset;
    float knobs[CR_NP];
    readPart(patch, preset, knobs);
    polysynth::crafty_model::effectivePatch(presetPatch(preset), knobs, out);
}

void applyToPart(polysynth::Patch& patch, int preset, const float* knobs, const int tables[2])
{
    using Source = polysynth::Patch::ParamChangeSource;
    DISABLE_AUDIO_INTERRUPTS();
    polysynth::craftyBeginStagedUpdate();
    patch.startBatchUpdate();
    patch.setParamValue(kPresetParam, static_cast<float>(preset), Source::kKnob); // first: the knobs are relative to it
    for (int id = 0; id < CR_NP; id++)
        patch.setParamValue(id + 1, knobs[id], Source::kKnob);
    patch.setParamValue(kTable1FileParam, static_cast<float>(tables[0]), Source::kKnob);
    patch.setParamValue(kTable2FileParam, static_cast<float>(tables[1]), Source::kKnob);
    patch.finishBatchUpdate();
    polysynth::craftyCommitStagedUpdate();
    ENABLE_AUDIO_INTERRUPTS();
}

void morph(polysynth::Patch& patch, const float* a, const float* b, float t)
{
    const auto whole = [](const float* v, int id) { return std::isnan(v[id]) ? 0 : static_cast<int>(std::lround(v[id])); };
    float from[CR_NP], to[CR_NP], knobs[CR_NP];
    for (int id = 0; id < CR_NP; id++)
    {
        from[id] = std::isnan(a[id + 1]) ? 0.0f : a[id + 1];
        to[id] = std::isnan(b[id + 1]) ? 0.0f : b[id + 1];
    }
    polysynth::crafty_model::betweenParts(presetPatch(whole(a, kPresetParam)), from, presetPatch(whole(b, kPresetParam)), to, t, knobs);
    const float* const lists = t < 0.5f ? a : b;
    const int tables[2] = { whole(lists, kTable1FileParam), whole(lists, kTable2FileParam) };
    applyToPart(patch, whole(lists, kPresetParam), knobs, tables);
}

void readValues(const polysynth::Patch& patch, PartValues& out)
{
    for (int id = 0; id < kPartValues; id++)
        out.v[id] = valueOf(patch, id);
}

void applyOnStart(polysynth::Patch& patch, const PartValues& start, const float* knobs)
{
    using Source = polysynth::Patch::ParamChangeSource;
    DISABLE_AUDIO_INTERRUPTS();
    polysynth::craftyBeginStagedUpdate();
    patch.startBatchUpdate();
    patch.setParamValue(kPresetParam, start.v[kPresetParam], Source::kKnob); // first: the knobs are relative to it
    for (int id = 0; id < CR_NP; id++)
        patch.setParamValue(id + 1, knobs[id], Source::kKnob);
    patch.setParamValue(kTable1FileParam, start.v[kTable1FileParam], Source::kKnob);
    patch.setParamValue(kTable2FileParam, start.v[kTable2FileParam], Source::kKnob);
    patch.finishBatchUpdate();
    polysynth::craftyCommitStagedUpdate();
    ENABLE_AUDIO_INTERRUPTS();
}

Fit fitOn(int base, const cr_patch_t& wanted, float* knobs)
{
    Fit f;
    f.base = base;
    const cr_patch_t preset = presetPatch(base);
    f.missed = polysynth::crafty_model::knobsFor(preset, wanted, knobs, &f.patternDiffers);
    for (int id = 0; f.missed > 0 && f.missedId < 0 && id < CR_NP; id++)
        if (polysynth::crafty_model::finalValue(id, preset.p[id], knobs[id]) != wanted.p[id])
            f.missedId = id;
    return f;
}

Fit bestFit(const cr_patch_t& wanted, int preferred, float* knobs)
{
    if (preferred >= 0 && preferred < static_cast<int>(CR_NFACTORY))
    {
        const Fit f = fitOn(preferred, wanted, knobs);
        if (f.exact())
            return f;
    }
    Fit best;
    best.missed = CR_NP + 1;
    float k[CR_NP];
    for (int base = 0; base < static_cast<int>(CR_NFACTORY); base++)
    {
        const Fit f = fitOn(base, wanted, k);
        // exact first; then the fewest values missed, a kept pattern breaking ties
        const bool better = f.missed < best.missed || (f.missed == best.missed && best.patternDiffers && !f.patternDiffers);
        if (better)
        {
            best = f;
            std::memcpy(knobs, k, sizeof k);
            if (f.exact())
                break;
        }
    }
    return best;
}

bool sameSound(const cr_patch_t& a, const cr_patch_t& b)
{
    if (std::memcmp(a.p, b.p, CR_NP) != 0 || a.steps != b.steps || a.pad != b.pad)
        return false;
    return std::memcmp(a.step, b.step, std::min<uint32_t>(a.steps, CR_NSTEP)) == 0;
}

void makeEntry(FileSystem* fs, const polysynth::Patch& patch, const char* name, crafty_banks::Entry& out,
               crafty_banks::TableRefs& refs, Fit& fit)
{
    int preset;
    float knobs[CR_NP];
    readPart(patch, preset, knobs);
    cr_patch_t wanted;
    polysynth::crafty_model::effectivePatch(presetPatch(preset), knobs, wanted);
    playedTargets(wanted); // in the copy that is saved: the part itself keeps its settings
    float k[CR_NP];
    fit = bestFit(wanted, preset, k);
    int ids[2];
    tableFiles(patch, ids);
    for (int k = 0; k < 2; k++)
        fit.tables[k] = tableRefOf(fs, ids[k], refs.t[k]);
    // the entry is what a load gives back (Save As warns first when that is not the sound as it is)
    std::memset(&out, 0, sizeof out);
    polysynth::crafty_model::effectivePatch(presetPatch(fit.base), k, out.patch);
    std::memset(out.patch.name, 0, sizeof out.patch.name);
    std::strncpy(out.patch.name, name, sizeof out.patch.name - 1);
    out.base = static_cast<uint8_t>(fit.base);
    out.category = 0xFF; // yours
}

Fit fitEntry(FileSystem* fs, const crafty_banks::Entry& entry, const crafty_banks::TableRefs& refs, float* knobs,
             int tables[2])
{
    Fit f = fitOn(entry.base, entry.patch, knobs);
    for (int k = 0; k < 2; k++)
        f.tables[k] = tableIdOf(fs, refs.t[k], tables[k]);
    return f;
}

} // namespace crafty_library
#endif
