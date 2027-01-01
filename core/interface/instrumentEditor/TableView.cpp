// Twisted: a CRAFTY part's wavetables on the synth screens: the wave that plays and its place in the table (TG-112, 113), and a
// missing one, which is told every time and marked until it is back or another one is chosen (TG-181)
#include "instrumentEditor.h"

#if GUI_HANDLE_SYNTH
#include "Platform.h"
#include "ProjectSoundsService.h"
#include "Synth.h"
#include "core/interfacePopups.h"
#include "engines/CraftyTables.h"
#include "engines/CraftyUser.h"
#include "fileManager.h"
#include "waveView.h"
#include "EnvelopeShape.h"
#include "FilterShape.h"
#include "engines/PresetOffsets.h"

#include <cr_section_macros.h>
#include <cstdio>
#include <cstring>

namespace
{
__NOINIT(EXTERNAL_RAM) strWaveView view, fresh;
int shownTable = -1, shownKnob = -1; // the table, or the envelope's parameter
int partNow() { return mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX; }

// Where a knob stands, 0 to 1: what is heard, not how far it is from the preset
float standsAt(const polysynth::Patch& patch, int id)
{
    const auto& p = patch.getMetadata().params[id];
    const float v = patch.getParamValue(id).value_or(p.defaultValue.value_or(p.minValue));
    twisted_offsets::Base base;
    if (twisted_offsets::baseOf(static_cast<polysynth::InstrumentTypeId>(patch.getMetadata().instrumentTypeId), std::lround(patch.getParamValue(0).value_or(0)), id, base))
        return static_cast<float>(base.with(v) - base.low) / static_cast<float>(base.high - base.low);
    return p.maxValue == p.minValue ? 0.0f : std::clamp((v - p.minValue) / (p.maxValue - p.minValue), 0.0f, 1.0f);
}

// The filter that this parameter is a knob of (TG-116). false: none
bool filterOf(const polysynth::Patch& patch, int paramIdx, strWaveView& to)
{
    using namespace twisted_filter;
    const auto& params = patch.getMetadata().params;
    if (paramIdx < 0 || paramIdx >= std::ssize(params) || knobOf(params[paramIdx].displayName.c_str()) == kNone)
        return false;
    int found[3] = { -1, -1, -1 };
    for (int i = 0; i < std::ssize(params); i++)
        if (const Knob k = knobOf(params[i].displayName.c_str()); k != kNone && found[k] < 0)
            found[k] = i;
    if (found[kCutoff] < 0 || found[kPeak] < 0)
        return false;
    float kind = 0.0f;
    if (patch.getMetadata().instrumentTypeId == static_cast<int>(polysynth::InstrumentTypeId::kCraftySynth) && (kind = twistedCraftyFilterKind(patch)) < 0.0f)
        return false;
    const float cutoff = standsAt(patch, found[kCutoff]);
    points(cutoff, standsAt(patch, found[kPeak]), kind, to.points, strWaveView::kPoints);
    to.place = static_cast<uint8_t>(std::lround(cutoff * 127.0f));
    to.waves = to.envelope = 1;
    return true;
}

// The envelope that this parameter is a knob of. false: none, or there is no other knob of it
bool envelopeOf(const polysynth::Patch& patch, int paramIdx, strWaveView& to)
{
    using namespace twisted_envelope;
    const auto& params = patch.getMetadata().params;
    if (paramIdx < 0 || paramIdx >= std::ssize(params))
        return false;
    const char* const name = params[paramIdx].displayName.c_str();
    size_t before = 0, other = 0;
    const Knob mine = knobOf(name, before);
    if (mine == kNone)
        return false;
    Shape shape;
    // The nearest ones with the same beginning: a synth may have a second envelope with the same names
    int found[kKnobs] = { -1, -1, -1, -1 };
    for (int i = 0; i < std::ssize(params); i++)
    {
        const auto& p = params[i];
        const Knob k = knobOf(p.displayName.c_str(), other);
        if (k == kNone || other != before || strncasecmp(name, p.displayName.c_str(), before) != 0 || p.maxValue == p.minValue)
            continue;
        if (found[k] < 0 || std::abs(i - paramIdx) < std::abs(found[k] - paramIdx))
            found[k] = i;
    }
    for (int k = 0; k < kKnobs; k++)
    {
        if (found[k] < 0 || std::abs(found[k] - paramIdx) > 4)
            continue;
        shape.knob[k] = standsAt(patch, found[k]);
        shape.there[k] = true;
    }
    if (shape.count() < 2)
        return false;
    shape.points(to.points, strWaveView::kPoints);
    to.place = shape.middle(mine);
    to.waves = to.envelope = 1;
    return true;
}
} // namespace

