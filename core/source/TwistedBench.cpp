// Twisted: benchmark project builder and runner (see TwistedBench.h)
#include "TwistedBench.h"

#ifdef TWISTED_PERF

#include "Platform.h"
#include "Profiler.h"
#include "Tracker.h"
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
#include <stdlib.h>
#include <string.h>

#ifdef PLATFORM_IMX
#include <cr_section_macros.h>
// Twisted: nothing of this in DTC, whose free space is the stack's margin
#define TW_BENCH_BSS __BSS(EXTERNAL_RAM)
#else
#define TW_BENCH_BSS
#endif

namespace
{

constexpr const char* kRunPath = "/PerfBench/RUN.txt";
constexpr const char* kSmokePath = "/PerfBench/SMOKE.txt";
constexpr const char* kSmokePassedPath = "/PerfBench/SMOKE_PASSED.txt";
constexpr const char* kSmokeFailedPath = "/PerfBench/SMOKE_FAILED.txt";
constexpr const char* kStatePath = "/PerfBench/STATE.txt";
constexpr const char* kLogPath = "/PerfBench/RunLog.txt";
constexpr const char* kSamplesPath = "/PerfBench/Samples";
// Every project the runner writes goes here and nowhere else. The folder must either
// not exist yet or carry the marker file below, so a folder the owner made is never
// written to. Nothing outside it and /PerfBench is created, changed or deleted.
constexpr const char* kProjectsPath = "Projects/PerfBench";
constexpr const char* kMarkerPath = "Projects/PerfBench/TWISTED_BENCH_FOLDER.txt";
constexpr const char* kPerfPath = "/TwistedPerf.txt";
constexpr const char* kCrashPath = "/TwistedCrash.txt";
#if defined(PLATFORM_IMX) && !defined(TRACKER_MINI)
// The known-good recovery firmware must be on the card, intact, before anything runs
constexpr const char* kRecoveryPath = "/Firmware/TrackerPlus_Twisted_1.20.1.ptf";
constexpr const char* kRecoverySha =
  "3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da";
#else
constexpr const char* kRecoveryPath = nullptr; // package is for the Tracker+ only
constexpr const char* kRecoverySha = "";
#endif
constexpr uint32_t kStartDelayMs = 20000;  // let the start-up project load settle
constexpr uint32_t kSettleMs = 4000;       // after a project opens, before play
constexpr uint32_t kAfterStopMs = 8000;    // report written, before the next step
constexpr uint32_t kOpTimeoutMs = 600000;  // one file operation (a 60 s stereo import is long)
constexpr uint32_t kFlushTimeoutMs = 60000;
constexpr int kMaxRestarts = 2;            // unexpected restarts before the runner gives up
constexpr uint8_t kTempo = 170;
constexpr uint8_t kSteps = 64;

struct SampleUse
{
    const char* file; // without .wav
    uint8_t slot;
    bool stream;
};

struct TrackUse
{
    uint8_t instrument; // sample slot, or kSynth + part
    int8_t note;
    uint8_t every; // a note on every Nth step; 0 = only on the first step
};

constexpr uint8_t kSynth = 200; // TrackUse::instrument >= kSynth: synth part (instrument - kSynth)

struct ProjectSpec
{
    const char* name;
    SampleUse samples[8];
    uint8_t sampleCount;
    int8_t synthType[3]; // index into Synth::kSynthTypes, -1 = untouched
    uint8_t synthVoices;
    TrackUse tracks[8];
    uint8_t trackCount;
    uint8_t sends; // reverb and delay send for every sample instrument (0 = none)
};

// Synth::kSynthTypes order: 0 simple analog, 1 fat analog, 2 VA, 3 FM (stock), 4 drum,
// 5 shaping, 6 chiptune, 7 REESE, 8 CRAFTY, 9 SUB, 10 JUNO, 11 DX7

#define STEREO8                                                                                    \
    {{"R_STEREO_01", 0, false}, {"R_STEREO_02", 1, false}, {"R_STEREO_03", 2, false},              \
     {"R_STEREO_04", 3, false}, {"R_STEREO_05", 4, false}, {"R_STEREO_06", 5, false},              \
     {"R_STEREO_07", 6, false}, {"R_STEREO_08", 7, false}}
#define STREAM8                                                                                    \
    {{"S_STEREO_01", 0, true}, {"S_STEREO_02", 1, true}, {"S_STEREO_03", 2, true},                 \
     {"S_STEREO_04", 3, true}, {"S_STEREO_05", 4, true}, {"S_STEREO_06", 5, true},                 \
     {"S_STEREO_07", 6, true}, {"S_STEREO_08", 7, true}}
#define TRACKS8(every)                                                                             \
    {{0, 60, every}, {1, 60, every}, {2, 60, every}, {3, 60, every},                              \
     {4, 60, every}, {5, 60, every}, {6, 60, every}, {7, 60, every}}
#define CHORD(part)                                                                                \
    {{kSynth + part, 60, 4}, {kSynth + part, 64, 4}, {kSynth + part, 67, 4}, {kSynth + part, 71, 4}}
#define ENGINE(name, idx)                                                                          \
    {name, {}, 0, {idx, -1, -1}, 8, CHORD(0), 4, 0}

const ProjectSpec kProjects[] = {
  {"PB01", {}, 0, {-1, -1, -1}, 0, {}, 0, 0},
  {"PB02",
   {{"R_MONO_01", 0, false}, {"R_MONO_02", 1, false}, {"R_MONO_03", 2, false}, {"R_MONO_04", 3, false}},
   4, {-1, -1, -1}, 0,
   {{0, 60, 4}, {1, 60, 4}, {2, 60, 4}, {3, 60, 4}}, 4, 0},
  {"PB03", STEREO8, 8, {-1, -1, -1}, 0, TRACKS8(1), 8, 0},
  {"PB04", STEREO8, 8, {-1, -1, -1}, 0, TRACKS8(1), 8, 50},
  {"PB05", {}, 0, {8, -1, -1}, 8, CHORD(0), 4, 0},
  {"PB06", {}, 0, {9, 10, 8}, 4,
   {{kSynth + 0, 48, 4}, {kSynth + 0, 55, 4}, {kSynth + 1, 60, 4}, {kSynth + 1, 64, 4},
    {kSynth + 2, 67, 4}, {kSynth + 2, 71, 4}}, 6, 0},
  {"PB07", STREAM8, 8, {-1, -1, -1}, 0, TRACKS8(0), 8, 0},
  {"PB08", STREAM8, 8, {-1, -1, -1}, 0, TRACKS8(2), 8, 0},
  {"PL01", {{"S_SINE_1K", 0, true}}, 1, {-1, -1, -1}, 0, {{0, 60, 0}}, 1, 0},
  ENGINE("PE01", 0), ENGINE("PE02", 1), ENGINE("PE03", 2), ENGINE("PE04", 3),
  ENGINE("PE05", 4), ENGINE("PE06", 5), ENGINE("PE07", 6), ENGINE("PE08", 7),
  ENGINE("PE09", 8), ENGINE("PE10", 9), ENGINE("PE11", 10), ENGINE("PE12", 11),
};
constexpr int kProjectCount = sizeof(kProjects) / sizeof(kProjects[0]);

struct RunPlan
{
    char id[8];        // B03, E05, L01
    char project[8];   // PB03, PE05, PL01
    uint8_t runs;
    uint16_t seconds;
    bool idle;         // B01: measured stopped
};

constexpr int kMaxRuns = 40;
TW_BENCH_BSS RunPlan plan[kMaxRuns];
int planCount = 0;

// Full plan, used when RUN.txt has no plan lines. About 70 minutes.
const char* const kDefaultPlan = "B01 1 110\n"
                                 "B02 3 120\nB03 3 120\nB04 3 120\nB05 3 120\nB06 3 120\n"
                                 "B07 3 180\nB08 3 120\n"
                                 "E01 1 60\nE02 1 60\nE03 1 60\nE04 1 60\nE05 1 60\nE06 1 60\n"
                                 "E07 1 60\nE08 1 60\nE09 1 60\nE10 1 60\nE11 1 60\nE12 1 60\n"
                                 "L01 1 60\n";
// Smoke test (SMOKE.txt): resident samples, the heaviest synth, one SD stream. About
// 3 minutes with the project builds. It has to pass before the full plan may run.
const char* const kSmokePlan = "B02 1 20\nB05 1 20\nL01 1 20\n";

enum class State : uint8_t
{
    kWaitBoot,
    kOff,
    kVerifyRecovery,
    kBuildNext,
    kNewWait,
    kImportNext,
    kImportWait,
    kSaveWait,
    kRunNext,
    kOpenWait,
    kSettle,
    kPlaying,
    kIdleMeasuring,
    kAfterStop,
    kFlush,
    kRestoreWait,
    kFinal,
};

enum class Ending : uint8_t
{
    kFinished,
    kCancelled,
    kStopped, // too many unexpected restarts
};

State state = State::kWaitBoot;
Ending ending = Ending::kFinished;
bool smokeMode = false;
bool rebuild = false;
bool resumed = false;
bool cancelRequested = false;
int buildIdx = 0;
int importIdx = 0;
int runIdx = 0;
int runRep = 0;
int restarts = 0;
uint32_t stepStartMs = 0;
uint32_t lastPopupMs = 0;
uint32_t okProjects = 0, failedProjects = 0, runsDone = 0, runsFailed = 0;
TW_BENCH_BSS Profiler::ReportTelemetry telemetryAtStart;
TW_BENCH_BSS char logLine[200];
TW_BENCH_BSS char popupLine[48];
TW_BENCH_BSS char finalLine1[48];
TW_BENCH_BSS char finalLine2[48];
TW_BENCH_BSS char origPath[PATCH_SIZE];
TW_BENCH_BSS char origName[PROJECT_NAME_SIZE];
TW_BENCH_BSS char stateText[512];
TW_BENCH_BSS uint8_t hashBuffer[8192];
TW_BENCH_BSS TwSha256 hasher;
FileSystem::FileHandle hashFile{};

uint32_t nowMs()
{
    Platform* p = Tracker::getInstance()->getPlatform();
    return (p != nullptr && p->getTimer() != nullptr) ? p->getTimer()->millis() : 0;
}

FileSystem* fsys()
{
    Platform* p = Tracker::getInstance()->getPlatform();
    return p != nullptr ? p->getFileSystem() : nullptr;
}

bool writeWholeFile(const char* path, const char* text)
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
    return ok;
}

