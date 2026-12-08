// Host test of the benchmark runner's state machine (review 04), with a mock SD card and
// a mock firmware. Not built into firmware.
//   g++ -std=gnu++20 -DTWISTED_BENCH_HOST_TEST -Icore/source core/source/TwistedBenchCore.cpp tools/perf/test_bench_runner.cpp
#include "TwistedBenchCore.h"
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace twbench;

static int fails = 0, checks = 0;
static const char* currentTest = "";
#define CHECK(c)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        checks++;                                                                                  \
        if (!(c))                                                                                  \
        {                                                                                          \
            printf("FAIL [%s] line %d: %s\n", currentTest, __LINE__, #c);                          \
            fails++;                                                                               \
        }                                                                                          \
    } while (0)

static const char* kTag = "v1.20.1 PERF_test";
static const char* kGoodSha = "3c44815daa728c4860e6f97b987ee064950a93cd102d4b7f89a4e46955dc32da";
static const char* kRecovery = "/Firmware/TrackerPlus_Twisted_1.20.1.ptf";
static const char* kOwnerFile = "Projects/MySong/project.mt";

struct Mock final : Host
{
    // ---- card ----
    std::map<std::string, std::string> files;
    std::set<std::string> dirs;
    std::vector<std::string> touched;  // every path written, removed, renamed or made
    std::string failWritesTo;          // writes to paths containing this fail
    bool card = true;
    // ---- firmware ----
    uint32_t ms = 0;
    std::string curPath = "Projects", curName = "MySong";
    bool unsaved = false;
    bool playing = false;
    std::vector<std::string> popups;
    // async file operation
    std::string op;
    int opTicks = 0;
    std::string opArg;
    std::map<std::string, int> failOp;     // kind -> fail the Nth call from now (1 = next)
    std::set<std::string> refuseOp;        // kind -> the call returns false at once
    std::vector<std::string> savedDirs;
    // profiler
    int pending = 0, pendingTicks = 0;
    bool reportStuck = false;
    Telemetry tel{0, 0, 0};
    std::vector<std::string> labels;
    // recovery
    std::string actualSha = kGoodSha;
    bool hashReadError = false;
    int hashSteps = 0;
    bool noRecoveryCheck = false;

    Mock()
    {
        files[kOwnerFile] = "OWNER PROJECT DATA";
        files[kRecovery] = "recovery image";
        files["/PerfBench/SMOKE.txt"] = "# smoke\n";
        const char* samples[] = {"R_MONO_01", "R_MONO_02", "R_MONO_03", "R_MONO_04", "S_SINE_1K"};
        for (const char* s : samples)
            files[std::string("/PerfBench/Samples/") + s + ".wav"] = "wav";
    }
    bool writable(const char* path) { return failWritesTo.empty() || std::string(path).find(failWritesTo) == std::string::npos; }

    uint32_t nowMs() override { return ms; }
    void say(const char* a, const char* b) override { popups.push_back(std::string(a) + " | " + b); }
    const char* firmwareTag() override { return kTag; }
    bool cardPresent() override { return card; }
    bool exists(const char* p) override { return files.count(p) || dirs.count(p); }
    bool remove(const char* p) override
    {
        touched.push_back(p);
        if (!writable(p))
            return false;
        return files.erase(p) > 0;
    }
    bool rename(const char* a, const char* b) override
    {
        touched.push_back(a);
        touched.push_back(b);
        if (!files.count(a) || !writable(b))
            return false;
        files[b] = files[a];
        files.erase(a);
        return true;
    }
    bool makeDir(const char* p) override
    {
        touched.push_back(p);
        if (!writable(p))
            return false;
        dirs.insert(p);
        return true;
    }
    uint32_t fileSize(const char* p) override { return files.count(p) ? (uint32_t)files[p].size() : 0; }
    bool readText(const char* p, char* t, size_t cap) override
    {
        if (!files.count(p))
            return false;
        snprintf(t, cap, "%s", files[p].c_str());
        return true;
    }
    bool writeText(const char* p, const char* t) override
    {
        touched.push_back(p);
        if (!writable(p))
            return false;
        files[p] = t;
        return true;
    }
    bool appendLine(const char* p, const char* t) override
    {
        touched.push_back(p);
        if (!writable(p))
            return false;
        files[p] += std::string(t) + "\r\n";
        return true;
    }
    bool sampleExists(const char* n) override { return files.count(std::string("/PerfBench/Samples/") + n + ".wav"); }
    const char* recoveryPath() override { return noRecoveryCheck ? nullptr : kRecovery; }
    const char* recoverySha() override { return kGoodSha; }
    bool hashBegin(const char* p) override
    {
        hashSteps = 3;
        return files.count(p) > 0;
    }
    int hashStep(char hex[65]) override
    {
        if (hashReadError)
            return -1;
        if (--hashSteps > 0)
            return 0;
        snprintf(hex, 65, "%s", actualSha.c_str());
        return 1;
    }