void cInstrumentEditor::twShowWave(int paramIdx)
{
    const int part = partNow();
    shownTable = shownKnob = -1;
    fresh.waves = fresh.envelope = 0;
    if (part >= 0 && part < kSynthInstrumentsCount && mode == mtInstEditModeSynthPatchEdit && !isMacroSelected())
    {
        const auto& patch = getSynth()->getPatch(part);
        const int table = twistedCraftyTableOfParam(patch, paramIdx);
        if (table >= 0 && twistedCraftyWave(patch, table, fresh.points, strWaveView::kPoints, fresh.place, fresh.waves))
            shownTable = table;
        else if (fresh.waves = 0, envelopeOf(patch, paramIdx, fresh) || filterOf(patch, paramIdx, fresh))
            shownKnob = paramIdx;
    }
    view = fresh;
    if (shownTable < 0 && shownKnob < 0)
    {
        display.setControlHide(waveControl);
    }
    else
    {
        display.setControlData(waveControl, &view);
        display.setControlShow(waveControl);
        display.setControlHide(barControl[7]); // the marks below the wave say it
        display.setControlHide(blankSpaceCover[1]);
    }
    display.refreshControl(waveControl);
}

// Now and then while the screen is open: a file has been read since, or a knob has moved
bool cInstrumentEditor::twWaveChanged()
{
    const int part = partNow();
    if ((shownTable < 0 && shownKnob < 0) || part < 0 || part >= kSynthInstrumentsCount)
        return false;
    fresh.waves = fresh.envelope = 0;
    if (shownKnob >= 0)
        (void)(envelopeOf(getSynth()->getPatch(part), shownKnob, fresh) || filterOf(getSynth()->getPatch(part), shownKnob, fresh));
    else
        (void)twistedCraftyWave(getSynth()->getPatch(part), shownTable, fresh.points, strWaveView::kPoints, fresh.place, fresh.waves);
    if (memcmp(&fresh, &view, sizeof(view)) == 0)
        return false;
    view = fresh;
    display.refreshControl(waveControl);
    return true;
}

// The first wavetable of the part that can't play, in words. false: all do, or the card is still being read
bool cInstrumentEditor::twMissingTable(int part, char* name, size_t size)
{
    int ids[2];
    if (!twistedCraftyTables(getSynth()->getPatch(part), ids))
        return false;
    for (int k = 0; k < 2; k++)
    {
        if (!twTableIsLost(ids[k], k))
            continue;
        twisted_tables::fileText(ids[k], name, size);
        return true;
    }
    return false;
}

bool cInstrumentEditor::twTableIsLost(int id, int table)
{
    const TableState state = twistedCraftyTableState(id, table);
    return id > 0 && (state == TableState::kMissing || state == TableState::kNotWav || state == TableState::kBadFormat || state == TableState::kReadError ||
                      state == TableState::kSilent);
}

bool cInstrumentEditor::twPartIsLost(int part)
{
    char name[24];
    if (part < 0 || part >= kSynthInstrumentsCount)
        return false;
    return project_sounds_service::isLost(part) || (twisted_tables::known() && !twisted_tables::scanning() && twMissingTable(part, name, sizeof(name)));
}

void cInstrumentEditor::twWarnLost() // every pass: once for each time that a screen of the part is opened
{
    if (!twWarnWanted || mtPopups.getStepPopupState() != stepPopupNone)
        return;
    const int part = partNow();
    if (part < 0 || part >= kSynthInstrumentsCount)
        return;
    if (!twisted_tables::known() || twisted_tables::scanning())
        return; // it may still be found
    twWarnWanted = false;
    static char text[40]; // drawn later
    char name[24];
    if (twMissingTable(part, name, sizeof(name)))
    {
        snprintf(text, sizeof(text), "Missing wavetable: %s", name);
        mtPopups.show(0, text, "You hear the synth's own wave instead");
    }
    else if (project_sounds_service::isLost(part))
        mtPopups.show(0, "This part's own sound is missing", "File Manager: Check Project says which");
    else
        return;
    if (mode == mtInstEditModeSynth)
        showSynthPatchName(part);
}
#endif
