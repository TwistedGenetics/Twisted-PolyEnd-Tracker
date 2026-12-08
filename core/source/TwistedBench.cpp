// Twisted: benchmark project builder and runner (see TwistedBench.h)
#include "TwistedBench.h"

// TWISTED_NO_BENCH: profiling build without the benchmark runner (IR-013 minimal diagnostic build)
#if defined(TWISTED_PERF) && !defined(TWISTED_NO_BENCH)

#include "Platform.h"
#include "Profiler.h"
#include "Tracker.h"
#include "TwistedBenchCore.h"
#include "TwistedSha256.h"
#include "core/interfacePopups.h"
#include "fileManager.h"
#include "mtAudioEngine.h"
#include "mtSequencer.h"
#include "mtStructs.h"
#ifdef FEATURE_SYNTH
#include "Synth.h"
#endif
#include <stdio.h>
#include <new>
#include <stdlib.h>
#include <string.h>

#ifdef PLATFORM_IMX
#include <cr_section_macros.h>
// Twisted: nothing of this in DTC, whose free space is the stack's margin.
// IR-013: external RAM data must be NOINIT (never .bss or .data): the reset handler
// zeroes .bss before the SDRAM controller is set up. Cleared by hand on first use.
#define TW_BENCH_EXT_NOINIT __NOINIT(EXTERNAL_RAM)
#define TW_BENCH_OC_BSS     __BSS(SRAM_OC)
#else
#define TW_BENCH_EXT_NOINIT
#define TW_BENCH_OC_BSS
#endif

#ifndef FW_BUILD_TAG
#define FW_BUILD_TAG "unknown"
#endif

namespace
{

constexpr const char* kSamplesPath = "/PerfBench/Samples";
constexpr uint8_t kTempo = 170;
constexpr uint8_t kSteps = 64;

TW_BENCH_EXT_NOINIT uint8_t hashBuffer[8192];
// TwSha256 has a constructor. A static object of that type in external RAM would be constructed
// before main(), that is before the SDRAM controller is set up (IR-013). So only raw storage is
// static; the object is constructed in it on the runner's first update.
TW_BENCH_EXT_NOINIT alignas(TwSha256) uint8_t hasherStore[sizeof(TwSha256)];
TwSha256& hasher()
{
    return *reinterpret_cast<TwSha256*>(hasherStore);
}
TW_BENCH_EXT_NOINIT char tagText[48];

FileSystem* fsys()
{
    Platform* p = Tracker::getInstance()->getPlatform();
    return p != nullptr ? p->getFileSystem() : nullptr;
}

// The runner's view of this firmware and its card (see TwistedBenchCore.h)
class FirmwareHost final : public twbench::Host
{
  public:
    uint32_t nowMs() override
    {
        Platform* p = Tracker::getInstance()->getPlatform();
        return (p != nullptr && p->getTimer() != nullptr) ? p->getTimer()->millis() : 0;
    }
    void say(const char* line1, const char* line2) override { mtPopups.show(0, line1, line2); }
    const char* firmwareTag() override
    {
        snprintf(tagText, sizeof(tagText), "v%d.%d.%d %s", FW_VER_MAJOR, FW_VER_MINOR, FW_VER_PATCH,
                 FW_BUILD_TAG);
        return tagText;
    }

