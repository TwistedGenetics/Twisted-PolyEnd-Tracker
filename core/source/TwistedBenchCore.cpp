// Twisted: benchmark runner logic (see TwistedBenchCore.h)
#if defined(TWISTED_PERF) || defined(TWISTED_BENCH_HOST_TEST)

#include "TwistedBenchCore.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace twbench
{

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
const int kProjectCount = sizeof(kProjects) / sizeof(kProjects[0]);

namespace
{
// Full plan, used when RUN.txt has no plan lines. About 70 minutes.
const char* const kDefaultPlan = "B01 1 110\n"
                                 "B02 3 120\nB03 3 120\nB04 3 120\nB05 3 120\nB06 3 120\n"
                                 "B07 3 180\nB08 3 120\n"
                                 "E01 1 60\nE02 1 60\nE03 1 60\nE04 1 60\nE05 1 60\nE06 1 60\n"
                                 "E07 1 60\nE08 1 60\nE09 1 60\nE10 1 60\nE11 1 60\nE12 1 60\n"
                                 "L01 1 60\n";
// Smoke test (SMOKE.txt): resident samples, the heaviest synth, one SD stream
const char* const kSmokePlan = "B02 1 20\nB05 1 20\nL01 1 20\n";
} // namespace

void Runner::say(const char* line1, const char* line2)
{
    host->say(line1, line2);
    lastPopupMs = host->nowMs();
}

void Runner::log(const char* text)
{
    if (!host->appendLine(kLogPath, text))
        logFailed = true; // the run log is evidence: a test with a broken log is not clean
}

const ProjectSpec* Runner::findProject(const char* name) const
{
    for (int i = 0; i < kProjectCount; i++)
    {
        if (strcmp(kProjects[i].name, name) == 0)
            return &kProjects[i];
    }
    return nullptr;
}

void Runner::addPlan(const char* id, int runs, int seconds)
{
    if (planCount >= kMaxPlan || runs <= 0 || seconds <= 0)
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

void Runner::parsePlan(const char* text)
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
    int total = 0;
    for (int i = 0; i < planCount; i++)
        total += plan[i].runs;
    memset(resultText, result::kPending, (size_t)total);
    resultText[total] = 0;
}

const char* Runner::triggerPath() const
{
    return smokeMode ? kSmokePath : kRunPath;
}

// Which mode, and its plan. A smoke test never leads into the full plan by itself:
// if both trigger files are on the card, the full plan is put on hold (renamed) and
// only the owner can release it.
bool Runner::readTrigger()
{
    if (!host->cardPresent())
        return false;
    if (host->exists(kSmokePath))
    {
        smokeMode = true;
        if (host->exists(kRunPath))
        {
            if (host->exists(kRunHeldPath))
                host->remove(kRunHeldPath);
            host->rename(kRunPath, kRunHeldPath);
        }
        parsePlan(kSmokePlan);
        return planCount > 0;
    }
    if (!host->exists(kRunPath))
        return false;
    smokeMode = false;
    planText[0] = 0;
    host->readText(kRunPath, planText, sizeof(planText));
    parsePlan(planText);
    if (planCount == 0)
        parsePlan(kDefaultPlan);
    return planCount > 0;
}

int Runner::ordinal(int idx, int rep) const
{
    int n = rep;
    for (int i = 0; i < idx && i < planCount; i++)
        n += plan[i].runs;
    return n;
}

void Runner::setResult(int idx, int rep, char value)
{
    const int n = ordinal(idx, rep);
    if (idx < planCount && n >= 0 && n < (int)strlen(resultText))
        resultText[n] = value;
}

Summary Runner::summary() const
{
    Summary s{};
    for (const char* p = resultText; *p != 0; p++)
    {
        s.planned++;
        switch (*p)
        {
            case result::kOk: s.ok++; break;
            case result::kFailed: s.failed++; break;
            case result::kInterrupted: s.interrupted++; break;
            case result::kNotWritten: s.notWritten++; break;
            default: s.skipped++; break; // skipped, or still pending at the end
        }
    }
    return s;
}

// ---- state kept on the card, so an unexpected restart is noticed and not repeated ----
bool Runner::saveState(const char* phase)
{
    snprintf(stateText, sizeof(stateText),
             "phase %s\r\nidx %d\r\nrep %d\r\nrestarts %d\r\nprojects %lu %lu\r\nresults %s\r\n"
             "orig_path %s\r\norig_name %s\r\n",
             phase, runIdx, runRep, restarts, (unsigned long)okProjects,
             (unsigned long)failedProjects, resultText, origPath, origName);
    return host->writeText(kStatePath, stateText);
}

const char* Runner::stateField(const char* key)
{
    fieldValue[0] = 0;
    const size_t keyLen = strlen(key);
    const char* p = stateText;
    while (*p != 0)
    {
        if (strncmp(p, key, keyLen) == 0 && p[keyLen] == ' ')
        {
            p += keyLen + 1;
            size_t n = 0;
            while (*p != 0 && *p != '\r' && *p != '\n' && n < sizeof(fieldValue) - 1)
                fieldValue[n++] = *p++;
            fieldValue[n] = 0;
            return fieldValue;
        }
        while (*p != 0 && *p != '\n')
            p++;
        if (*p == '\n')
            p++;
    }
    return fieldValue;
}

// True if the last power-on left the runner in the middle of its work
bool Runner::loadState(char* phase, size_t phaseCap)
{
    if (!host->exists(kStatePath) || !host->readText(kStatePath, stateText, sizeof(stateText)))
        return false;
    snprintf(phase, phaseCap, "%s", stateField("phase"));
    if (phase[0] == 0)
        return false;
    runIdx = atoi(stateField("idx"));
    runRep = atoi(stateField("rep"));
    restarts = atoi(stateField("restarts"));
    unsigned long a = 0, b = 0;
    sscanf(stateField("projects"), "%lu %lu", &a, &b);
    okProjects = a;
    failedProjects = b;
    // Results of the runs before the restart; only if they fit this plan
    const char* saved = stateField("results");
    if (strlen(saved) == strlen(resultText))
        memcpy(resultText, saved, strlen(resultText));
    snprintf(origPath, sizeof(origPath), "%s", stateField("orig_path"));
    snprintf(origName, sizeof(origName), "%s", stateField("orig_name"));
    return true;
}

void Runner::refuse(const char* popup2, const char* logText)
{
    say("Benchmark not started", popup2);
    log(logText);
    state = State::kOff;
}

// Our folder and its marker, made only once every start check has passed
bool Runner::claimFolder()
{
    host->makeDir(kProjectsPath);
    if (host->exists(kMarkerPath))
        return true;
    return host->writeText(kMarkerPath, "Made by the Twisted benchmark runner. Projects in this "
                                        "folder are rebuilt and overwritten by it.\r\n");
}

void Runner::beginEnding(Ending how)
{
    ending = how;
    if (host->isPlaying())
        host->stop();
    stepStartMs = host->nowMs();
    state = State::kFlush;
}

// The owner pressing Play / Stop is the cancel signal: the transport is then not in
// the state the runner put it in
bool Runner::transportChangedByOwner()
{
    const bool playing = host->isPlaying();
    return state == State::kPlaying ? !playing : playing;
}

void Runner::failBuild(const char* why)
{
    snprintf(logLine, sizeof(logLine), "FAILED: build of %s: %s", kProjects[buildIdx].name, why);
    log(logLine);
    failedProjects++;
    buildIdx++;
    state = State::kBuildNext;
}

// The rest of this plan line cannot run (its project is missing or will not open)
void Runner::failPlanLine(const char* why)
{
    const RunPlan& r = plan[runIdx];
    snprintf(logLine, sizeof(logLine), "FAILED: %s: %s (%d runs not done)", r.id, why, r.runs - runRep);
    log(logLine);
    for (int rep = runRep; rep < r.runs; rep++)
        setResult(runIdx, rep, result::kFailed);
    runIdx++;
    runRep = 0;
    state = State::kRunNext;
}

void Runner::finalMessages()
{
    const Telemetry t = host->telemetry();
    const uint32_t dropped = t.dropped - telemetryAtStart.dropped;
    const uint32_t lost = t.lost - telemetryAtStart.lost;
    const uint32_t written = t.written - telemetryAtStart.written;
    const int pending = host->pendingReports();
    const Summary s = summary();

    // Every planned run, with what became of it. Anything not 'O' is not a success.
    int n = 0;
    for (int i = 0; i < planCount; i++)
    {
        char marks[12] = {0};
        for (int rep = 0; rep < plan[i].runs && rep < 9; rep++)
        {
            char c = resultText[n++];
            marks[rep] = c == result::kPending ? result::kSkipped : c;
        }
        snprintf(logLine, sizeof(logLine), "result %s %s", plan[i].id, marks);
        log(logLine);
    }
    log("result key: O ok, F failed, I interrupted by a restart, S skipped (never started), "
        "N ran but report not written");
    snprintf(logLine, sizeof(logLine),
             "end: projects ok %lu failed %lu; runs planned %d ok %d failed %d interrupted %d "
             "skipped %d not-written %d; reports written %lu dropped %lu lost %lu pending %d; "
             "TwistedPerf.txt %lu bytes; restarts %d",
             (unsigned long)okProjects, (unsigned long)failedProjects, s.planned, s.ok, s.failed,
             s.interrupted, s.skipped, s.notWritten, (unsigned long)written, (unsigned long)dropped,
             (unsigned long)lost, pending,
             host->exists(kPerfPath) ? (unsigned long)host->fileSize(kPerfPath) : 0ul, restarts);
    log(logLine);

    verdictClean = ending == Ending::kFinished && s.planned > 0 && s.ok == s.planned &&
                   failedProjects == 0 && dropped == 0 && lost == 0 && pending == 0 &&
                   restarts == 0 && !logFailed;

    // The trigger file is replaced, so the same test does not start again by itself
    const char* target;
    if (ending == Ending::kCancelled)
    {
        target = smokeMode ? "/PerfBench/SMOKE_CANCELLED.txt" : "/PerfBench/RUN_CANCELLED.txt";
        snprintf(finalLine1, sizeof(finalLine1), "Benchmark cancelled");
    }
    else if (ending == Ending::kStopped || ending == Ending::kCardError)
    {
        target = smokeMode ? kSmokeFailedPath : "/PerfBench/RUN_STOPPED.txt";
        if (ending == Ending::kStopped)
            snprintf(finalLine1, sizeof(finalLine1), "Stopped: Tracker restarted %d times", restarts);
        else
            snprintf(finalLine1, sizeof(finalLine1), "Stopped: SD card write failed");
    }
    else if (smokeMode)
    {
        target = verdictClean ? kSmokePassedPath : kSmokeFailedPath;
        snprintf(finalLine1, sizeof(finalLine1), "%s",
                 verdictClean ? "Smoke test PASSED" : "Smoke test FAILED");
    }
    else
    {
        target = "/PerfBench/DONE.txt";
        snprintf(finalLine1, sizeof(finalLine1), "%s",
                 verdictClean ? "Benchmarks finished" : "Finished with problems");
    }
    snprintf(logLine, sizeof(logLine), "%s", finalLine1);
    log(logLine);

    // The verdict file names the firmware it was earned on
    snprintf(logLine, sizeof(logLine), "%s\r\nfirmware %s\r\n", finalLine1, host->firmwareTag());
    bool closed = host->writeText(target, logLine);
    if (smokeMode && ending == Ending::kFinished)
    {
        // Only the latest smoke verdict stays on the card
        const char* other = verdictClean ? kSmokeFailedPath : kSmokePassedPath;
        if (host->exists(other))
            host->remove(other);
    }
    closed = host->remove(triggerPath()) && closed;
    if (host->exists(kStatePath))
        closed = host->remove(kStatePath) && closed;
    if (!closed || logFailed)
        snprintf(finalLine2, sizeof(finalLine2), "Card write problem. Switch OFF");
    else
        snprintf(finalLine2, sizeof(finalLine2), "Saved. Switch OFF, then take card");
    say(finalLine1, finalLine2); // only now: everything above is on the card
}

void Runner::update()
{
    const uint32_t now = host->nowMs();
    const bool working = state > State::kVerifyRecovery && state < State::kFlush;

    // Cancel: honoured at the next point where no file operation is running
    if (working && !cancelRequested && transportChangedByOwner())
    {
        cancelRequested = true;
        log("cancel requested (Play/Stop pressed)");
        say("Cancelling benchmark...", "Wait for: Switch OFF");
    }
    if (working && cancelRequested && host->fileIdle() && state != State::kNewWait &&
        state != State::kImportWait && state != State::kSaveWait && state != State::kOpenWait)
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
            if (now < kStartDelayMs || !host->fileIdle())
                return;
            if (!readTrigger())
            {
                state = State::kOff;
                return;
            }
            if (!smokeMode)
            {
                if (host->exists(kSmokeFailedPath))
                {
                    refuse("Smoke test failed: see RunLog", "not started: SMOKE_FAILED.txt is present");
                    return;
                }
                // The smoke test must have passed on this very firmware build
                planText[0] = 0;
                if (!host->exists(kSmokePassedPath) ||
                    !host->readText(kSmokePassedPath, planText, sizeof(planText)) ||
                    strstr(planText, host->firmwareTag()) == nullptr)
                {
                    refuse("Run the smoke test first",
                           "not started: no SMOKE_PASSED.txt for this firmware build");
                    return;
                }
            }
            // The projects folder must be ours: absent, or carrying the marker
            if (host->exists(kProjectsPath) && !host->exists(kMarkerPath))
            {
                refuse("Projects/PerfBench is not ours",
                       "not started: Projects/PerfBench exists without the runner's marker file");
                return;
            }

            char phase[16] = {0};
            resumed = loadState(phase, sizeof(phase));
            telemetryAtStart = host->telemetry();
            if (resumed)
            {
                restarts++;
                const bool inRun = strcmp(phase, "run") == 0 && runIdx < planCount;
                snprintf(logLine, sizeof(logLine),
                         "UNEXPECTED RESTART %d during %s idx %d rep %d (%s); crash file %lu bytes",
                         restarts, phase, runIdx, runRep, inRun ? plan[runIdx].id : "-",
                         host->exists(kCrashPath) ? (unsigned long)host->fileSize(kCrashPath) : 0ul);
                log(logLine);
                if (inRun)
                {
                    // The run that was in progress is recorded as interrupted, not repeated
                    setResult(runIdx, runRep, result::kInterrupted);
                    runRep++;
                    if (runRep >= plan[runIdx].runs)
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
                const bool saved = saveState("next"); // the restart count goes on the card at once
                if (restarts > kMaxRestarts)
                {
                    beginEnding(Ending::kStopped);
                    return;
                }
                if (!saved)
                {
                    beginEnding(Ending::kCardError);
                    return;
                }
            }
            else
            {
                // Building replaces the workspace project: never over unsaved work
                if (host->projectUnsaved())
                {
                    refuse("Save your project and restart",
                           "not started: the open project has unsaved changes");
                    return;
                }
                host->currentProject(origPath, sizeof(origPath), origName, sizeof(origName));
                runIdx = 0;
                runRep = 0;
                restarts = 0;
            }
            snprintf(logLine, sizeof(logLine), "start: %s, firmware %s, %d plan lines%s; open project \"%s/%s\"",
                     smokeMode ? "SMOKE TEST" : "FULL RUN", host->firmwareTag(), planCount,
                     rebuild ? ", rebuild" : "", origPath, origName);
            log(logLine);
            if (logFailed && !resumed)
            {
                say("Benchmark not started", "SD card write failed");
                state = State::kOff;
                return;
            }

            if (resumed)
            {
                buildIdx = 0;
                state = State::kBuildNext;
                return;
            }
            if (host->recoveryPath() == nullptr)
            {
                log("recovery firmware check: not available for this product");
                if (!claimFolder() || !saveState("build"))
                {
                    refuse("SD card write failed", "not started: could not write to the card");
                    return;
                }
                buildIdx = 0;
                state = State::kBuildNext;
                return;
            }
            if (!host->exists(host->recoveryPath()))
            {
                refuse("Recovery firmware not on card",
                       "not started: recovery firmware file is missing from /Firmware");
                return;
            }
            if (!host->hashBegin(host->recoveryPath()))
            {
                refuse("Recovery firmware unreadable",
                       "not started: recovery firmware file could not be opened");
                return;
            }
            say("Benchmark", "Checking recovery firmware");
            state = State::kVerifyRecovery;
            return;
        }

        case State::kVerifyRecovery:
        {
            char hex[65] = {0};
            const int r = host->hashStep(hex);
            if (r == 0)
                return; // next piece on the next pass
            if (r < 0 || strcmp(hex, host->recoverySha()) != 0)
            {
                snprintf(logLine, sizeof(logLine), "not started: recovery firmware SHA-256 is %s",
                         r < 0 ? "unreadable" : hex);
                refuse("Recovery firmware is damaged", logLine);
                return;
            }
            log("recovery firmware on the card: SHA-256 verified");
            if (!claimFolder() || !saveState("build"))
            {
                refuse("SD card write failed", "not started: could not write to the card");
                return;
            }
            buildIdx = 0;
            state = State::kBuildNext;
            return;
        }

        // ---- building ----------------------------------------------------------------
        case State::kBuildNext:
        {
            if (!host->fileIdle())
                return;
            // Next project that the plan uses and that is missing (or REBUILD)
            while (buildIdx < kProjectCount)
            {
                const ProjectSpec& spec = kProjects[buildIdx];
                bool used = false;
                for (int i = 0; i < planCount; i++)
                    used = used || strcmp(plan[i].project, spec.name) == 0;
                if (used && (rebuild || !host->projectExists(kProjectsPath, spec.name)))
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
                if (!host->sampleExists(spec.samples[i].file))
                {
                    snprintf(popupLine, sizeof(popupLine), "sample %s missing", spec.samples[i].file);
                    failBuild(popupLine);
                    return;
                }
            }
            snprintf(popupLine, sizeof(popupLine), "Building %s  (PLAY = cancel)", spec.name);
            say(smokeMode ? "Smoke test" : "Benchmark", popupLine);
            host->newProject();
            stepStartMs = now;
            state = State::kNewWait;
            return;
        }

        case State::kNewWait:
        {
            const int r = host->opResult();
            if (r == 0 && now - stepStartMs <= kOpTimeoutMs)
                return;
            if (r <= 0)
            {
                failBuild(r == 0 ? "new project timed out" : "new project failed");
                return;
            }
            importIdx = 0;
            state = State::kImportNext;
            return;
        }

        case State::kImportNext:
        {
            if (!host->fileIdle())
                return;
            const ProjectSpec& spec = kProjects[buildIdx];
            if (importIdx >= spec.sampleCount)
            {
                host->applySpec(spec);
                if (!host->saveProject(kProjectsPath, spec.name))
                {
                    failBuild("save did not start");
                    return;
                }
                stepStartMs = now;
                state = State::kSaveWait;
                return;
            }
            const SampleUse& s = spec.samples[importIdx];
            if (!host->importSample(s.file, s.slot, s.stream))
            {
                failBuild("a sample import did not start");
                return;
            }
            stepStartMs = now;
            state = State::kImportWait;
            return;
        }

        case State::kImportWait:
        {
            const int r = host->opResult();
            if (r == 0 && now - stepStartMs <= kOpTimeoutMs)
                return;
            if (r <= 0)
            {
                failBuild(r == 0 ? "a sample import timed out" : "a sample import failed");
                return;
            }
            importIdx++;
            state = State::kImportNext;
            return;
        }

        case State::kSaveWait:
        {
            const int r = host->opResult();
            if (r == 0 && now - stepStartMs <= kOpTimeoutMs)
                return;
            host->markProjectClean();
            if (r <= 0)
            {
                failBuild(r == 0 ? "save timed out" : "save failed");
                return;
            }
            snprintf(logLine, sizeof(logLine), "built %s: ok", kProjects[buildIdx].name);
            log(logLine);
            okProjects++;
            buildIdx++;
            state = State::kBuildNext;
            return;
        }

        // ---- running -----------------------------------------------------------------
        case State::kRunNext:
        {
            if (!host->fileIdle())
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
                if (!host->projectExists(kProjectsPath, r.project))
                {
                    failPlanLine("its project was not built");
                    return;
                }
                if (!host->openProject(kProjectsPath, r.project))
                {
                    failPlanLine("its project would not open");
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
            const int r = host->opResult();
            if (r == 0 && now - stepStartMs <= kOpTimeoutMs)
                return;
            if (r <= 0)
            {
                failPlanLine(r == 0 ? "opening its project timed out" : "opening its project failed");
                return;
            }
            host->markProjectClean();
            stepStartMs = now;
            state = State::kSettle;
            return;
        }

        case State::kSettle:
        {
            if (now - stepStartMs < kSettleMs || !host->fileIdle())
                return;
            const RunPlan& r = plan[runIdx];
            // On the card before the run starts. If the card will not take it, stop:
            // a restart during this run could not be told apart from a fresh start.
            if (!saveState("run"))
            {
                log("FAILED: could not write STATE.txt; stopping");
                beginEnding(Ending::kCardError);
                return;
            }
            char label[32];
            snprintf(label, sizeof(label), "%s run %d/%d %s", r.id, runRep + 1, r.runs, r.project);
            host->setRunLabel(label);
            snprintf(popupLine, sizeof(popupLine), "%s run %d/%d %ds (PLAY = cancel)", r.id,
                     runRep + 1, r.runs, r.seconds);
            say(smokeMode ? "Smoke test - do not touch" : "Benchmark - do not touch", popupLine);
            if (r.idle)
            {
                host->markBoundary("bench-idle-start");
                state = State::kIdleMeasuring;
            }
            else
            {
                host->play();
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
                host->stop();
            else
                host->markBoundary("bench-idle-end");
            stepStartMs = now;
            state = State::kAfterStop;
            return;
        }

        case State::kAfterStop:
        {
            // The run's report has to be on the card before the next run starts
            const bool flushed = host->pendingReports() == 0;
            if (now - stepStartMs < kAfterStopMs || !host->fileIdle() ||
                (!flushed && now - stepStartMs < kFlushTimeoutMs))
                return;
            const RunPlan& r = plan[runIdx];
            snprintf(logLine, sizeof(logLine), "ran %s %d/%d (%ds, %s)%s", r.id, runRep + 1, r.runs,
                     r.seconds, r.project, flushed ? "" : " REPORT NOT WRITTEN");
            log(logLine);
            setResult(runIdx, runRep, flushed ? result::kOk : result::kNotWritten);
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
            if (host->isPlaying())
                host->stop();
            const bool flushed = host->pendingReports() == 0;
            if (!host->fileIdle() || (!flushed && now - stepStartMs < kFlushTimeoutMs))
                return;
            // Reopen the project that was open before the test, if it is a saved one
            if (origName[0] != 0 && host->projectExists(origPath, origName) &&
                host->openProject(origPath, origName))
            {
                stepStartMs = now;
                state = State::kRestoreWait;
                return;
            }
            log("owner project not reopened (no saved copy found); open it from Project > Open");
            finalMessages();
            state = State::kFinal;
            return;
        }

        case State::kRestoreWait:
        {
            const int r = host->opResult();
            if (r == 0 && now - stepStartMs <= kOpTimeoutMs)
                return;
            if (r > 0)
                host->markProjectClean();
            snprintf(logLine, sizeof(logLine), "owner project \"%s/%s\" reopened: %s", origPath,
                     origName, r > 0 ? "ok" : "FAILED (open it from Project > Open)");
            log(logLine);
            finalMessages();
            state = State::kFinal;
            return;
        }
    }
}

} // namespace twbench

#endif // TWISTED_PERF || TWISTED_BENCH_HOST_TEST
