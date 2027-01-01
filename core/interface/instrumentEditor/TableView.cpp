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

#include <cr_section_macros.h>
#include <cstdio>
#include <cstring>

namespace
{
__NOINIT(EXTERNAL_RAM) strWaveView view, fresh;
int shownTable = -1;
int partNow() { return mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX; }
} // namespace

void cInstrumentEditor::twShowWave(int paramIdx)
{
    const int part = partNow();
    shownTable = -1;
    fresh.waves = 0;
    if (part >= 0 && part < kSynthInstrumentsCount && mode == mtInstEditModeSynthPatchEdit && !isMacroSelected())
    {
        const auto& patch = getSynth()->getPatch(part);
        const int table = twistedCraftyTableOfParam(patch, paramIdx);
        if (table >= 0 && twistedCraftyWave(patch, table, fresh.points, strWaveView::kPoints, fresh.place, fresh.waves))
            shownTable = table;
    }
    view = fresh;
    if (shownTable < 0)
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
    if (shownTable < 0 || part < 0 || part >= kSynthInstrumentsCount)
        return false;
    fresh.waves = 0;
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