void logText(const char* text)
{
    FileSystem* fs = fsys();
    if (fs == nullptr)
        return;
    auto [isOpen, fh] = fs->openFile(kLogPath, fs->exists(kLogPath)
                                                 ? FileSystem::FileOpenMode::kWriteAppend
                                                 : FileSystem::FileOpenMode::kWriteCreateNew);
    if (isOpen)
    {
        fs->writeFile(text, strlen(text), fh);
        fs->writeFile("\r\n", 2, fh);
        fs->closeFile(fh);
    }
}

void say(const char* line1, const char* line2)
{
    mtPopups.show(0, line1, line2);
    lastPopupMs = nowMs();
}

// 0 = still busy, 1 = finished, -1 = failed (error status or timeout)
int opResult()
{
    const uint8_t st = newFileManager.getStatus();
    if (newFileManager.getCurrentOperation() != fmNoOperation || (st > fmIdle && st < fmLoadEnd))
    {
        return (nowMs() - stepStartMs > kOpTimeoutMs) ? -1 : 0;
    }
    const bool failed = st >= fmError;
    newFileManager.clearStatus(); // we read it before the interface does
    return failed ? -1 : 1;
}

bool fileIdle()
{
    return newFileManager.getCurrentOperation() == fmNoOperation &&
           newFileManager.getStatus() == fmIdle;
}

