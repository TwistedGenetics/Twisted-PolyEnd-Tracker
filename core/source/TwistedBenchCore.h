// Twisted: benchmark runner logic (Performance Recovery Programme, P6).
//
// Everything the runner decides is here, behind the Host interface, so the same code
// runs in the diagnostic firmware (TwistedBench.cpp) and in the host-side tests with a
// mock card and mock firmware (tools/perf/test_bench_runner.cpp). Developer profiling
// builds only. No heap, no constructors: a Runner is plain zero-initialised data.
#ifndef SOURCE_TWISTEDBENCHCORE_H_
#define SOURCE_TWISTEDBENCHCORE_H_

#include <stddef.h>
#include <stdint.h>

namespace twbench
{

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

extern const ProjectSpec kProjects[];
extern const int kProjectCount;

// Paths. The runner writes under kDir and kProjectsPath and nowhere else.
constexpr const char* kRunPath = "/PerfBench/RUN.txt";
constexpr const char* kRunHeldPath = "/PerfBench/RUN_HELD.txt";
constexpr const char* kSmokePath = "/PerfBench/SMOKE.txt";
constexpr const char* kSmokePassedPath = "/PerfBench/SMOKE_PASSED.txt";
constexpr const char* kSmokeFailedPath = "/PerfBench/SMOKE_FAILED.txt";
constexpr const char* kStatePath = "/PerfBench/STATE.txt";
constexpr const char* kLogPath = "/PerfBench/RunLog.txt";
constexpr const char* kProjectsPath = "Projects/PerfBench";
constexpr const char* kMarkerPath = "Projects/PerfBench/TWISTED_BENCH_FOLDER.txt";
constexpr const char* kPerfPath = "/TwistedPerf.txt";
constexpr const char* kCrashPath = "/TwistedCrash.txt";

constexpr uint32_t kStartDelayMs = 20000;  // let the start-up project load settle
constexpr uint32_t kSettleMs = 4000;       // after a project opens, before play
constexpr uint32_t kAfterStopMs = 8000;    // report written, before the next step
constexpr uint32_t kOpTimeoutMs = 600000;  // one file operation
constexpr uint32_t kFlushTimeoutMs = 60000;
constexpr int kMaxRestarts = 2;            // unexpected restarts before the runner gives up
constexpr int kMaxPlan = 40;
constexpr int kMaxResults = 360;           // 40 plan lines x 9 runs

struct Telemetry
{
    uint32_t written, dropped, lost;
};

// What the runner needs from the firmware and the card
class Host
{
  public:
    virtual uint32_t nowMs() = 0;
    virtual void say(const char* line1, const char* line2) = 0;
    virtual const char* firmwareTag() = 0;

    // Card. Every write reports whether all of it was stored.
    virtual bool cardPresent() = 0;
    virtual bool exists(const char* path) = 0;
    virtual bool remove(const char* path) = 0;
    virtual bool rename(const char* from, const char* to) = 0;
    virtual bool makeDir(const char* path) = 0;
    virtual uint32_t fileSize(const char* path) = 0;
    virtual bool readText(const char* path, char* text, size_t cap) = 0;
    virtual bool writeText(const char* path, const char* text) = 0; // replaces the file
    virtual bool appendLine(const char* path, const char* text) = 0;
    virtual bool sampleExists(const char* name) = 0;

    // Recovery firmware check. recoveryPath() == nullptr: not available on this product.
    virtual const char* recoveryPath() = 0;
    virtual const char* recoverySha() = 0;
    virtual bool hashBegin(const char* path) = 0;
    virtual int hashStep(char hexOut[65]) = 0; // 0 = more to read, 1 = done, -1 = read error

    // Project file operations (asynchronous in the firmware)
    virtual bool fileIdle() = 0;
    virtual int opResult() = 0; // 0 = busy, 1 = finished, -1 = failed
    virtual bool projectUnsaved() = 0;
    virtual void currentProject(char* path, size_t pathCap, char* name, size_t nameCap) = 0;
    virtual bool projectExists(const char* dir, const char* name) = 0;
    virtual void newProject() = 0;
    virtual bool importSample(const char* name, uint8_t slot, bool stream) = 0;
    virtual void applySpec(const ProjectSpec& spec) = 0;
    virtual bool saveProject(const char* dir, const char* name) = 0;
    virtual bool openProject(const char* dir, const char* name) = 0;
    virtual void markProjectClean() = 0;

    // Transport
    virtual bool isPlaying() = 0;
    virtual void play() = 0;
    virtual void stop() = 0;

    // Profiler
    virtual void setRunLabel(const char* label) = 0;
    virtual void markBoundary(const char* reason) = 0;
    virtual int pendingReports() = 0;
    virtual Telemetry telemetry() = 0;

  protected:
    ~Host() = default;
};

enum class State : uint8_t
{
    kWaitBoot = 0,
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
    kFinished = 0,
    kCancelled,
    kStopped,   // too many unexpected restarts
    kCardError, // a write the runner depends on failed
};

// One character per planned run, in plan order
namespace result
{
constexpr char kPending = '.';
constexpr char kOk = 'O';
constexpr char kFailed = 'F';       // project missing or would not open
constexpr char kInterrupted = 'I';  // the Tracker restarted during it
constexpr char kSkipped = 'S';      // never started (cancelled or stopped)
constexpr char kNotWritten = 'N';   // ran, but its report did not reach the card
} // namespace result

struct RunPlan
{
    char id[8];      // B03, E05, L01
    char project[8]; // PB03, PE05, PL01
    uint8_t runs;
    uint16_t seconds;
    bool idle; // B01: measured stopped
};

struct Summary
{
    int planned, ok, failed, interrupted, skipped, notWritten;
};

struct Runner
{
    void init(Host* hostToUse) { host = hostToUse; }
    void update();

    // Read by the tests and by the firmware's status pop-up
    State state;
    Ending ending;
    bool smokeMode;
    bool verdictClean;
    Summary summary() const;
    const char* results() const { return resultText; }
    const char* finalMessage() const { return finalLine1; }

    // ---- internals ----
    Host* host;
    bool rebuild, resumed, cancelRequested, logFailed;
    int buildIdx, importIdx, runIdx, runRep, restarts;
    uint32_t stepStartMs, lastPopupMs;
    uint32_t okProjects, failedProjects;
    Telemetry telemetryAtStart;
    RunPlan plan[kMaxPlan];
    int planCount;
    char resultText[kMaxResults + 1];
    char logLine[640];
    char popupLine[48];
    char finalLine1[48];
    char finalLine2[48];
    char origPath[256];
    char origName[40];
    char stateText[1024];
    char fieldValue[kMaxResults + 8];
    char planText[1024];

    void say(const char* line1, const char* line2);
    void log(const char* text);
    const ProjectSpec* findProject(const char* name) const;
    void addPlan(const char* id, int runs, int seconds);
    void parsePlan(const char* text);
    bool readTrigger();
    const char* triggerPath() const;
    int ordinal(int idx, int rep) const;
    void setResult(int idx, int rep, char value);
    bool saveState(const char* phase);
    const char* stateField(const char* key);
    bool loadState(char* phase, size_t phaseCap);
    void refuse(const char* popup2, const char* logText);
    bool claimFolder();
    void beginEnding(Ending how);
    bool transportChangedByOwner();
    void finalMessages();
    void failBuild(const char* why);
    void failPlanLine(const char* why);
};

} // namespace twbench

#endif /* SOURCE_TWISTEDBENCHCORE_H_ */