    bool start(const char* kind, const std::string& arg, int ticks)
    {
        if (refuseOp.count(kind))
            return false;
        op = kind;
        opArg = arg;
        opTicks = ticks;
        return true;
    }
    bool fileIdle() override { return op.empty(); }
    int opResult() override
    {
        if (op.empty())
            return 1;
        if (opTicks > 0)
            return 0;
        const std::string kind = op, arg = opArg;
        op.clear();
        auto f = failOp.find(kind);
        if (f != failOp.end() && --f->second == 0)
        {
            failOp.erase(f);
            return -1;
        }
        if (kind == "save")
        {
            files[arg + "/project.mt"] = "bench project";
            touched.push_back(arg + "/project.mt");
            curPath = arg.substr(0, arg.rfind('/'));
            curName = arg.substr(arg.rfind('/') + 1);
        }
        if (kind == "open")
        {
            curPath = arg.substr(0, arg.rfind('/'));
            curName = arg.substr(arg.rfind('/') + 1);
        }
        if (kind == "new")
        {
            curPath = "";
            curName = "";
            touched.push_back("/Workspace/project.mt");
        }
        return 1;
    }
    bool projectUnsaved() override { return unsaved; }
    void currentProject(char* p, size_t pc, char* n, size_t nc) override
    {
        snprintf(p, pc, "%s", curPath.c_str());
        snprintf(n, nc, "%s", curName.c_str());
    }
    bool projectExists(const char* d, const char* n) override { return files.count(std::string(d) + "/" + n + "/project.mt"); }
    void newProject() override { start("new", "", 2); }
    bool importSample(const char* n, uint8_t, bool) override { return start("import", n, 3); }
    void applySpec(const ProjectSpec&) override {}
    bool saveProject(const char* d, const char* n) override
    {
        savedDirs.push_back(d);
        return start("save", std::string(d) + "/" + n, 4);
    }
    bool openProject(const char* d, const char* n) override { return start("open", std::string(d) + "/" + n, 3); }
    void markProjectClean() override { unsaved = false; }
    bool isPlaying() override { return playing; }
    void play() override { playing = true; }
    void stop() override
    {
        if (playing)
            report();
        playing = false;
    }
    void report()
    {
        pending = 1;
        pendingTicks = 6;
    }
    void setRunLabel(const char* l) override { labels.push_back(l); }
    void markBoundary(const char* r) override
    {
        if (strstr(r, "end") != nullptr)
            report();
    }
    int pendingReports() override { return pending; }
    Telemetry telemetry() override { return tel; }