const ProjectSpec* findProject(const char* name)
{
    for (const ProjectSpec& p : kProjects)
    {
        if (strcmp(p.name, name) == 0)
            return &p;
    }
    return nullptr;
}

void addPlan(const char* id, int runs, int seconds)
{
    if (planCount >= kMaxRuns || runs <= 0 || seconds <= 0)
        return;
    RunPlan& r = plan[planCount];
    snprintf(r.id, sizeof(r.id), "%s", id);
    r.runs = (uint8_t)(runs > 9 ? 9 : runs);
    r.seconds = (uint16_t)(seconds > 3600 ? 3600 : seconds);
    r.idle = strcmp(id, "B01") == 0;
    // B0n -> PB0n, E0n -> PE0n, L0n -> PL0n
    snprintf(r.project, sizeof(r.project), "P%s", id);
    if (findProject(r.project) != nullptr)
        planCount++;
}

void parsePlan(const char* text)
{
    planCount = 0;
    const char* p = text;
    while (*p != 0)
    {
        char line[64];
        int n = 0;
        while (*p != 0 && *p != '\n' && n < (int)sizeof(line) - 1)
            line[n++] = *p++;
        line[n] = 0;
        while (*p != 0 && *p != '\n')
            p++;
        if (*p == '\n')
            p++;
        if (line[0] == '#' || line[0] == 0 || line[0] == '\r')
            continue;
        if (strncmp(line, "REBUILD", 7) == 0)
        {
            rebuild = true;
            continue;
        }
        char id[8] = {0};
        int runs = 0, seconds = 0;
        if (sscanf(line, "%7s %d %d", id, &runs, &seconds) == 3)
            addPlan(id, runs, seconds);
    }
}

bool readText(const char* path, char* text, size_t cap)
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
    return true;
}