    bool cardPresent() override { return fsys() != nullptr && fsys()->isSdCardInserted(); }
    bool exists(const char* path) override { return fsys()->exists(path); }
    bool remove(const char* path) override { return fsys()->remove(path); }
    bool rename(const char* from, const char* to) override { return fsys()->rename(from, to); }
    bool makeDir(const char* path) override
    {
        fsys()->mkdir(0, path, true);
        return fsys()->exists(path);
    }
    uint32_t fileSize(const char* path) override { return (uint32_t)fsys()->getFileSize(path); }
    bool readText(const char* path, char* text, size_t cap) override
    {
        FileSystem* fs = fsys();
        text[0] = 0;
        if (!fs->exists(path))
            return false;
        auto [isOpen, fh] = fs->openFile(path, FileSystem::FileOpenMode::kRead);
        if (!isOpen)
            return false;
        const int32_t n = fs->readFile(text, cap - 1, fh);
        text[n > 0 ? n : 0] = 0;
        fs->closeFile(fh);
        return n >= 0;
    }
    bool writeText(const char* path, const char* text) override
    {
        FileSystem* fs = fsys();
        if (fs->exists(path))
            fs->remove(path);
        auto [isOpen, fh] = fs->openFile(path, FileSystem::FileOpenMode::kWriteCreateNew);
        if (!isOpen)
            return false;
        const size_t n = strlen(text);
        const bool ok = fs->writeFile(text, n, fh) == (int32_t)n;
        fs->closeFile(fh);
        return ok && fs->getFileSize(path) == n; // closeFile() reports nothing: check the size
    }
    bool appendLine(const char* path, const char* text) override
    {
        FileSystem* fs = fsys();
        const size_t before = fs->exists(path) ? fs->getFileSize(path) : 0;
        auto [isOpen, fh] = fs->openFile(path, before > 0 ? FileSystem::FileOpenMode::kWriteAppend
                                                          : FileSystem::FileOpenMode::kWriteCreateNew);
        if (!isOpen)
            return false;
        const size_t n = strlen(text);
        bool ok = fs->writeFile(text, n, fh) == (int32_t)n;
        ok = fs->writeFile("\r\n", 2, fh) == 2 && ok;
        fs->closeFile(fh);
        return ok && fs->getFileSize(path) == before + n + 2;
    }
    bool sampleExists(const char* name) override
    {
        char path[96];
        snprintf(path, sizeof(path), "%s/%s.wav", kSamplesPath, name);
        return fsys()->exists(path);
    }

#if defined(PLATFORM_IMX) && !defined(TRACKER_MINI)
    // The known-good recovery firmware must be on the card, intact, before anything runs
    const char* recoveryPath() override { return "/Firmware/TrackerPlus_Twisted_1.20.1.ptf"; }
    const char* recoverySha() override
    {
        return "3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da";
    }
#else
    const char* recoveryPath() override { return nullptr; } // the package is for the Tracker+
    const char* recoverySha() override { return ""; }
#endif
    bool hashBegin(const char* path) override
    {
        auto [isOpen, fh] = fsys()->openFile(path, FileSystem::FileOpenMode::kRead);
        if (!isOpen)
            return false;
        hashFile = fh;
        hasher().reset();
        return true;
    }
    int hashStep(char hexOut[65]) override
    {
        const int32_t n = fsys()->readFile(hashBuffer, sizeof(hashBuffer), hashFile);
        if (n > 0)
        {
            hasher().update(hashBuffer, (size_t)n);
            return 0;
        }
        fsys()->closeFile(hashFile);
        if (n < 0)
            return -1;
        hasher().finishHex(hexOut);
        return 1;
    }

    bool fileIdle() override
    {
        return newFileManager.getCurrentOperation() == fmNoOperation &&
               newFileManager.getStatus() == fmIdle;
    }
    int opResult() override
    {
        const uint8_t st = newFileManager.getStatus();
        if (newFileManager.getCurrentOperation() != fmNoOperation || (st > fmIdle && st < fmLoadEnd))
            return 0;
        const bool failed = st >= fmError;
        newFileManager.clearStatus(); // we read it before the interface does
        return failed ? -1 : 1;
    }
    bool projectUnsaved() override
    {
        return newFileManager.isProjectChanged() || (mtProject.values.projectNotSavedFlag & 1);
    }
    void currentProject(char* path, size_t pathCap, char* name, size_t nameCap) override
    {
        snprintf(path, pathCap, "%s", newFileManager.getCurrentProjectPath());
        snprintf(name, nameCap, "%s", newFileManager.getCurrentProjectName());
    }
    bool projectExists(const char* dir, const char* name) override
    {
        char d[PATCH_SIZE];
        char n[PROJECT_NAME_SIZE];
        snprintf(d, sizeof(d), "%s", dir);
        snprintf(n, sizeof(n), "%s", name);
        return newFileManager.projectExist(d, n);
    }
    void newProject() override
    {
        newFileManager.createNewProjectInWorkspace();
        newFileManager.openProjectFromWorkspace();
    }
    bool importSample(const char* name, uint8_t slot, bool stream) override
    {
        char d[32];
        char n[24];
        snprintf(d, sizeof(d), "%s", kSamplesPath);
        snprintf(n, sizeof(n), "%s", name);
        return newFileManager.importSampleToProject(
          d, n, slot,
          stream ? FileManagerOperation::SampleLoadMode::kStream
                 : FileManagerOperation::SampleLoadMode::kRam);
    }
    void applySpec(const twbench::ProjectSpec& spec) override;
    bool saveProject(const char* dir, const char* name) override
    {
        // The runner only ever saves into its own folder; this is the one save call
        if (strcmp(dir, twbench::kProjectsPath) != 0)
            return false;
        char d[32];
        char n[16];
        snprintf(d, sizeof(d), "%s", dir);
        snprintf(n, sizeof(n), "%s", name);
        return newFileManager.saveProject(d, n);
    }
    bool openProject(const char* dir, const char* name) override
    {
        char d[PATCH_SIZE];
        char n[PROJECT_NAME_SIZE];
        snprintf(d, sizeof(d), "%s", dir);
        snprintf(n, sizeof(n), "%s", name);
        return newFileManager.openProject(d, n);
    }
    // Nothing is "unsaved" after the runner's own save or open, as after a save from
    // the Project screen
    void markProjectClean() override
    {
        mtProject.values.projectNotSavedFlag = 0;
        newFileManager.clearChangeFlags();
    }