    // one main-loop pass of the firmware
    void firmwareTick(uint32_t stepMs)
    {
        ms += stepMs;
        if (opTicks > 0)
            opTicks--;
        if (pending > 0 && !reportStuck && --pendingTicks <= 0)
        {
            pending = 0;
            tel.written++;
        }
    }
    void powerCycle() // what a restart does to the firmware; the card keeps its files
    {
        ms = 0;
        playing = false;
        op.clear();
        opTicks = 0;
        pending = 0;
        tel = {0, 0, 0};
    }
    std::string log() { return files.count(kLogPath) ? files[kLogPath] : ""; }
    bool logHas(const char* s) { return log().find(s) != std::string::npos; }
    bool popupHas(const char* s)
    {
        for (auto& p : popups)
            if (p.find(s) != std::string::npos)
                return true;
        return false;
    }
};

struct Rig
{
    Mock m;
    Runner r{};
    Rig() { r.init(&m); }
    void restart()
    {
        m.powerCycle();
        r = Runner{};
        r.init(&m);
    }
    // Runs until the predicate holds; false if it never does
    bool until(const std::function<bool()>& pred, int maxTicks = 400000)
    {
        for (int i = 0; i < maxTicks; i++)
        {
            if (pred())
                return true;
            r.update();
            m.firmwareTick(250);
        }
        return pred();
    }
    bool toFinal() { return until([&] { return r.state == State::kFinal || r.state == State::kOff; }); }
    bool toState(State s) { return until([&] { return r.state == s; }); }
};

// Everything the runner wrote must be inside its own places
static bool onlyOwnPlaces(Mock& m)
{
    for (auto& p : m.touched)
    {
        const bool ok = p.rfind("/PerfBench/", 0) == 0 || p.rfind("Projects/PerfBench", 0) == 0 ||
                        p.rfind("/Workspace/", 0) == 0;
        if (!ok)
        {
            printf("   wrote outside its folders: %s\n", p.c_str());
            return false;
        }
    }
    for (auto& d : m.savedDirs)
        if (d != "Projects/PerfBench")
            return false;
    return m.files[kOwnerFile] == "OWNER PROJECT DATA";
}