const char* triggerPath()
{
    return smokeMode ? kSmokePath : kRunPath;
}

// Which mode, and its plan. The smoke test goes first whenever SMOKE.txt is there.
bool readTrigger()
{
    FileSystem* fs = fsys();
    if (fs == nullptr || !fs->isSdCardInserted())
        return false;
    static TW_BENCH_BSS char text[1024];
    if (fs->exists(kSmokePath))
    {
        smokeMode = true;
        parsePlan(kSmokePlan);
        return planCount > 0;
    }
    if (!fs->exists(kRunPath))
        return false;
    smokeMode = false;
    readText(kRunPath, text, sizeof(text));
    parsePlan(text);
    if (planCount == 0)
        parsePlan(kDefaultPlan);
    return planCount > 0;
}

// ---- state kept on the card, so an unexpected restart is noticed and not repeated ----
void saveState(const char* phase)
{
    snprintf(stateText, sizeof(stateText),
             "phase %s\r\nidx %d\r\nrep %d\r\nrestarts %d\r\nok %lu %lu %lu %lu\r\n"
             "orig_path %s\r\norig_name %s\r\n",
             phase, runIdx, runRep, restarts, (unsigned long)okProjects,
             (unsigned long)failedProjects, (unsigned long)runsDone, (unsigned long)runsFailed,
             origPath, origName);
    writeWholeFile(kStatePath, stateText);
}

const char* stateField(const char* key)
{
    static TW_BENCH_BSS char value[PATCH_SIZE];
    value[0] = 0;
    const size_t keyLen = strlen(key);
    const char* p = stateText;
    while (*p != 0)
    {
        if (strncmp(p, key, keyLen) == 0 && p[keyLen] == ' ')
        {
            p += keyLen + 1;
            size_t n = 0;
            while (*p != 0 && *p != '\r' && *p != '\n' && n < sizeof(value) - 1)
                value[n++] = *p++;
            value[n] = 0;
            return value;
        }
        while (*p != 0 && *p != '\n')
            p++;
        if (*p == '\n')
            p++;
    }
    return value;
}

// True if the last power-on left the runner in the middle of its work
bool loadState(char* phase, size_t phaseCap)
{
    if (!readText(kStatePath, stateText, sizeof(stateText)))
        return false;
    snprintf(phase, phaseCap, "%s", stateField("phase"));
    runIdx = atoi(stateField("idx"));
    runRep = atoi(stateField("rep"));
    restarts = atoi(stateField("restarts"));
    unsigned long a = 0, b = 0, c = 0, d = 0;
    sscanf(stateField("ok"), "%lu %lu %lu %lu", &a, &b, &c, &d);
    okProjects = a;
    failedProjects = b;
    runsDone = c;
    runsFailed = d;
    snprintf(origPath, sizeof(origPath), "%s", stateField("orig_path"));
    snprintf(origName, sizeof(origName), "%s", stateField("orig_name"));
    return phase[0] != 0;
}

bool sampleExists(const char* name)
{
    char path[96];
    snprintf(path, sizeof(path), "%s/%s.wav", kSamplesPath, name);
    return fsys()->exists(path);
}

// Synth parts, pattern, tempo and sends, on the freshly created project
void setUpProject(const ProjectSpec& spec)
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
        const TrackUse& use = spec.tracks[t];
        const uint8_t instrument = use.instrument >= kSynth
                                     ? (uint8_t)(SYNTH_INSTRUMENTS_START_IDX + (use.instrument - kSynth))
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

void fail(const char* what)
{
    snprintf(logLine, sizeof(logLine), "FAILED: %s", what);
    logText(logLine);
}

// The runner's own project is saved: nothing is "unsaved", exactly as after a save
// from the Project screen
void markProjectClean()
{
    mtProject.values.projectNotSavedFlag = 0;
    newFileManager.clearChangeFlags();
}

void refuse(const char* popup2, const char* log)
{
    say("Benchmark not started", popup2);
    logText(log);
    state = State::kOff;
}

// Our folder and its marker, made only once every start check has passed
void claimFolder()
{
    FileSystem* fs = fsys();
    fs->mkdir(0, kProjectsPath, true);
    if (!fs->exists(kMarkerPath))
        writeWholeFile(kMarkerPath, "Made by the Twisted benchmark runner. Projects in this "
                                    "folder are rebuilt and overwritten by it.\r\n");
}

void beginEnding(Ending how)
{
    ending = how;
    if (sequencer.isPlay())
        sequencer.stop();
    stepStartMs = nowMs();
    state = State::kFlush;
}

