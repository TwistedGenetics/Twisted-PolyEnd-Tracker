// Twisted (TG-119, 135): Render Selection > Freeze. The selection is rendered without the master, with its tail, loaded as a
// sample, and one note takes its place, as loud as before. What stood there is kept with the project, and the synths' sounds
// beside the synths' other patches: Unfreeze puts the notes back at any time.
#include "patternEditor/patternEditor.h"

#if TW_PATTERN_TOOLS

#include "ConstantValues/ampLogarythmicValues.h"
#include "PatternStore.h"
#include "Synth.h"
#include "TrackerImpl.h"
#include "core/interfacePopups.h"
#include "fileManager.h"
#include "mtAudioExport.h"
#include "mtSequencer.h"
#include "mtStructs.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using PatternStore::Shelf;
using PatternTools::Area;
using PatternTools::Pattern;

namespace
{
struct Job
{
    bool on = false;
    Area area{};
    PatternTools::FreezePlan plan;
    float room = 1.0f; // 1, 2, 4 ...: the file is written so much lower, and played so much louder
    int volume = 50;
    uint8_t pattern = 0;
} job;
char line[40]; // drawn later

// What a sample on this track is multiplied with, apart from its instrument's volume (playerEngine::modVolume)
float behind(int track) { return mixAmpLogValues[std::min<int>(mtProject.values.trackVolume[track], 100)] * mixAmpLogValues[std::min<int>(mtProject.values.dryMixVolume, 100)]; }
uint32_t markOfSample(int instrument) { return mtProject.instrument[instrument].sample.length & 0xFFFFFFu; }

// The frozen sample under the cursor, or the first one in the selection. -1: none
int frozenIn(const Pattern& p, const Area& a, int& track)
{
    for (int t = a.firstTrack; t <= a.lastTrack; t++)
        for (int i = a.firstStep; i <= a.lastStep; i++)
        {
            const auto& s = p.track[t].step[i];
            if (s.note < 0 || s.instrument >= kSampleInstrumentsCount || !mtProject.instrument[s.instrument].isActive || !PatternStore::has(Shelf::frozen, s.instrument) ||
                PatternStore::markOf(Shelf::frozen, s.instrument) != markOfSample(s.instrument)) // another sample has its place since
                continue;
            track = t;
            return s.instrument;
        }
    return -1;
}
} // namespace

static Area selected(const cPatternEditor& e, bool& whole)
{
    const auto& s = e.trackerPattern;
    const int last = sequencer.getActualPattern()->track[0].length;
    whole = s.selectState == 2;
    if (!whole)
        return { (uint8_t)s.actualTrack, (uint8_t)s.actualTrack, (uint8_t)s.actualStep, (uint8_t)s.actualStep };
    Area a{ (uint8_t)std::min(s.selectStartTrack, s.selectEndTrack), (uint8_t)std::max(s.selectStartTrack, s.selectEndTrack), 0, (uint8_t)last };
    if (!s.selectColumn)
    {
        a.firstStep = (uint8_t)std::min(s.selectStartStep, s.selectEndStep);
        a.lastStep = (uint8_t)std::min<int>(std::max(s.selectStartStep, s.selectEndStep), last);
    }
    return a;
}

void cPatternEditor::openFreeze() // when the screen opens
{
    job = Job();
    bool whole;
    int track;
    PatternStore::open(Shelf::frozen);
    canUnfreeze = frozenIn(*sequencer.getActualPattern(), selected(*this, whole), track) >= 0;
}

bool cPatternEditor::isFreezing() const { return job.on; }
void cPatternEditor::forgetFreeze() { job.on = false; }

bool cPatternEditor::beginFreeze()
{
    job = Job();
    bool whole;
    job.area = selected(*this, whole);
    job.pattern = (uint8_t)mtProject.values.actualPattern;
    job.plan = PatternTools::freezePlan(*sequencer.getActualPattern(), job.area, getProjectActiveSampleTracks());
    const char *no = nullptr, *why = nullptr;
    if (!whole)
        no = "Select the notes to freeze first";
    else if (!job.plan.notes())
        no = "Nothing to freeze here", why = "MIDI notes stay as they are";
    else if (job.plan.track < 0)
        no = "No track for the sample", why = "Select one of tracks 1 to 8 too, or empty one";
    else if (mtProject.values.trackMute[job.plan.track] || mtProject.values.dryMixMute || behind(job.plan.track) < 0.01f)
        no = "The sample's track is silent", why = "Turn up its volume in Master first";
    if (no != nullptr)
    {
        mtPopups.show(0, no, why != nullptr ? why : "");
        return false;
    }
    job.on = true;
    return true;
}

