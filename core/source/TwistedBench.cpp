// Twisted: benchmark project builder and runner (see TwistedBench.h)
#include "TwistedBench.h"

#ifdef TWISTED_PERF

#include "Platform.h"
#include "Profiler.h"
#include "Tracker.h"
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

constexpr const char* kTriggerPath = "/PerfBench/RUN.txt";
constexpr const char* kDonePath = "/PerfBench/DONE.txt";
constexpr const char* kLogPath = "/PerfBench/RunLog.txt";
constexpr const char* kSamplesPath = "/PerfBench/Samples";
constexpr const char* kProjectsPath = "Projects/PerfBench";
constexpr uint32_t kStartDelayMs = 20000;  // let the start-up project load settle
constexpr uint32_t kSettleMs = 4000;       // after a project opens, before play
constexpr uint32_t kAfterStopMs = 8000;    // report written, before the next step
constexpr uint32_t kOpTimeoutMs = 600000;  // one file operation (a 60 s stereo import is long)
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

// Default plan, used when RUN.txt has no plan lines. About 70 minutes.
const char* const kDefaultPlan = "B01 1 110\n"
                                 "B02 3 120\nB03 3 120\nB04 3 120\nB05 3 120\nB06 3 120\n"
                                 "B07 3 180\nB08 3 120\n"
                                 "E01 1 60\nE02 1 60\nE03 1 60\nE04 1 60\nE05 1 60\nE06 1 60\n"
                                 "E07 1 60\nE08 1 60\nE09 1 60\nE10 1 60\nE11 1 60\nE12 1 60\n"
                                 "L01 1 60\n";

enum class State : uint8_t
{
    kWaitBoot,
    kOff,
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
    kDone,
};

State state = State::kWaitBoot;
bool rebuild = false;
int buildIdx = 0;
int importIdx = 0;
int runIdx = 0;
int runRep = 0;
uint32_t stepStartMs = 0;
uint32_t okProjects = 0, failedProjects = 0, runsDone = 0, runsFailed = 0;
TW_BENCH_BSS char logLine[160];
TW_BENCH_BSS char popupLine[48];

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

bool readTrigger()
{
    FileSystem* fs = fsys();
    if (fs == nullptr || !fs->isSdCardInserted() || !fs->exists(kTriggerPath))
        return false;
    static TW_BENCH_BSS char text[1024];
    text[0] = 0;
    auto [isOpen, fh] = fs->openFile(kTriggerPath, FileSystem::FileOpenMode::kRead);
    if (isOpen)
    {
        const int32_t n = fs->readFile(text, sizeof(text) - 1, fh);
        text[n > 0 ? n : 0] = 0;
        fs->closeFile(fh);
    }
    parsePlan(text);
    if (planCount == 0)
        parsePlan(kDefaultPlan);
    return planCount > 0;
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

void finish()
{
    snprintf(logLine, sizeof(logLine),
             "done: projects ok %lu failed %lu, runs ok %lu failed %lu",
             (unsigned long)okProjects, (unsigned long)failedProjects, (unsigned long)runsDone,
             (unsigned long)runsFailed);
    logText(logLine);
    FileSystem* fs = fsys();
    if (fs->exists(kDonePath))
        fs->remove(kDonePath);
    fs->rename(kTriggerPath, kDonePath);
    say("Benchmarks finished", "Copy TwistedPerf.txt + PerfBench");
    state = State::kDone;
}

void startBuildOrRuns()
{
    buildIdx = 0;
    state = State::kBuildNext;
}

} // namespace

void twistedBenchUpdate()
{
    const uint32_t now = nowMs();
    switch (state)
    {
        case State::kOff:
        case State::kDone: return;

        case State::kWaitBoot:
        {
            if (now < kStartDelayMs || !fileIdle())
                return;
            if (!readTrigger())
            {
                state = State::kOff;
                return;
            }
            // Building replaces the workspace project: never over unsaved work
            if (newFileManager.isProjectChanged() || (mtProject.values.projectNotSavedFlag & 1))
            {
                say("Benchmark not started", "Save your project and restart");
                logText("not started: the open project has unsaved changes");
                state = State::kOff;
                return;
            }
            fsys()->mkdir(0, "Projects/PerfBench", true);
            snprintf(logLine, sizeof(logLine), "start: firmware v%d.%d.%d, %d plan lines%s",
                     FW_VER_MAJOR, FW_VER_MINOR, FW_VER_PATCH, planCount,
                     rebuild ? ", rebuild" : "");
            logText(logLine);
            startBuildOrRuns();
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
                runIdx = 0;
                runRep = 0;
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
            snprintf(popupLine, sizeof(popupLine), "Building %s", spec.name);
            say("Benchmark", popupLine);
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
                finish();
                return;
            }
            const RunPlan& r = plan[runIdx];
            if (runRep == 0)
            {
                char path[32];
                char name[16];
                snprintf(path, sizeof(path), "%s", kProjectsPath);
                snprintf(name, sizeof(name), "%s", r.project);
                if (!newFileManager.openProject(path, name))
                {
                    snprintf(logLine, sizeof(logLine), "%s: could not open %s", r.id, r.project);
                    fail(logLine);
                    runsFailed += r.runs;
                    runIdx++;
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
                runsFailed += plan[runIdx].runs;
                runIdx++;
                runRep = 0;
                state = State::kRunNext;
                return;
            }
            stepStartMs = now;
            state = State::kSettle;
            return;
        }

        case State::kSettle:
        {
            if (now - stepStartMs < kSettleMs || !fileIdle())
                return;
            const RunPlan& r = plan[runIdx];
            char label[32];
            snprintf(label, sizeof(label), "%s run %d/%d %s", r.id, runRep + 1, r.runs, r.project);
            Profiler::getInstance()->setRunLabel(label);
            snprintf(popupLine, sizeof(popupLine), "%s run %d/%d (%ds)", r.id, runRep + 1, r.runs,
                     r.seconds);
            say("Benchmark running - do not touch", popupLine);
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
            if (now - stepStartMs < kAfterStopMs || !fileIdle())
                return;
            const RunPlan& r = plan[runIdx];
            snprintf(logLine, sizeof(logLine), "ran %s %d/%d (%ds, %s)", r.id, runRep + 1, r.runs,
                     r.seconds, r.project);
            logText(logLine);
            runsDone++;
            runRep++;
            if (runRep >= r.runs)
            {
                runRep = 0;
                runIdx++;
            }
            state = State::kRunNext;
            return;
        }
    }
}

#endif // TWISTED_PERF
