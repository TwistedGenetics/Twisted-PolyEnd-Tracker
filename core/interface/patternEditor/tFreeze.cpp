// Twisted (TG-119, 135): Render Selection > Freeze. The selection is rendered without the master, with its tail, loaded as a
// sample, and one note takes its place, as loud as before. What stood there is kept with the project, with the synths' sounds and
// what those need: Unfreeze puts the notes back at any time. It asks before it replaces anything that was made since.
#include "patternEditor/patternEditor.h"

#if TW_PATTERN_TOOLS

#include "ConstantValues/ampLogarythmicValues.h"
#include "PatternStore.h"
#include "ProjectSoundsService.h"
#include "Synth.h"
#include "TrackerImpl.h"
#include "core/interfacePopups.h"
#include "fileManager.h"
#include "fileManagerDefs.h"
#include "mtAudioEngine.h"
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

struct Found // a freeze whose note is under the cursor or in the selection
{
    int8_t slot = -1, track = 0, step = 0;
    uint8_t instrument = 0;
    bool same = false; // its sample is the one that was rendered
} found;

uint32_t markOfSample(int instrument) // uses the scratch pattern
{
    static_assert(sizeof(Pattern) >= 4096);
    return PatternStore::soundMark(instrument, reinterpret_cast<uint8_t*>(newFileManager.getScratchPattern()), 4096);
}

Found frozenIn(const Pattern& p, const Area& a)
{
    Found best;
    int bestScore = -1;
    uint32_t mark[kSampleInstrumentsCount] = {};
    uint64_t known = 0;
    PatternStore::Frozen f;
    for (int slot = 0; slot < PatternStore::kFrozen; slot++)
    {
        if (!PatternStore::has(Shelf::frozen, slot) || !PatternStore::frozenAt(slot, f))
            continue;
        for (int t = a.firstTrack; t <= a.lastTrack; t++)
            for (int i = a.firstStep; i <= a.lastStep; i++)
            {
                const auto& s = p.track[t].step[i];
                if (s.note < 0 || s.instrument >= kSampleInstrumentsCount || !mtProject.instrument[s.instrument].isActive)
                    continue;
                const int place = 4 * (f.pattern == mtProject.values.actualPattern) + 2 * (f.track == t) + (f.step == i);
                bool same = mtProject.instrument[s.instrument].sample.length == f.length;
                if (same && !(known >> s.instrument & 1))
                {
                    mark[s.instrument] = markOfSample(s.instrument);
                    known |= uint64_t{ 1 } << s.instrument;
                }
                same = same && mark[s.instrument] == f.mark;
                if (!same && (place != 7 || s.instrument != f.instrument)) // its very note, with something else in its instrument: asked about
                    continue;
                if (const int score = place + 8 * same; score > bestScore)
                {
                    bestScore = score;
                    best = { (int8_t)slot, (int8_t)t, (int8_t)i, s.instrument, same };
                }
            }
    }
    return best;
}

// Where nothing is kept yet. All taken: one whose sample has left the project, nothing leads to it any more. -1: none
int placeToKeep(int fresh)
{
    for (int slot = 0; slot < PatternStore::kFrozen; slot++)
        if (!PatternStore::has(Shelf::frozen, slot))
            return slot;
    PatternStore::Frozen f;
    for (int slot = 0; slot < PatternStore::kFrozen; slot++)
    {
        bool used = false;
        if (PatternStore::frozenAt(slot, f))
            for (int i = 0; i < kSampleInstrumentsCount && !used; i++)
                used = mtProject.instrument[i].isActive && (mtProject.instrument[i].sample.length == f.length || (i == f.instrument && i != fresh));
        if (!used)
            return slot;
    }
    return -1;
}

#ifdef FEATURE_SYNTH
// What the part has now is not what was frozen
bool soundsOther(const PatternStore::Frozen& f, int slot, int part)
{
    char name[48];
    PatternStore::frozenPatch(name, slot, part);
    return memcmp(&f.part[part], &mtProject.values.synthPart[part], sizeof(SynthPartSettings)) != 0 || !TrackerImpl::getInstance()->getSynth().isAsFrozen(part, name);
}

bool bringSound(const PatternStore::Frozen& f, int slot, int part)
{
    Synth& synth = TrackerImpl::getInstance()->getSynth();
    char name[48], needs[48], file[64];
    PatternStore::frozenPatch(name, slot, part);
    PatternStore::frozenSounds(needs, slot);
    if (!synth.restoreFrozen(part, name))
        return false;
    SynthPartSettings& to = mtProject.values.synthPart[part];
    memcpy(&to, &f.part[part], sizeof(to));
    to.synthType = synth.getInstrumentTypeIdx(part);
    to.voiceCount = std::clamp<int>(to.voiceCount, 0, synth.getMaxVoiceCount(part));
    synth.setVoiceCount(part, to.voiceCount);
    synth.validateSynthPartSettings(part, to);
    snprintf(file, sizeof(file), "%s/%s", cWorkspacePath, needs);
    project_sounds_service::restored(part, file);
    synth.savePatchToWorkspace(part);
    engine.refreshSynthInstrumentParams(to, part);
    newFileManager.setProjectStructChanged();
    return true;
}
#endif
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
    PatternStore::open(Shelf::frozen);
    found = frozenIn(*sequencer.getActualPattern(), selected(*this, whole));
    canUnfreeze = found.slot >= 0;
    freezeAsks = Asks::nothing;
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
    strInstrument& in = mtProject.instrument[instrument];
    const int slot = placeToKeep(instrument);
    PatternStore::Frozen f;
    f.mark = markOfSample(instrument);
    f.length = in.sample.length;
    f.instrument = (uint8_t)instrument;
    f.track = (uint8_t)job.plan.track;
    f.step = job.area.firstStep;
    f.pattern = job.pattern;
    const char* why = slot < 0 ? "48 freezes are kept. The sample is loaded" : f.mark == 0 ? "Its sample can't be read back" : nullptr;