// Before every start of the exporter for a selection
void cPatternEditor::prepareDry()
{
    mtAudioExport::Dry dry;
    if (job.on)
    {
        job.volume = PatternTools::freezeVolume(behind(job.plan.track), job.room, dry.gain);
        dry.tail = true;
    }
    else if (renderDry)
        dry.gain = 1.0f;
    exporter.setDry(dry);
}

// Rendered. true: it was too loud for a file and is being rendered again, lower
bool cPatternEditor::freezeTooLoud()
{
    const float peak = exporter.getDryPeak();
    if (!job.on || peak <= 1.0f || job.room > 1.0f)
        return false;
    while (job.room < peak && job.room < 8.0f)
        job.room *= 2.0f;
    prepareDry();
    return newFileManager.exportSoundRenderSelection(keyboardManager.getName());
}

// The sample is loaded. Nothing of the pattern changes unless what stands there is safe on the card
void cPatternEditor::finishFreeze(int instrument)
{
    job.on = false;
    if (instrument < 0 || instrument >= kSampleInstrumentsCount || !mtProject.instrument[instrument].isActive || job.pattern != mtProject.values.actualPattern)
        return;
    const Pattern& now = *sequencer.getActualPattern();
    if (!PatternStore::put(Shelf::frozen, instrument, now, job.area, markOfSample(instrument)))
    {
        mtPopups.show(0, "The notes were not replaced", "Card full or faulty. The sample is loaded");
        return;
    }
    strInstrument& in = mtProject.instrument[instrument];
    in.volume = (uint8_t)job.volume;
    bool kept = true;
#ifdef FEATURE_SYNTH
    const uint8_t synths = job.plan.synths;
    Synth& synth = TrackerImpl::getInstance()->getSynth();
    for (int part = 0; part < kSynthParts; part++)
    {
        if (!(synths >> part & 1))
            continue;
        char name[32];
        snprintf(name, sizeof(name), (synths & (synths - 1)) != 0 ? "%.24s %d" : "%.24s", in.sample.file_name, part + 1);
        kept &= synth.keepPatch(part, name);
        if (synths == 1 << part && !job.plan.samples) // alone: it goes into delay and reverb as it did
        {
            in.reverbSend = (uint8_t)std::clamp<long>(std::lround(mtProject.values.synthPart[part].reverbSend), 0, 100);
            in.delaySend = (uint8_t)std::clamp<long>(std::lround(mtProject.values.synthPart[part].delaySend), 0, 100);
        }
    }
#endif
    newFileManager.setInstrumentStructChanged(instrument);
    newFileManager.storePatternUndoRevision();
    Pattern& result = *newFileManager.getScratchPattern();
    result = now;
    PatternTools::freeze(result, now, job.area, job.plan.track, (uint8_t)instrument);
    *sequencer.getActualPattern() = result;
    newFileManager.setActualPatternStructChanged();
    snprintf(line, sizeof(line), "Frozen on track %d", job.plan.track + 1);
    mtPopups.show(0, line, kept ? "Undo or Unfreeze brings the notes back" : "The synth's patch could not be kept");
}

bool cPatternEditor::unfreeze()
{
    bool whole;
    const Area at = selected(*this, whole);
    int track = 0;
    const int instrument = frozenIn(*sequencer.getActualPattern(), at, track);
    Pattern& before = *newFileManager.getSecondScratchPattern();
    Area held;
    if (instrument < 0 || !PatternStore::get(Shelf::frozen, instrument, before, held))
    {
        mtPopups.show(0, "The notes can't be read");
        return false;
    }
    newFileManager.storePatternUndoRevision();
    Pattern& result = *newFileManager.getScratchPattern();
    result = *sequencer.getActualPattern();
    PatternTools::unfreeze(result, result, before, held, track);
    *sequencer.getActualPattern() = result;
    newFileManager.setActualPatternStructChanged();
    snprintf(line, sizeof(line), "Its sound: patch %.22s", mtProject.instrument[instrument].sample.file_name);
    mtPopups.show(0, "The notes are back", line);
    return true;
}

#endif