static void fullMode(Mock& m, const char* plan)
{
    m.files.erase("/PerfBench/SMOKE.txt");
    m.files["/PerfBench/RUN.txt"] = plan;
    m.files[kSmokePassedPath] = std::string("Smoke test PASSED\r\nfirmware ") + kTag + "\r\n";
}

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);

    currentTest = "01 clean smoke test";
    {
        Rig g;
        CHECK(g.toFinal());
        CHECK(g.r.state == State::kFinal && g.r.ending == Ending::kFinished && g.r.verdictClean);
        CHECK(std::string(g.r.results()) == "OOO");
        CHECK(g.m.files.count(kSmokePassedPath) && g.m.files[kSmokePassedPath].find(kTag) != std::string::npos);
        CHECK(!g.m.files.count(kSmokePath) && !g.m.files.count(kStatePath));
        CHECK(g.m.logHas("recovery firmware on the card: SHA-256 verified"));
        CHECK(g.m.popupHas("Smoke test PASSED | Saved. Switch OFF, then take card"));
        CHECK(onlyOwnPlaces(g.m));
        CHECK(g.m.curName == "MySong" && g.m.logHas("reopened: ok")); // 09 original project restored
        CHECK(!g.m.playing && g.m.pending == 0);
        CHECK(g.m.labels.size() == 3 && g.m.labels[1] == "B05 run 1/1 PB05");
    }

    currentTest = "02 existing project protection";
    {
        Rig g;
        g.m.dirs.insert("Projects/PerfBench"); // the owner's own folder of that name: no marker
        g.m.files["Projects/PerfBench/Mine/project.mt"] = "OWNER BENCH-NAMED PROJECT";
        CHECK(g.toFinal());
        CHECK(g.r.state == State::kOff);
        CHECK(g.m.popupHas("Projects/PerfBench is not ours"));
        CHECK(g.m.files["Projects/PerfBench/Mine/project.mt"] == "OWNER BENCH-NAMED PROJECT");
        CHECK(g.m.savedDirs.empty() && g.m.labels.empty() && !g.m.playing);
        CHECK(onlyOwnPlaces(g.m));
        // unsaved work in the open project: refuses, builds nothing
        Rig u;
        u.m.unsaved = true;
        CHECK(u.toFinal() && u.r.state == State::kOff && u.m.popupHas("Save your project"));
        CHECK(u.m.savedDirs.empty() && u.m.op.empty() && u.m.files.count(kSmokePath));
    }

    currentTest = "03 smoke-test gating";
    {
        // full plan with no smoke pass
        Rig a;
        a.m.files.erase("/PerfBench/SMOKE.txt");
        a.m.files["/PerfBench/RUN.txt"] = "B02 1 20\n";
        CHECK(a.toFinal() && a.r.state == State::kOff && a.m.popupHas("Run the smoke test first"));
        CHECK(a.m.savedDirs.empty() && a.m.labels.empty());
        // a pass earned on another firmware build does not count
        Rig b;
        fullMode(b.m, "B02 1 20\n");
        b.m.files[kSmokePassedPath] = "Smoke test PASSED\r\nfirmware v1.20.1 PERF_other\r\n";
        CHECK(b.toFinal() && b.r.state == State::kOff && b.m.labels.empty());
        // a failed smoke test blocks the full plan
        Rig c;
        fullMode(c.m, "B02 1 20\n");
        c.m.files[kSmokeFailedPath] = "x";
        CHECK(c.toFinal() && c.r.state == State::kOff && c.m.popupHas("Smoke test failed"));
        // both trigger files: only the smoke test runs, the full plan is put on hold,
        // and switching off and on again does not start it
        Rig d;
        d.m.files["/PerfBench/RUN.txt"] = "B02 1 20\n";
        CHECK(d.toFinal() && d.r.smokeMode && d.r.verdictClean);
        CHECK(!d.m.files.count(kRunPath) && d.m.files.count(kRunHeldPath));
        d.restart();
        CHECK(d.toFinal() && d.r.state == State::kOff && d.m.labels.size() == 3);
        // owner action: the held plan is renamed back; now the full plan runs
        d.m.files[kRunPath] = d.m.files[kRunHeldPath];
        d.m.files.erase(kRunHeldPath);
        d.restart();
        CHECK(d.toFinal() && d.r.state == State::kFinal && !d.r.smokeMode && d.r.verdictClean);
        CHECK(d.m.files.count("/PerfBench/DONE.txt") && d.m.popupHas("Benchmarks finished"));
    }

    currentTest = "04 cancellation in every processing state";
    {
        const State states[] = {State::kBuildNext, State::kNewWait, State::kImportNext, State::kImportWait,
                                State::kSaveWait, State::kRunNext, State::kOpenWait, State::kSettle,
                                State::kPlaying, State::kAfterStop, State::kIdleMeasuring};
        for (State s : states)
        {
            Rig g;
            if (s == State::kIdleMeasuring)
                fullMode(g.m, "B01 1 20\nB02 1 20\n");
            const bool reached = g.toState(s);
            CHECK(reached);
            const int okBefore = g.r.summary().ok;
            g.m.playing = !g.m.playing; // the owner presses Play / Stop
            if (!g.m.playing)
                g.m.report();
            CHECK(g.toFinal());
            const Summary sum = g.r.summary();
            CHECK(g.r.state == State::kFinal && g.r.ending == Ending::kCancelled && !g.r.verdictClean);
            CHECK(sum.ok == okBefore && sum.skipped >= 1 && sum.ok + sum.skipped + sum.failed == sum.planned);
            CHECK(g.m.popupHas("Benchmark cancelled | Saved. Switch OFF, then take card"));
            CHECK(!g.m.playing && g.m.pending == 0 && g.m.op.empty());
            CHECK(g.m.curName == "MySong");
            CHECK(!g.m.files.count(kSmokePassedPath) || s == State::kIdleMeasuring);
            CHECK(!g.m.files.count(g.r.smokeMode ? kSmokePath : kRunPath));
            CHECK(g.m.files.count(g.r.smokeMode ? "/PerfBench/SMOKE_CANCELLED.txt" : "/PerfBench/RUN_CANCELLED.txt"));
            CHECK(onlyOwnPlaces(g.m));
            g.restart(); // nothing starts again by itself
            CHECK(g.toFinal() && g.r.state == State::kOff);
        }
    }

    currentTest = "05 failed project creation";
    {
        const char* kinds[] = {"new", "import", "save"};
        for (const char* kind : kinds)
        {
            Rig g;
            g.m.failOp[kind] = 1; // the first project (PB02) fails to build
            CHECK(g.toFinal());
            CHECK(std::string(g.r.results()) == "FOO" && !g.r.verdictClean);
            CHECK(g.m.files.count(kSmokeFailedPath) && !g.m.files.count(kSmokePassedPath));
            CHECK(g.m.popupHas("Smoke test FAILED") && g.m.logHas("FAILED: build of PB02"));
            CHECK(g.m.logHas("B02: its project was not built") && onlyOwnPlaces(g.m));
        }
        Rig m;
        m.m.files.erase("/PerfBench/Samples/S_SINE_1K.wav"); // a sample is missing
        CHECK(m.toFinal() && std::string(m.r.results()) == "OOF" && !m.r.verdictClean);
        Rig s;
        s.m.refuseOp.insert("save"); // the save call itself refuses
        CHECK(s.toFinal() && std::string(s.r.results()) == "FFF" && !s.r.verdictClean);
        Rig o;
        o.m.failOp["open"] = 2; // the second project will not open
        CHECK(o.toFinal() && std::string(o.r.results()) == "OFO" && !o.r.verdictClean);
        // a failed smoke test then blocks the full plan
        o.m.files[kRunPath] = "B02 1 20\n";
        o.restart();
        CHECK(o.toFinal() && o.r.state == State::kOff);
    }

    currentTest = "06 SD card write failures";
    {
        Rig a; // the log cannot be written: nothing starts
        a.m.failWritesTo = "RunLog";
        CHECK(a.toFinal() && a.r.state == State::kOff && a.m.popupHas("SD card write failed"));
        CHECK(a.m.savedDirs.empty() && a.m.labels.empty());
        Rig b; // the marker cannot be written: nothing starts
        b.m.failWritesTo = "TWISTED_BENCH_FOLDER";
        CHECK(b.toFinal() && b.r.state == State::kOff && b.m.savedDirs.empty());
        Rig c; // the state file fails later, before the first run: stops, not a pass
        CHECK(c.toState(State::kRunNext));
        c.m.failWritesTo = "STATE";
        CHECK(c.toFinal());
        CHECK(c.r.ending == Ending::kCardError && !c.r.verdictClean && c.m.labels.empty());
        CHECK(c.r.summary().ok == 0 && c.r.summary().skipped == 3);
        CHECK(c.m.popupHas("Stopped: SD card write failed"));
        Rig d; // the log fails during the runs: finishes, but is not a pass
        CHECK(d.toState(State::kPlaying));
        d.m.failWritesTo = "RunLog";
        CHECK(d.toFinal() && !d.r.verdictClean && d.m.popupHas("Card write problem. Switch OFF"));
        CHECK(!d.m.files.count(kSmokePassedPath));
    }

    currentTest = "07 interrupted report writes";
    {
        Rig g; // the second run's report never reaches the card
        CHECK(g.until([&] { return g.m.labels.size() == 2 && g.r.state == State::kPlaying; }));
        g.m.reportStuck = true;
        CHECK(g.toState(State::kAfterStop));
        const uint32_t t0 = g.m.ms;
        CHECK(g.until([&] { return g.r.state != State::kAfterStop; }));
        CHECK(g.m.ms - t0 >= kFlushTimeoutMs); // it waited the full flush time first
        g.m.reportStuck = false;
        CHECK(g.toFinal());
        CHECK(std::string(g.r.results()) == "ONO" && !g.r.verdictClean && g.r.summary().notWritten == 1);
        CHECK(g.m.logHas("REPORT NOT WRITTEN") && g.m.files.count(kSmokeFailedPath));
        Rig d; // the profiler dropped or lost a report: not a pass
        CHECK(d.toState(State::kPlaying));
        d.m.tel.lost = 1;
        CHECK(d.toFinal() && !d.r.verdictClean);
    }

    currentTest = "08 recovery firmware validation";
    {
        Rig a;
        a.m.files.erase(kRecovery);
        CHECK(a.toFinal() && a.r.state == State::kOff && a.m.popupHas("Recovery firmware not on card"));
        Rig b;
        b.m.actualSha = "0000000000000000000000000000000000000000000000000000000000000000";
        CHECK(b.toFinal() && b.r.state == State::kOff && b.m.popupHas("Recovery firmware is damaged"));
        Rig c;
        c.m.hashReadError = true;
        CHECK(c.toFinal() && c.r.state == State::kOff && c.m.popupHas("Recovery firmware is damaged"));
        for (Rig* g : {&a, &b, &c})
        {
            CHECK(g->m.savedDirs.empty() && g->m.labels.empty() && !g->m.dirs.count("Projects/PerfBench"));
            CHECK(g->m.files.count(kSmokePath) && onlyOwnPlaces(g->m));
        }
    }

    currentTest = "09 unexpected restart";
    {
        Rig g;
        CHECK(g.until([&] { return g.m.labels.size() == 2 && g.r.state == State::kPlaying; }));
        g.m.files[kCrashPath] = "crash record";
        g.restart(); // the Tracker resets in the middle of the second run
        CHECK(g.toFinal());
        CHECK(std::string(g.r.results()) == "OIO"); // interrupted, not repeated, not a success
        CHECK(!g.r.verdictClean && g.m.files.count(kSmokeFailedPath) && !g.m.files.count(kSmokePassedPath));
        CHECK(g.m.logHas("UNEXPECTED RESTART 1 during run idx 1 rep 0 (B05); crash file 12 bytes"));
        CHECK(g.m.files[kCrashPath] == "crash record"); // the evidence is left alone
        CHECK(g.m.curName == "MySong" && onlyOwnPlaces(g.m));
        CHECK(g.m.labels.size() == 3); // B05 was not run a second time

        Rig b; // restart while building: carries on, keeps what was built
        CHECK(b.until([&] { return b.r.okProjects == 1 && b.r.state == State::kNewWait; }));
        b.restart();
        CHECK(b.toFinal() && std::string(b.r.results()) == "OOO" && !b.r.verdictClean);
        CHECK(b.m.logHas("UNEXPECTED RESTART 1 during build"));

        Rig c; // it keeps restarting: gives up after the third, nothing is called a pass
        for (int i = 0; i < 3; i++)
        {
            CHECK(c.until([&] { return c.r.state == State::kPlaying; }, 4000) || i > 0);
            c.restart();
            c.until([&] { return c.r.state == State::kPlaying || c.r.state == State::kFinal; }, 4000);
        }
        CHECK(c.toFinal() && c.r.ending == Ending::kStopped && !c.r.verdictClean);
        CHECK(c.m.popupHas("Stopped: Tracker restarted 3 times") && c.r.summary().ok == 0);
        CHECK(c.r.summary().interrupted >= 1 && c.m.files.count(kSmokeFailedPath));
    }

    currentTest = "10 original project restoration";
    {
        Rig g; // the owner had a never-saved empty project open: nothing to reopen, and it says so
        g.m.curPath = "";
        g.m.curName = "";
        CHECK(g.toFinal() && g.m.logHas("owner project not reopened"));
        Rig f; // reopening fails: reported, still ends cleanly stopped
        CHECK(f.toState(State::kFlush));
        f.m.failOp["open"] = 1;
        CHECK(f.toFinal() && f.m.logHas("reopened: FAILED"));
        Rig c; // restored after a restart too (the name is kept on the card)
        CHECK(c.toState(State::kPlaying));
        c.restart();
        CHECK(c.toFinal() && c.m.curName == "MySong" && c.m.curPath == "Projects");
    }

    currentTest = "11 report flushing before the final message";
    {
        Rig g;
        bool finalWhilePending = false, nextRunWhilePending = false;
        size_t labelsSeen = 0;
        for (int i = 0; i < 400000 && g.r.state != State::kFinal; i++)
        {
            g.r.update();
            if (g.r.state == State::kFinal && g.m.pending > 0)
                finalWhilePending = true;
            if (g.m.labels.size() > labelsSeen)
            {
                labelsSeen = g.m.labels.size();
                if (g.m.pending > 0)
                    nextRunWhilePending = true;
            }
            g.m.firmwareTick(250);
        }
        CHECK(g.r.state == State::kFinal && !finalWhilePending && !nextRunWhilePending);
        CHECK(g.m.tel.written == 3);
        // a report still pending at the very end is waited for, then reported, never passed
        Rig s;
        CHECK(s.toState(State::kPlaying));
        s.m.playing = false; // cancel, with a report that will not flush
        s.m.report();
        s.m.reportStuck = true;
        CHECK(s.toState(State::kFlush));
        const uint32_t t0 = s.m.ms;
        CHECK(s.toFinal() && s.m.ms - t0 >= kFlushTimeoutMs && !s.r.verdictClean);
        CHECK(s.m.logHas("pending 1"));
    }

    currentTest = "12 failed and skipped accounting";
    {
        Rig g; // full plan: 2 lines x 2 runs; the second line's project cannot be built
        fullMode(g.m, "B02 2 20\nB05 2 20\n");
        g.m.failOp["save"] = 2;
        CHECK(g.toFinal());
        Summary s = g.r.summary();
        CHECK(std::string(g.r.results()) == "OOFF" && s.planned == 4 && s.ok == 2 && s.failed == 2);
        CHECK(!g.r.verdictClean && g.m.popupHas("Finished with problems") && !g.m.popupHas("Benchmarks finished"));
        CHECK(g.m.logHas("result B02 OO") && g.m.logHas("result B05 FF"));
        CHECK(g.m.logHas("runs planned 4 ok 2 failed 2 interrupted 0 skipped 0 not-written 0"));
        // cancelled after the first run: the rest are skipped, none of them ok
        Rig c;
        fullMode(c.m, "B02 2 20\nB05 2 20\n");
        CHECK(c.until([&] { return c.r.summary().ok == 1 && c.r.state == State::kPlaying; }));
        c.m.playing = false;
        c.m.report();
        CHECK(c.toFinal());
        s = c.r.summary();
        CHECK(s.ok == 1 && s.skipped == 3 && !c.r.verdictClean && c.m.logHas("result B02 OS") && c.m.logHas("result B05 SS"));
        // a clean full run says so, with every run ok
        Rig k;
        fullMode(k.m, "B01 1 20\nB02 2 20\n");
        CHECK(k.toFinal() && k.r.verdictClean && std::string(k.r.results()) == "OOO");
        CHECK(k.m.popupHas("Benchmarks finished | Saved. Switch OFF, then take card"));
        // no card, or no trigger file: the runner stays off and touches nothing
        Rig n;
        n.m.files.erase("/PerfBench/SMOKE.txt");
        CHECK(n.toFinal() && n.r.state == State::kOff && n.m.touched.empty());
        Rig nc;
        nc.m.card = false;
        CHECK(nc.toFinal() && nc.r.state == State::kOff && nc.m.touched.empty());
    }

#ifdef TW_SELFTEST_BREAK
    CHECK(!"deliberate failure for the CI self-test");
#endif
    printf("benchmark runner: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