    bool isPlaying() override { return sequencer.isPlay(); }
    void play() override { sequencer.playPattern(); }
    void stop() override { sequencer.stop(); }

    void setRunLabel(const char* label) override { Profiler::getInstance()->setRunLabel(label); }
    void markBoundary(const char* reason) override { Profiler::getInstance()->markBoundary(reason); }
    int pendingReports() override { return Profiler::getInstance()->pendingReports(); }
    twbench::Telemetry telemetry() override
    {
        const Profiler::ReportTelemetry& t = Profiler::getInstance()->telemetry();
        return {t.reportsWritten, t.reportsDropped, t.reportsLost};
    }

  private:
    FileSystem::FileHandle hashFile{};
};

// Synth parts, pattern, tempo and sends, on the freshly created project
void FirmwareHost::applySpec(const twbench::ProjectSpec& spec)
{
    mtProject.values.globalTempo = kTempo;

#ifdef FEATURE_SYNTH
    Synth* synth = newFileManager.getSynth();
    for (int part = 0; part < 3 && synth != nullptr; part++)
    {
        const int8_t type = spec.synthType[part];
        if (type < 0 || type >= (int)Synth::kSynthTypes.size())
            continue;
        mtProject.values.synthPart[part].synthType = type;
        synth->setInstrumentType(part, Synth::kSynthTypes.at(type));
        int voices = spec.synthVoices;
        const int maxVoices = synth->getMaxVoiceCount(part);
        if (voices > maxVoices)
            voices = maxVoices;
        mtProject.values.synthPart[part].voiceCount = voices;
        synth->setVoiceCount(part, voices);
        synth->setPatchDirty(part);
        engine.refreshSynthInstrumentParams(mtProject.values.synthPart[part], part);
    }
#endif

    if (spec.sends > 0)
    {
        for (int i = 0; i < spec.sampleCount; i++)
        {
            const uint8_t slot = spec.samples[i].slot;
            mtProject.instrument[slot].reverbSend = spec.sends;
            mtProject.instrument[slot].delaySend = spec.sends;
            newFileManager.setInstrumentStructChanged(slot);
        }
    }

    Sequencer::strPattern* pattern = sequencer.getPatternToUI();
    for (int t = 0; t < Sequencer::TRACKS; t++)
    {
        pattern->track[t].length = kSteps - 1;
    }
    for (int t = 0; t < spec.trackCount && t < Sequencer::TRACKS; t++)
    {
        const twbench::TrackUse& use = spec.tracks[t];
        const uint8_t instrument =
          use.instrument >= twbench::kSynth
            ? (uint8_t)(SYNTH_INSTRUMENTS_START_IDX + (use.instrument - twbench::kSynth))
            : use.instrument;
        for (int s = 0; s < kSteps; s++)
        {
            const bool hit = use.every == 0 ? (s == 0) : (s % use.every == 0);
            if (!hit)
                continue;
            auto& step = pattern->track[t].step[s];
            step.note = use.note;
            step.instrument = instrument;
            step.volume = Sequencer::STEP_VELO_DEFAULT;
        }
    }
    newFileManager.setPatternStructChanged(mtProject.values.actualPattern);
    newFileManager.setProjectStructChanged();
}

FirmwareHost firmwareHost;
TW_BENCH_EXT_NOINIT twbench::Runner runner; // plain data; all zero = State::kWaitBoot
TW_BENCH_OC_BSS bool runnerReady;             // internal RAM .bss: zeroed by the reset handler

} // namespace

void twistedBenchUpdate()
{
    if (!runnerReady)
    {
        // first call, from the main loop: SDRAM is running by now
        memset(static_cast<void*>(&runner), 0, sizeof(runner));
        memset(tagText, 0, sizeof(tagText));
        new (hasherStore) TwSha256;
        runnerReady = true;
        runner.init(&firmwareHost);
    }
    runner.update();
}

#endif // TWISTED_PERF
