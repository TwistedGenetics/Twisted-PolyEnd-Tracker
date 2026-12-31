#include "ProjectSoundsService.h"
#ifdef FEATURE_SYNTH

#include "Synth.h"
#include "Tracker.h"
#include "core/interfacePopups.h"
#include "engines/CraftySynthVoice.h"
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
uint32_t seen = 0;        // project_engines::generation() at that time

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
    waiting = true;
    project_engines::forgetKept();
}
void changed() { wantRecord = true; }

void service()
{
    if (!settled())
        return;
    const uint32_t now = project_engines::generation();
    Live parts;
    if (waiting || now != seen)
    {
        seen = now;
        waiting = false;
        const auto r = project_sounds::put(newFileManager.getFileSystem(), cWorkspaceTwistedSoundsFilePath, parts, work());
        wantRecord = true;
        if (r.lost > 0)
        {
            static char text[40];
            snprintf(text, sizeof(text), "%d of the project's sounds %s missing", r.lost, r.lost == 1 ? "is" : "are");
            mtPopups.show(0, text, "File Manager: Check Project");
        }
    }
    else if (wantRecord && !sequencer.isPlay()) // it reads and writes the card
    {
        wantRecord = false;
        (void)project_sounds::record(newFileManager.getFileSystem(), cWorkspaceTwistedSoundsFilePath, parts, work());
    }
}

void beforeSave()
{
    if (waiting || !settled() || project_engines::generation() != seen)
        return; // the project's own record is still the right one
    Live parts;
    wantRecord = !project_sounds::record(newFileManager.getFileSystem(), cWorkspaceTwistedSoundsFilePath, parts, work());
}

bool projectOnly(int part)
{
    const polysynth::Patch& patch = newFileManager.getSynth()->getPatch(part);
    return project_engines::playsKept(patch.getMetadata().instrumentTypeId, patch.getParamValue(0).value_or(0));
}
} // namespace project_sounds_service
#endif
