#include "ProjectSoundsService.h"
#ifdef FEATURE_SYNTH

#include "Synth.h"
#include "Tracker.h"
#include "core/interfacePopups.h"
#include "engines/CraftySynthVoice.h"
#include "engines/CraftyTables.h"
#include "engines/ProjectSounds.h"
#include "fileManager.h"
#include "fileManagerDefs.h"
#include "fileTransfer.h"
#include "interruptsControl.h"
#include "mtSequencer.h"

#include <algorithm>
#include <cstdio>

extern uint8_t externalRamFileManagerBuffL[READ_WRITE_BUFOR_SIZE]; // used only until a call returns

namespace project_sounds_service
{
namespace
{
static_assert(READ_WRITE_BUFOR_SIZE >= project_sounds::kWorkBytes + 4);
void* work() { return reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(externalRamFileManagerBuffL) + 3) & ~uintptr_t(3)); }

bool waiting = false;     // the project's sounds are not compared yet: nothing may be written down
bool wantRecord = false;
bool opening = false;     // not compared while stopped since the project was opened: every byte of its wavetables
bool walking = false;     // through the wavetable folders
int toldLost = 0;         // the player knows of so many
uint32_t seen = 0;        // project_engines::generation() at that time
uint8_t lostParts = 0;    // a bit for each part
bool lookForLost = false;

struct Live : project_sounds::Parts
{
    Synth* synth = newFileManager.getSynth();
    bool read(int part, int& type, float* value, bool* set, int& count) override
    {
        const polysynth::Patch& patch = synth->getPatch(part);
        const auto& metadata = patch.getMetadata();
        type = metadata.instrumentTypeId;
        count = std::min<int>(static_cast<int>(metadata.params.size()), project_engines::kMaxParams);
        for (int i = 0; i < count; i++)
        {
            const auto v = patch.getParamValue(i);
            set[i] = v.has_value();
            value[i] = v.has_value() ? static_cast<float>(*v) : 0.0f;
        }
        return true;
    }
    void write(int part, int param, float value) override
    {
        polysynth::Patch& patch = synth->getPatch(part);
        DISABLE_AUDIO_INTERRUPTS();
        polysynth::craftyBeginStagedUpdate();
        patch.startBatchUpdate();
        patch.setParamValue(param, value, polysynth::Patch::ParamChangeSource::kKnob);
        patch.finishBatchUpdate();
        polysynth::craftyCommitStagedUpdate();
        ENABLE_AUDIO_INTERRUPTS();
        synth->setPatchDirty(part);
    }
};
bool settled() { return project_engines::placesSettled(); }
} // namespace

void opened()
{
    waiting = opening = true;
    toldLost = 0;
    lostParts = 0;
    project_sounds::forget();
    project_engines::forgetKept();
}
void changed() { wantRecord = true; }

void service()
{
    if (!settled())
        return;
    const uint32_t now = project_engines::generation();
    const bool stopped = !sequencer.isPlay(), wasWalking = walking;
    walking = twisted_tables::scanning() || (wasWalking && !stopped); // looked at when it has ended, and nothing plays
    Live parts;
    if (waiting || now != seen || (stopped && (opening || (wasWalking && !walking))))
    {
        const auto r = project_sounds::put(newFileManager.getFileSystem(), cWorkspaceTwistedSoundsFilePath, parts, work(), waiting || opening, stopped && (opening || now != seen));
        seen = now;
        waiting = false;
        opening = opening && !stopped;
        wantRecord = true;
        static char text[40];
        if (r.damaged && toldLost >= 0)
        {
            toldLost = -1;
            mtPopups.show(0, "Its record of sounds is damaged", "File Manager: Relink Missing");
        }
        else if (r.lost > toldLost && toldLost >= 0)
        {
            snprintf(text, sizeof(text), "%d of the project's sounds %s missing", r.lost, r.lost == 1 ? "is" : "are");
            mtPopups.show(0, text, "File Manager: Check Project");
        }
        toldLost = toldLost < 0 ? toldLost : r.lost;
    }
    else if (wantRecord && !sequencer.isPlay()) // it reads and writes the card
    {
        wantRecord = false;
        (void)project_sounds::record(newFileManager.getFileSystem(), cWorkspaceTwistedSoundsFilePath, parts, work());
        lookForLost = true;
    }
    else if (lookForLost && !sequencer.isPlay()) // what the record says of each part now
    {
        lookForLost = false;
        static_assert(sizeof(project_sounds::Entry) * project_sounds::kMost <= project_sounds::kWorkBytes);
        auto* const entries = static_cast<project_sounds::Entry*>(work());
        const int count = project_sounds::load(newFileManager.getFileSystem(), cWorkspaceTwistedSoundsFilePath, entries, project_sounds::kMost);
        lostParts = 0;
        for (int i = 0; i < count; i++)
            if (entries[i].standIn)
                lostParts |= (uint8_t)(1 << entries[i].ref.part);
    }
}

bool isLost(int part) { return lostParts >> part & 1; }

void beforePatch()
{
    if (waiting || !project_sounds::isPending())
        return;
    Live parts;
    (void)project_sounds::record(newFileManager.getFileSystem(), cWorkspaceTwistedSoundsFilePath, parts, work());
}

void beforeSave()
{
    if (waiting || !settled() || project_engines::generation() != seen)
        return; // the project's own record is still the right one
    Live parts;
    wantRecord = !project_sounds::record(newFileManager.getFileSystem(), cWorkspaceTwistedSoundsFilePath, parts, work());
}

bool keep(const char* file)
{
    if (waiting || !settled() || project_engines::generation() != seen)
        return false;
    Live parts;
    FileSystem* const fs = newFileManager.getFileSystem();
    return project_sounds::record(fs, cWorkspaceTwistedSoundsFilePath, parts, work()) && project_sounds::copy(fs, cWorkspaceTwistedSoundsFilePath, file, false);
}

void restored(int part, const char* file)
{
    struct One : Live
    {
        int only;
        bool read(int p, int& type, float* value, bool* set, int& count) override { return p == only && Live::read(p, type, value, set, count); }
    } one;
    one.only = part;
    const auto r = project_sounds::put(newFileManager.getFileSystem(), file, one, work());
    if (r.lost > 0)
        mtPopups.show(0, "A wavetable of this sound is missing", "File Manager: Check Project");
    wantRecord = true;
}

bool projectOnly(int part)
{
    const polysynth::Patch& patch = newFileManager.getSynth()->getPatch(part);
    return project_engines::playsKept(patch.getMetadata().instrumentTypeId, patch.getParamValue(0).value_or(0));
}
} // namespace project_sounds_service
#endif