// The owner pressing Play / Stop is the cancel signal: the transport is then not in
// the state the runner put it in
bool transportChangedByOwner()
{
    const bool playing = sequencer.isPlay();
    return state == State::kPlaying ? !playing : playing;
}

void finalMessages()
{
    const Profiler::ReportTelemetry& t = Profiler::getInstance()->telemetry();
    const uint32_t dropped = t.reportsDropped - telemetryAtStart.reportsDropped;
    const uint32_t lost = t.reportsLost - telemetryAtStart.reportsLost;
    const uint32_t written = t.reportsWritten - telemetryAtStart.reportsWritten;
    const int pending = Profiler::getInstance()->pendingReports();
    FileSystem* fs = fsys();
    const unsigned long perfBytes = fs->exists(kPerfPath) ? (unsigned long)fs->getFileSize(kPerfPath) : 0;
    snprintf(logLine, sizeof(logLine),
             "end: projects ok %lu failed %lu; runs ok %lu failed %lu; reports written %lu dropped "
             "%lu lost %lu pending %d; TwistedPerf.txt %lu bytes; restarts %d",
             (unsigned long)okProjects, (unsigned long)failedProjects, (unsigned long)runsDone,
             (unsigned long)runsFailed, (unsigned long)written, (unsigned long)dropped,
             (unsigned long)lost, pending, perfBytes, restarts);
    logText(logLine);

    const bool clean = failedProjects == 0 && runsFailed == 0 && dropped == 0 && lost == 0 &&
                       pending == 0 && restarts == 0 && runsDone > 0;
    // The trigger file is renamed, so the same test does not start again by itself
    const char* target = nullptr;
    if (ending == Ending::kCancelled)
    {
        target = smokeMode ? "/PerfBench/SMOKE_CANCELLED.txt" : "/PerfBench/RUN_CANCELLED.txt";
        snprintf(finalLine1, sizeof(finalLine1), "Benchmark cancelled");
    }
    else if (ending == Ending::kStopped)
    {
        target = smokeMode ? kSmokeFailedPath : "/PerfBench/RUN_STOPPED.txt";
        snprintf(finalLine1, sizeof(finalLine1), "Stopped: Tracker restarted %d times", restarts);
    }
    else if (smokeMode)
    {
        target = clean ? kSmokePassedPath : kSmokeFailedPath;
        snprintf(finalLine1, sizeof(finalLine1), "%s", clean ? "Smoke test PASSED" : "Smoke test FAILED");
    }
    else
    {
        target = "/PerfBench/DONE.txt";
        snprintf(finalLine1, sizeof(finalLine1), "%s", clean ? "Benchmarks finished" : "Finished with problems");
    }
    if (fs->exists(target))
        fs->remove(target);
    fs->rename(triggerPath(), target);
    if (fs->exists(kStatePath))
        fs->remove(kStatePath);
    snprintf(logLine, sizeof(logLine), "%s; results saved; safe to switch off", finalLine1);
    logText(logLine);
    if (smokeMode && clean && ending == Ending::kFinished && fs->exists(kRunPath))
        snprintf(finalLine2, sizeof(finalLine2), "Saved. Switch OFF, then ON = full run");
    else
        snprintf(finalLine2, sizeof(finalLine2), "Saved. Switch OFF, then take card");
}

} // namespace