#ifdef FEATURE_SYNTH
    // The sounds first, then the notes: a freeze is there when all of it is
    Synth& synth = TrackerImpl::getInstance()->getSynth();
    f.synths = job.plan.synths;
    char name[48], file[64];
    for (int part = 0; part < kSynthParts && why == nullptr; part++)
    {
        if (!(f.synths >> part & 1))
            continue;
        memcpy(&f.part[part], &mtProject.values.synthPart[part], sizeof(SynthPartSettings));
        PatternStore::frozenPatch(name, slot, part);
        if (!synth.keepFrozen(part, name) || !synth.isAsFrozen(part, name))
            why = "The synth's sound can't be kept. Sample loaded";
    }
    PatternStore::frozenSounds(name, slot);
    snprintf(file, sizeof(file), "%s/%s", cWorkspacePath, name);
    if (why == nullptr && f.synths != 0 && !project_sounds_service::keep(file))
        why = "Its wavetables can't be noted. Sample loaded";
#endif
    if (why == nullptr && !PatternStore::put(Shelf::frozen, slot, now, job.area, &f))
        why = "Card full or faulty. The sample is loaded";
    if (why != nullptr)
    {
        mtPopups.show(0, "The notes were not replaced", why);
        return;
    }
    in.volume = (uint8_t)job.volume;
#ifdef FEATURE_SYNTH
    for (int part = 0; part < kSynthParts; part++)
        if (f.synths == 1 << part && !job.plan.samples) // alone: it goes into delay and reverb as it did
        {
            in.reverbSend = (uint8_t)std::clamp<long>(std::lround(mtProject.values.synthPart[part].reverbSend), 0, 100);
            in.delaySend = (uint8_t)std::clamp<long>(std::lround(mtProject.values.synthPart[part].delaySend), 0, 100);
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
    mtPopups.show(0, line, "Undo or Unfreeze brings the notes back");
}

bool cPatternEditor::unfreeze(bool beside)
{
    PatternStore::Frozen f;
    const Pattern& now = *sequencer.getActualPattern();
    Pattern& before = *newFileManager.getSecondScratchPattern();
    Area held;
    if (found.slot < 0 || !PatternStore::get(Shelf::frozen, found.slot, before, held, &f))
    {
        mtPopups.show(0, "The notes can't be read", "Nothing was changed");
        return true;
    }
#ifdef FEATURE_SYNTH
    if (freezeAsks == Asks::sound)
    {
        bool ok = true;
        for (int part = 0; part < kSynthParts; part++)
            if (f.synths >> part & 1)
                ok &= !soundsOther(f, found.slot, part) || bringSound(f, found.slot, part);
        mtPopups.show(0, ok ? "The synth sounds as it was frozen" : "Its sound can't be read");
        return true;
    }
#endif
    Pattern& result = *newFileManager.getScratchPattern();
    const auto toOthers = [&]
    {
        result = now;
        return PatternTools::unfreezeBeside(result, now, before, held, found.track, found.step, getProjectActiveSampleTracks(), getProjectMaxTracks());
    };
    if (freezeAsks == Asks::nothing)
    {
        // The note may have been moved or copied elsewhere: then what stands at the old place is not the freeze's at all
        const bool moved = found.track != f.track || found.step != f.step;
        const int changed = PatternTools::changedSince(now, before, held, found.track, found.instrument);
        if (changed > 0 || !found.same || moved)
        {
            const bool room = toOthers();
            freezeAsks = room ? Asks::edited : Asks::editedNoRoom;
            showKeyboardExport();
            if (!found.same)
                snprintf(line, sizeof(line), "Its sample was changed since");
            else
                snprintf(line, sizeof(line), "%d %s changed since the freeze", changed, changed == 1 ? "step was" : "steps were");
            mtPopups.show(0, line, room ? "Replace them, or use free tracks?" : "Replace them? No free tracks here");
            return false;
        }
    }
    if (beside && !toOthers())
        return false;
    newFileManager.storePatternUndoRevision();
    if (beside)
        (void)toOthers(); // the scratch pattern is not ours over a call
    else
    {
        result = now;
        PatternTools::unfreeze(result, now, before, held, found.track);
        if (found.step != held.firstStep)
            PatternTools::clearStep(result, found.track, found.step);
    }
    *sequencer.getActualPattern() = result;
    newFileManager.setActualPatternStructChanged();
    int other = 0;
#ifdef FEATURE_SYNTH
    for (int part = kSynthParts - 1; part >= 0; part--)
        if ((f.synths >> part & 1) && soundsOther(f, found.slot, part))
            other = part + 1;
#endif
    if (other == 0)
    {
        mtPopups.show(0, "The notes are back");
        return true;
    }
    freezeAsks = Asks::sound;
    showKeyboardExport();
    snprintf(line, sizeof(line), "Synth %d has another sound now", other);
    mtPopups.show(0, "The notes are back", line);
    return false;
}

#endif