void twistedBenchUpdate()
{
    const uint32_t now = nowMs();

    // Cancel: honoured at the next point where no file operation is running
    if (state > State::kVerifyRecovery && state < State::kFlush && !cancelRequested &&
        transportChangedByOwner())
    {
        cancelRequested = true;
        logText("cancel requested (Play/Stop pressed)");
        say("Cancelling benchmark...", "Wait for: Switch OFF");
    }
    if (cancelRequested && state > State::kVerifyRecovery && state < State::kFlush && fileIdle() &&
        state != State::kNewWait && state != State::kImportWait && state != State::kSaveWait &&
        state != State::kOpenWait)
    {
        beginEnding(Ending::kCancelled);
        return;
    }

    switch (state)
    {
        case State::kOff: return;

        case State::kFinal:
        {
            if (now - lastPopupMs > 5000u)
                say(finalLine1, finalLine2); // stays up until the Tracker is switched off
            return;
        }

        case State::kWaitBoot:
        {
            if (now < kStartDelayMs || !fileIdle())
                return;
            if (!readTrigger())
            {
                state = State::kOff;
                return;
            }
            FileSystem* fs = fsys();
            if (!smokeMode && fs->exists(kSmokeFailedPath))
            {
                refuse("Smoke test failed: see RunLog", "not started: SMOKE_FAILED.txt is present");
                return;
            }
            if (!smokeMode && !fs->exists(kSmokePassedPath))
            {
                refuse("Run the smoke test first", "not started: no SMOKE_PASSED.txt (smoke test first)");
                return;
            }
            // The projects folder must be ours: absent, or carrying the marker
            if (fs->exists(kProjectsPath) && !fs->exists(kMarkerPath))
            {
                refuse("Projects/PerfBench is not ours",
                       "not started: Projects/PerfBench exists without the runner's marker file");
                return;
            }

            char phase[16] = {0};
            resumed = loadState(phase, sizeof(phase));
            if (resumed)
            {
                restarts++;
                snprintf(logLine, sizeof(logLine),
                         "UNEXPECTED RESTART %d during %s idx %d rep %d (%s); crash file %lu bytes",
                         restarts, phase, runIdx, runRep,
                         (strcmp(phase, "run") == 0 && runIdx < planCount) ? plan[runIdx].id : "-",
                         fs->exists(kCrashPath) ? (unsigned long)fs->getFileSize(kCrashPath) : 0ul);
                logText(logLine);
                telemetryAtStart = Profiler::getInstance()->telemetry();
                if (restarts > kMaxRestarts)
                {
                    beginEnding(Ending::kStopped);
                    return;
                }
                if (strcmp(phase, "run") == 0)
                {
                    // The run that was in progress is not repeated
                    runsFailed++;
                    runRep++;
                    if (runIdx < planCount && runRep >= plan[runIdx].runs)
                    {
                        runRep = 0;
                        runIdx++;
                    }
                }
                else if (strcmp(phase, "next") != 0)
                {
                    runIdx = 0; // restarted while building: the runs start from the top
                    runRep = 0;
                }
                rebuild = false; // keep what was built
                saveState("next"); // the restart count is on the card straight away
            }
            else
            {
                // Building replaces the workspace project: never over unsaved work
                if (newFileManager.isProjectChanged() || (mtProject.values.projectNotSavedFlag & 1))
                {
                    refuse("Save your project and restart",
                           "not started: the open project has unsaved changes");
                    return;
                }
                snprintf(origPath, sizeof(origPath), "%s", newFileManager.getCurrentProjectPath());
                snprintf(origName, sizeof(origName), "%s", newFileManager.getCurrentProjectName());
                runIdx = 0;
                runRep = 0;
                restarts = 0;
                telemetryAtStart = Profiler::getInstance()->telemetry();
            }
            snprintf(logLine, sizeof(logLine),
                     "start: %s, firmware v%d.%d.%d, %d plan lines%s; open project \"%s/%s\"",
                     smokeMode ? "SMOKE TEST" : "FULL RUN", FW_VER_MAJOR, FW_VER_MINOR, FW_VER_PATCH,
                     planCount, rebuild ? ", rebuild" : "", origPath, origName);
            logText(logLine);

            if (kRecoveryPath == nullptr || resumed)
            {
                if (kRecoveryPath == nullptr)
                    logText("recovery firmware check: not available for this product");
                claimFolder();
                if (!resumed)
                    saveState("build");
                state = State::kBuildNext;
                buildIdx = 0;
                return;
            }
            if (!fs->exists(kRecoveryPath))
            {
                refuse("Recovery firmware not on card", "not started: recovery firmware file is missing from /Firmware");
                return;
            }
            auto [isOpen, fh] = fs->openFile(kRecoveryPath, FileSystem::FileOpenMode::kRead);
            if (!isOpen)
            {
                refuse("Recovery firmware unreadable", "not started: recovery firmware file could not be opened");
                return;
            }
            hashFile = fh;
            hasher.reset();
            say("Benchmark", "Checking recovery firmware");
            state = State::kVerifyRecovery;
            return;
        }

        case State::kVerifyRecovery:
        {
            FileSystem* fs = fsys();
            const int32_t n = fs->readFile(hashBuffer, sizeof(hashBuffer), hashFile);
            if (n > 0)
            {
                hasher.update(hashBuffer, (size_t)n);
                return; // next piece on the next pass
            }
            fs->closeFile(hashFile);
            char hex[65];
            hasher.finishHex(hex);
            if (n < 0 || strcmp(hex, kRecoverySha) != 0)
            {
                snprintf(logLine, sizeof(logLine), "not started: recovery firmware SHA-256 is %s", hex);
                refuse("Recovery firmware is damaged", logLine);
                return;
            }
            logText("recovery firmware on the card: SHA-256 verified");
            claimFolder();
            saveState("build");
            buildIdx = 0;
            state = State::kBuildNext;
            return;
        }

        // ---- building ----------------------------------------------------------------
        case State::kBuildNext:
        {
            if (!fileIdle())
                return;
            // Next project that the plan uses and that is missing (or REBUILD)
            while (buildIdx < kProjectCount)
            {
                const ProjectSpec& spec = kProjects[buildIdx];
                bool used = false;
                for (int i = 0; i < planCount; i++)
                    used = used || strcmp(plan[i].project, spec.name) == 0;
                char path[32];
                snprintf(path, sizeof(path), "%s", kProjectsPath);
                char name[16];
                snprintf(name, sizeof(name), "%s", spec.name);
                if (used && (rebuild || !newFileManager.projectExist(path, name)))
                    break;
                buildIdx++;
            }
            if (buildIdx >= kProjectCount)
            {
                state = State::kRunNext;
                return;
            }
            const ProjectSpec& spec = kProjects[buildIdx];
            for (int i = 0; i < spec.sampleCount; i++)
            {
                if (!sampleExists(spec.samples[i].file))
                {
                    snprintf(logLine, sizeof(logLine), "%s: sample %s missing", spec.name,
                             spec.samples[i].file);
                    fail(logLine);
                    failedProjects++;
                    buildIdx++;
                    return;
                }
            }
            snprintf(popupLine, sizeof(popupLine), "Building %s  (PLAY = cancel)", spec.name);
            say(smokeMode ? "Smoke test" : "Benchmark", popupLine);
            newFileManager.createNewProjectInWorkspace();
            newFileManager.openProjectFromWorkspace();
            stepStartMs = now;
            state = State::kNewWait;
            return;
        }

        case State::kNewWait:
        {
            const int r = opResult();
            if (r == 0)
                return;
            if (r < 0)
            {
                fail(kProjects[buildIdx].name);
                failedProjects++;
                buildIdx++;
                state = State::kBuildNext;
                return;
            }
            importIdx = 0;
            state = State::kImportNext;
            return;
        }

        case State::kImportNext:
        {
            if (!fileIdle())
                return;
            const ProjectSpec& spec = kProjects[buildIdx];
            if (importIdx >= spec.sampleCount)
            {
                setUpProject(spec);
                char path[32];
                char name[16];
                snprintf(path, sizeof(path), "%s", kProjectsPath);
                snprintf(name, sizeof(name), "%s", spec.name);
                if (!newFileManager.saveProject(path, name))
                {
                    fail("save did not start");
                    failedProjects++;
                    buildIdx++;
                    state = State::kBuildNext;
                    return;
                }
                stepStartMs = now;
                state = State::kSaveWait;
                return;
            }
            const SampleUse& s = spec.samples[importIdx];
            char path[32];
            char name[24];
            snprintf(path, sizeof(path), "%s", kSamplesPath);
            snprintf(name, sizeof(name), "%s", s.file);
            const auto mode = s.stream ? FileManagerOperation::SampleLoadMode::kStream
                                       : FileManagerOperation::SampleLoadMode::kRam;
            if (!newFileManager.importSampleToProject(path, name, s.slot, mode))
            {
                snprintf(logLine, sizeof(logLine), "%s: import of %s did not start", spec.name, s.file);
                fail(logLine);
                failedProjects++;
                buildIdx++;
                state = State::kBuildNext;
                return;
            }
            stepStartMs = now;
            state = State::kImportWait;
            return;
        }

        case State::kImportWait:
        {
            const int r = opResult();
            if (r == 0)
                return;
            if (r < 0)
            {
                snprintf(logLine, sizeof(logLine), "%s: import %d failed", kProjects[buildIdx].name,
                         importIdx);
                fail(logLine);
                failedProjects++;
                buildIdx++;
                state = State::kBuildNext;
                return;
            }
            importIdx++;
            state = State::kImportNext;
            return;
        }

        case State::kSaveWait:
        {
            const int r = opResult();
            if (r == 0)
                return;
            markProjectClean();
            snprintf(logLine, sizeof(logLine), "built %s: %s", kProjects[buildIdx].name,
                     r > 0 ? "ok" : "FAILED");
            logText(logLine);
            (r > 0 ? okProjects : failedProjects)++;
            buildIdx++;
            state = State::kBuildNext;
            return;
        }

        // ---- running -----------------------------------------------------------------
        case State::kRunNext:
        {
            if (!fileIdle())
                return;
            if (runIdx >= planCount)
            {
                beginEnding(Ending::kFinished);
                return;
            }
            const RunPlan& r = plan[runIdx];
            if (runRep == 0 || resumed)
            {
                resumed = false;
                char path[32];
                char name[16];
                snprintf(path, sizeof(path), "%s", kProjectsPath);
                snprintf(name, sizeof(name), "%s", r.project);
                if (!newFileManager.projectExist(path, name) || !newFileManager.openProject(path, name))
                {
                    snprintf(logLine, sizeof(logLine), "%s: could not open %s", r.id, r.project);
                    fail(logLine);
                    runsFailed += r.runs - runRep;
                    runIdx++;
                    runRep = 0;
                    return;
                }
                stepStartMs = now;
                state = State::kOpenWait;
                return;
            }
            stepStartMs = now;
            state = State::kSettle;
            return;
        }

        case State::kOpenWait:
        {
            const int r = opResult();
            if (r == 0)
                return;
            if (r < 0)
            {
                snprintf(logLine, sizeof(logLine), "%s: opening failed", plan[runIdx].id);
                fail(logLine);
                runsFailed += plan[runIdx].runs - runRep;
                runIdx++;
                runRep = 0;
                state = State::kRunNext;
                return;
            }
            markProjectClean();
            stepStartMs = now;
            state = State::kSettle;
            return;
        }

        case State::kSettle:
        {
            if (now - stepStartMs < kSettleMs || !fileIdle())
                return;
            const RunPlan& r = plan[runIdx];
            saveState("run"); // on the card before the run starts
            char label[32];
            snprintf(label, sizeof(label), "%s run %d/%d %s", r.id, runRep + 1, r.runs, r.project);
            Profiler::getInstance()->setRunLabel(label);
            snprintf(popupLine, sizeof(popupLine), "%s run %d/%d %ds (PLAY = cancel)", r.id,
                     runRep + 1, r.runs, r.seconds);
            say(smokeMode ? "Smoke test - do not touch" : "Benchmark - do not touch", popupLine);
            if (r.idle)
            {
                Profiler::getInstance()->markBoundary("bench-idle-start");
                state = State::kIdleMeasuring;
            }
            else
            {
                sequencer.playPattern();
                state = State::kPlaying;
            }
            stepStartMs = now;
            return;
        }

        case State::kPlaying:
        case State::kIdleMeasuring:
        {
            const RunPlan& r = plan[runIdx];
            if (now - stepStartMs < (uint32_t)r.seconds * 1000u)
                return;
            if (state == State::kPlaying)
                sequencer.stop();
            else
                Profiler::getInstance()->markBoundary("bench-idle-end");
            stepStartMs = now;
            state = State::kAfterStop;
            return;
        }

        case State::kAfterStop:
        {
            // The run's report has to be on the card before the next run starts
            const bool flushed = Profiler::getInstance()->pendingReports() == 0;
            if (now - stepStartMs < kAfterStopMs || !fileIdle() ||
                (!flushed && now - stepStartMs < kFlushTimeoutMs))
                return;
            const RunPlan& r = plan[runIdx];
            snprintf(logLine, sizeof(logLine), "ran %s %d/%d (%ds, %s)%s", r.id, runRep + 1, r.runs,
                     r.seconds, r.project, flushed ? "" : " REPORT NOT WRITTEN");
            logText(logLine);
            (flushed ? runsDone : runsFailed)++;
            runRep++;
            if (runRep >= r.runs)
            {
                runRep = 0;
                runIdx++;
            }
            state = State::kRunNext;
            return;
        }

        // ---- ending: flush, give the owner's project back, say so --------------------
        case State::kFlush:
        {
            if (sequencer.isPlay())
                sequencer.stop();
            const bool flushed = Profiler::getInstance()->pendingReports() == 0;
            if (!fileIdle() || (!flushed && now - stepStartMs < kFlushTimeoutMs))
                return;
            // Reopen the project that was open before the test, if it is a saved one
            if (origName[0] != 0 && newFileManager.projectExist(origPath, origName) &&
                newFileManager.openProject(origPath, origName))
            {
                stepStartMs = now;
                state = State::kRestoreWait;
                return;
            }
            logText("owner project not reopened (it had no saved copy); open it from Project > Open");
            finalMessages();
            state = State::kFinal;
            return;
        }

        case State::kRestoreWait:
        {
            const int r = opResult();
            if (r == 0)
                return;
            if (r > 0)
                markProjectClean();
            snprintf(logLine, sizeof(logLine), "owner project \"%s/%s\" reopened: %s", origPath,
                     origName, r > 0 ? "ok" : "FAILED (open it from Project > Open)");
            logText(logLine);
            finalMessages();
            state = State::kFinal;
            return;
        }
    }
}

#endif // TWISTED_PERF
