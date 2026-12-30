// Host test for the Phase 1 profiler (review 01 corrections). Not built into firmware.
// Build: see tools/perf/build_reports.sh (release and TWISTED_PERF configurations).
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>
#include "Profiler.h"
#include "Tracker.h"

struct FakeTimer : Timer
{
    uint32_t now = 0;      // cycles
    uint32_t ms = 0;
    uint32_t autoStep = 0; // cycles added on every read (calibration test)
    uint64_t reads = 0;
    uint32_t millis() override { return ms; }
    uint32_t micros() override { return ms * 1000u; }
    void delay(int) override {}
    uint32_t clockCycles() override
    {
        reads++;
        now += autoStep;
        return now;
    }
    uint32_t clockCyclesPerUs() override { return 600; }
};
#include "DisplayTelemetry.h"
DisplayTelemetry displayTelemetry;
Tracker* Tracker::getInstance() { return nullptr; }
uint16_t AudioStream::memory_used_max = 0;
static bool fakeAudioIrqEnabled = true;
static int fakeEnableCalls = 0, fakeDisableCalls = 0;
void enableAudioInterrupt()
{
    fakeEnableCalls++;
    fakeAudioIrqEnabled = true;
}
void disableAudioInterrupt()
{
    fakeDisableCalls++;
    fakeAudioIrqEnabled = false;
}
bool isAudioInterruptEnabled() { return fakeAudioIrqEnabled; }
#ifdef TWISTED_PERF
static int fakeStreamActive = 0;
extern "C" int twSdStreamActive(void) { return fakeStreamActive; }
#endif

static FakeTimer ft;
static int fails = 0;
#define CHECK(c)                                                                                   \
    do                                                                                             \
    {                                                                                              \
        if (!(c))                                                                                  \
        {                                                                                          \
            printf("FAIL line %d: %s\n", __LINE__, #c);                                            \
            fails++;                                                                               \
        }                                                                                          \
    } while (0)

// What init() does once a Platform timer exists (Profiler declares this a friend)
void twProfilerHostSetup(Profiler* p, Timer* t)
{
    p->cyclesPerMicro = t->clockCyclesPerUs();
    p->setPeriod(AUDIO_BLOCK_SAMPLES);
    Profiler::clearStats(p->stats);
    p->timer = t;
}

static Profiler* make()
{
    return new Profiler;
}

// --- hooks --------------------------------------------------------------------------
static Profiler* hookTarget = nullptr;
static int hookMode = 0; // 1: read during write; 2: run a block during a read
static bool hookReaderGotSnapshot = false;
static int hookReadInterruptions = 0;
static uint32_t hookBlockCycles = 0;

static void runBlock(Profiler* p, uint32_t used, uint32_t gapAfter, int len = 128)
{
    p->startMeasuringAudio();
    ft.now += used;
    p->stopMeasuringAudio(len);
    ft.now += gapAfter;
}

void twTestHook(Profiler* p)
{
    if (hookMode == 1 && p == hookTarget)
    {
        Profiler::AudioSnapshot s;
        hookReaderGotSnapshot = p->getAudioSnapshot(s); // must refuse: writer is mid-update
    }
}

void twTestReadHook(Profiler* p)
{
    if (hookMode == 2 && p == hookTarget && hookReadInterruptions < 3)
    {
        hookReadInterruptions++;
        runBlock(p, hookBlockCycles, 0); // the "interrupt" lands between copy and re-check
    }
}

#ifdef TWISTED_PERF
// A file in memory. A failing write stores only the first half of the record, like a
// card that drops out mid-write.
struct FakeSink : Profiler::ReportSink
{
    bool isReady = true;
    int failNext = 0;
    std::string file;
    std::vector<std::string> stored;
    int appendCalls = 0;
    bool ready() override { return isReady; }
    bool write(const char* text, size_t length, uint32_t& offset) override
    {
        appendCalls++;
        if (offset == Profiler::kNoOffset)
            offset = (uint32_t)file.size();
        const size_t n = failNext > 0 ? length / 2 : length;
        if (file.size() < offset + n)
            file.resize(offset + n);
        file.replace(offset, n, text, n);
        if (failNext > 0)
        {
            failNext--;
            return false;
        }
        stored.emplace_back(text, length);
        return true;
    }
};

// What the analysis tool does: count complete, valid records
static int validRecords(const std::string& f, int* broken)
{
    int ok = 0;
    *broken = 0;
    size_t pos = 0;
    while ((pos = f.find("=== Twisted perf record ", pos)) != std::string::npos)
    {
        const size_t next = f.find("=== Twisted perf record ", pos + 1);
        const size_t end = f.find("=== end ", pos);
        if (end == std::string::npos || (next != std::string::npos && end > next))
        {
            (*broken)++;
            pos += 1;
            continue;
        }
        unsigned long bytes = 0, crc = 0;
        if (sscanf(f.c_str() + end, "=== end %*[0-9A-F]-%*u bytes=%lu crc32=%lx", &bytes, &crc) != 2 ||
            bytes != end - pos || Profiler::crc32(f.data() + pos, bytes) != crc)
            (*broken)++;
        else
            ok++;
        pos = end;
    }
    return ok;
}
static Profiler::Window winStore[2];
static Profiler::ReportSlot slotStore[Profiler::kReportSlots];
#endif

int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    Profiler* p = make();
    twProfilerHostSetup(p, &ft);
    const uint32_t P = Profiler::periodCyclesFor(600, 128);
    CHECK(P == 1741497u);
    CHECK(Profiler::periodCyclesFor(600, 64) == 870748u);

    // T1: nothing measured -> zeros, no division by zero
    Profiler::AudioProcessorUsage u{1, 1, 1, 1, 1};
    p->getAudioProcessingUsagePercent(u);
    CHECK(u.average == 0 && u.maximum == 0);

    // T2: counter wrap
    ft.now = 0xFFFFFF00u;
    runBlock(p, 5000, 0);
    Profiler::AudioSnapshot s;
    CHECK(p->getAudioSnapshot(s));
    CHECK(s.lastCycles == 5000u);

    // T3: reset is a request, applied by the next block, inside the bracket
    p->resetMeasuringAudio();
    CHECK(p->getAudioSnapshot(s) && s.blocks == 1);
    runBlock(p, 1000, P - 1000);
    CHECK(p->getAudioSnapshot(s) && s.blocks == 1 && s.lateCallbacks == 0);

    // T4: 1000 blocks: 990 x 10 %, 9 x 50 %, 1 x 90 %
    p->resetMeasuringAudio();
    for (int i = 0; i < 1000; i++)
    {
        uint32_t c = i < 990 ? P / 10 : (i < 999 ? P / 2 : P * 9 / 10);
        runBlock(p, c, P - c);
    }
    CHECK(p->getAudioSnapshot(s));
    CHECK(s.blocks == 1000);
    CHECK(s.overruns == 0);
    CHECK(s.overCeiling == 1);
    CHECK(s.lateCallbacks == 0);
    p->getAudioProcessingUsagePercent(u);
    CHECK(u.maximum == 89);
    CHECK(u.minimum == 9);

    // T5: an overrun, a late callback, and render mode
    runBlock(p, P + 100, 0);
    runBlock(p, 1000, 2 * P);
    runBlock(p, 1000, 0);
    CHECK(p->getAudioSnapshot(s));
    CHECK(s.overruns == 1);
    CHECK(s.lateCallbacks == 1);
    p->audioCallbackSkipped();
    ft.now += 10 * P;
    runBlock(p, 1000, 0);
    CHECK(p->getAudioSnapshot(s) && s.lateCallbacks == 1);

    // T6: 64-bit sums over 3 million blocks at 99 %
    Profiler* q = make();
    twProfilerHostSetup(q, &ft);
    for (int i = 0; i < 3000000; i++)
        runBlock(q, P * 99 / 100, P - P * 99 / 100);
    CHECK(q->getAudioSnapshot(s));
    CHECK(s.sumCycles > 0xFFFFFFFFull);
    q->getAudioProcessingUsagePercent(u);
    CHECK(u.average == 98 || u.average == 99);

    // T7: tempMax reset request
    q->getAudioProcessingUsagePercent(u, true);
    runBlock(q, P / 4, 0);
    q->getAudioProcessingUsagePercent(u);
    CHECK(u.tempMaximum == 24);
    CHECK(u.maximum == 98 || u.maximum == 99);

    // T8a (IR-002): a reader that runs while the writer is inside its bracket refuses
    hookTarget = q;
    hookMode = 1;
    hookReaderGotSnapshot = true;
    runBlock(q, 1000, 0);
    CHECK(!hookReaderGotSnapshot);

    // T8b (IR-002): blocks landing between copy and re-check force a retry; the
    // accepted copy is self-consistent (sum == blocks * c)
    Profiler* r = make();
    twProfilerHostSetup(r, &ft);
    const uint32_t c8 = 12345;
    for (int i = 0; i < 10; i++)
        runBlock(r, c8, 0);
    hookTarget = r;
    hookMode = 2;
    hookBlockCycles = c8;
    hookReadInterruptions = 0;
    CHECK(r->getAudioSnapshot(s));
    CHECK(hookReadInterruptions == 3);
    CHECK(s.blocks == 13);
    CHECK(s.sumCycles == (uint64_t)s.blocks * c8);
    hookMode = 0;

    // T8c (IR-002): a block-length change is inside the bracket too; the snapshot
    // period always belongs to the latest block
    runBlock(r, 1000, 0, 64);
    CHECK(r->getAudioSnapshot(s) && s.periodCycles == Profiler::periodCyclesFor(600, 64));

    // T9 (IR-008): mixed block lengths, each judged against its own deadline
    Profiler* m = make();
    twProfilerHostSetup(m, &ft);
    const uint32_t P64 = Profiler::periodCyclesFor(600, 64);
    for (int i = 0; i < 100; i++)
    {
        runBlock(m, P / 2, P / 2, 128);
        runBlock(m, P64 / 2, P64 / 2, 64);
    }
    CHECK(m->getAudioSnapshot(s));
    m->getAudioProcessingUsagePercent(u);
    CHECK(u.average == 49 || u.average == 50);
    CHECK(s.overruns == 0);
    CHECK(s.lateCallbacks == 0);
    CHECK(s.lengthChanges == 199); // 128 is the starting length
    CHECK(s.minLength == 64 && s.maxLength == 128);
    runBlock(m, P * 3 / 4, 0, 64); // 150 % of a 64-sample deadline, 75 % of a 128 one
    CHECK(m->getAudioSnapshot(s) && s.overruns == 1);

    // T10: atomic counters with concurrent writers (IR-006)
    {
        const uint32_t start = twPerfCounters.audioAllocFail;
        std::vector<std::thread> threads;
        for (int t = 0; t < 4; t++)
            threads.emplace_back([] {
                for (int i = 0; i < 250000; i++)
                    TW_PERF_COUNT(audioAllocFail);
            });
        for (auto& t : threads)
            t.join();
        CHECK(twPerfCounters.audioAllocFail - start == 1000000u);
    }

#ifdef TWISTED_PERF
    // ---- developer-build windows -------------------------------------------------------
    Profiler* w = make();
    twProfilerHostSetup(w, &ft);
    w->attachStorage(winStore, slotStore);
    FakeSink sink;
    w->setReportSink(&sink);
    ft.ms = 1000;

    // T11 (IR-001): the closed window is one coherent run, untouched after the handoff
    for (int i = 0; i < 500; i++)
        runBlock(w, P / 10, P - P / 10);
    TW_PERF_COUNT(audioAllocFail); // one failure inside this window
    w->engineRendered(10, 6000);   // CRAFTY
    w->engineRendered(9, 3000);    // REESE
    w->requestClose("test-1");
    CHECK(!w->handoffDone());
    runBlock(w, P / 10, P - P / 10); // the handoff happens at this block's start
    CHECK(w->handoffDone());
    // more blocks go to the new window only
    for (int i = 0; i < 50; i++)
        runBlock(w, P / 2, P - P / 2);
    const Profiler::Window& closed = winStore[0];
    uint64_t total = 0;
    for (uint32_t i = 0; i < Profiler::kHistBins; i++)
        total += closed.histogram[i];
    CHECK(closed.audio.blocks == 500);
    CHECK(total == closed.audio.blocks);
    CHECK(closed.allocFailEnd - closed.allocFailStart == 1);
    CHECK(closed.engines[10].renders == 1 && closed.engines[10].maxCycles == 6000);
    CHECK(closed.engines[9].renders == 1);
    CHECK(Profiler::windowPercentileTenths(closed, 990) == 100);
    CHECK(winStore[1].audio.blocks == 51);

    // main loop takes it: formatted into a slot, cleared, handed back
    w->update(false);
    CHECK(!w->handoffDone());
    CHECK(winStore[0].audio.blocks == 0);
    CHECK(w->reportSlot(0)->used);
    const std::string rep1(w->reportSlot(0)->text, w->reportSlot(0)->used ? w->reportSlot(0)->length : 0);
    CHECK(rep1.find("audio_blocks: 500 (histogram total 500)") != std::string::npos);
    CHECK(rep1.find("allocation_failures: 1") != std::string::npos);
    CHECK(rep1.find("crafty 1") != std::string::npos);
    CHECK(rep1.find("reese 1") != std::string::npos);

    // T12 (IR-007): blocks over 200 % land in the overflow bin and are reported as such
    for (int i = 0; i < 10; i++)
        runBlock(w, P * 5 / 2, 0);
    w->requestClose("test-2");
    runBlock(w, 1000, 0);
    CHECK(w->handoffDone());
    const Profiler::Window& w2 = winStore[1];
    CHECK(w2.histogram[Profiler::kHistOverflow] == 10);
    CHECK(Profiler::windowPercentileTenths(w2, 1000) == Profiler::kPercentileOverflow);
    w->update(false);
    const Profiler::ReportSlot* s2 = w->reportSlot(1);
    CHECK(s2 != nullptr && s2->used);
    const std::string rep2(s2->text, s2->used ? s2->length : 0);
    CHECK(rep2.find("blocks_over_200_pct: 10") != std::string::npos);
    CHECK(rep2.find(">200.0 (overflow bin)") != std::string::npos);

    // T13 (IR-003): both slots full -> the next closed window is counted as dropped
    w->requestClose("test-3");
    runBlock(w, 1000, 0);
    w->update(false);
    CHECK(w->telemetry().reportsDropped == 1);
    CHECK(w->telemetry().windowsClosed == 3);
    // A boundary that arrives while one is pending is merged and counted
    w->requestClose("a");
    w->requestClose("b");
    CHECK(w->telemetry().boundaryMerges == 1);
    runBlock(w, 1000, 0);
    w->update(false);

    // T14 (IR-004): no writes while playing; not-ready costs no attempt; failures retry
    // three times, then are counted as lost; success frees the slot
    w->update(true); // playing (also closes a window: slots full -> dropped)
    sink.appendCalls = 0;
    w->serviceReport();
    CHECK(sink.appendCalls == 0); // playing: nothing written
    w->update(false);             // stopped again
    sink.isReady = false;
    w->serviceReport();
    CHECK(sink.appendCalls == 0);
    sink.isReady = true;
    sink.failNext = 3;
    w->serviceReport(); // attempt 1 fails
    CHECK(w->telemetry().writeFailures == 1);
    w->serviceReport(); // too soon: waits for the retry time
    CHECK(sink.appendCalls == 1);
    ft.ms += 2001;
    w->serviceReport(); // attempt 2 fails
    ft.ms += 2001;
    w->serviceReport(); // attempt 3 fails -> lost
    CHECK(w->telemetry().writeFailures == 3);
    CHECK(w->telemetry().reportsLost == 1);
    w->serviceReport(); // the other slot succeeds
    CHECK(sink.stored.size() == 1);
    CHECK(w->telemetry().reportsWritten == 1);
    CHECK(!sink.stored.empty() && sink.stored[0].find("=== Twisted perf record") != std::string::npos);

    // T15: forced handoff when the audio interrupt does not run for a second
    for (int guard = 0; guard < 10 && (w->closeIsPending() || w->handoffDone()); guard++)
    {
        runBlock(w, 1000, 0);
        w->update(false);
    }
    CHECK(!w->closeIsPending());
    w->serviceReport();
    w->serviceReport();
    w->requestClose("no-audio");
    ft.ms += 1500;
    w->update(false); // no blocks ran
    CHECK(w->telemetry().forcedHandoffs == 1);
    CHECK(!w->closeIsPending());

    // T17 (IR-009): a failed write followed by a retry leaves one complete record and
    // no duplicate; a record given up on is detected as broken, not accepted
    {
        FakeSink s9;
        w->setReportSink(&s9);
        for (int guard = 0; guard < 10 && (w->closeIsPending() || w->handoffDone()); guard++)
        {
            runBlock(w, 1000, 0);
            w->update(false);
        }
        for (int i = 0; i < 4; i++) // flush older reports first
            w->serviceReport();
        s9.file.clear();
        s9.stored.clear();
        w->setRunLabel("B03 run 1");
        w->requestClose("t17-a");
        runBlock(w, 1000, 0);
        w->update(false);
        w->requestClose("t17-b");
        runBlock(w, 1000, 0);
        w->update(false);
        s9.failNext = 1;
        w->serviceReport(); // record 1: half written, fails
        ft.ms += 2001;
        w->serviceReport(); // record 1: rewritten at the same offset
        w->serviceReport(); // record 2
        int broken = 0;
        CHECK(validRecords(s9.file, &broken) == 2);
        CHECK(broken == 0);
        // the label names the window opened by the boundary it was set before (t17-a)
        CHECK(s9.stored.size() == 2 && s9.stored[1].find("t17-a -> t17-b, label \"B03 run 1\"") != std::string::npos);
        CHECK(s9.stored[0].find("label \"\"") != std::string::npos);
        // a record that fails three times stays partial and is rejected
        w->requestClose("t17-c");
        runBlock(w, 1000, 0);
        w->update(false);
        s9.failNext = 3;
        for (int i = 0; i < 3; i++)
        {
            w->serviceReport();
            ft.ms += 2001;
        }
        w->requestClose("t17-d");
        runBlock(w, 1000, 0);
        w->update(false);
        w->serviceReport();
        CHECK(validRecords(s9.file, &broken) == 3);
        CHECK(broken == 1);
        CHECK(s9.file.find("lost 1") != std::string::npos || s9.file.find("lost 2") != std::string::npos);
        CHECK(Profiler::crc32("123456789", 9) == 0xCBF43926u);
        if (const char* dump = getenv("TW_PERF_DUMP")) // input for the analysis-tool test
        {
            FILE* fh = fopen(dump, "wb");
            if (fh != nullptr)
            {
                fwrite(s9.file.data(), 1, s9.file.size(), fh);
                fclose(fh);
            }
        }

        // T18 (IR-010): separate durations and the boundary skew are reported
        const std::string& last = s9.stored.back();
        CHECK(last.find("audio_window_ms:") != std::string::npos);
        CHECK(last.find("main_window_ms:") != std::string::npos);
        CHECK(last.find("boundary_skew_us: open") != std::string::npos);
        w->setReportSink(&sink);
    }

    // T19 (IR-011): the forced handoff keeps the audio interrupt's enable state
    {
        for (int guard = 0; guard < 10 && (w->closeIsPending() || w->handoffDone()); guard++)
        {
            runBlock(w, 1000, 0);
            w->update(false);
        }
        const uint32_t forcedBefore = w->telemetry().forcedHandoffs;
        fakeAudioIrqEnabled = false; // someone else turned it off
        fakeEnableCalls = fakeDisableCalls = 0;
        w->requestClose("irq-off");
        ft.ms += 1500;
        w->update(false);
        CHECK(w->telemetry().forcedHandoffs == forcedBefore + 1);
        CHECK(fakeEnableCalls == 0 && fakeDisableCalls == 0);
        CHECK(!fakeAudioIrqEnabled);
        fakeAudioIrqEnabled = true;
        w->requestClose("irq-on");
        ft.ms += 1500;
        w->update(false);
        CHECK(w->telemetry().forcedHandoffs == forcedBefore + 2);
        CHECK(fakeDisableCalls == 1 && fakeEnableCalls == 1 && fakeAudioIrqEnabled);
    }

    // T22 (IR-013, review 06): before the external RAM storage is attached, every entry point the audio
    // interrupt and the main loop can reach must leave it alone. A profiler with a timer but no storage is the
    // state the firmware is in from power-on until Profiler::init has cleared and attached the storage.
    {
        Profiler* early = make();
        twProfilerHostSetup(early, &ft);
        CHECK(early->reportSlot(0) == nullptr);
        for (int i = 0; i < 4; i++)
        {
            runBlock(early, 1000, 100);
            early->engineRendered(3, 1234);
            early->sdStreamServiced(10, 20);
            early->mainLoopBegin();
            early->addMainTime(Profiler::kMainFileManager, 50);
            early->markBoundary("early");
            early->setRunLabel("early");
            early->update(i & 1);
            early->serviceReport();
        }
        CHECK(early->pendingReports() == 0);
        CHECK(!early->handoffDone());
        CHECK(early->reportSlot(0) == nullptr);
    }

    // T21 (perf P2, TWP-042): the scratch buffer watch
    {
        twScratchUse(TW_SCRATCH_PTFX_CODE);        // before the watch is switched on: must be ignored (IR-013)
        twScratchWatchReset();                     // what Profiler::init does once external RAM is usable
        twScratchUse(TW_SCRATCH_PTFX_CODE);        // a plug-in is loaded
        twScratchUse(TW_SCRATCH_PTFX_WORK);        // and run: fine
        twScratchUse(TW_SCRATCH_PROJECT_BROWSER);  // the browser writes over the code area
        twScratchUse(TW_SCRATCH_PTFX_WORK);        // run again with no reload: flagged
        twScratchUse(TW_SCRATCH_PTFX_CODE);        // reloaded
        twScratchUse(TW_SCRATCH_PTFX_WORK);        // fine again
        fakeStreamActive = 1;
        twScratchUse(TW_SCRATCH_PATCH_LIST);       // taken while a preview stream is running: flagged
        twScratchUse(TW_SCRATCH_SD_STREAM);
        fakeStreamActive = 0;
        Profiler* sc = make();
        twProfilerHostSetup(sc, &ft);
        sc->attachStorage(winStore, slotStore);
        sc->requestClose("scratch");
        runBlock(sc, 1000, 0);
        sc->update(false);
        const std::string rs(sc->reportSlot(0)->text, sc->reportSlot(0)->used ? sc->reportSlot(0)->length : 0);
        CHECK(rs.find("scratch_buffer_since_boot: stream 1, project_browser 1, patch_list 1, ptfx_scan 0, "
                      "ptfx_code 2, ptfx_work 3, export 0; used_while_stream_active 1; "
                      "ptfx_code_area_reused 2; ptfx_run_after_reuse 1") != std::string::npos);
        CHECK(rs.find("=== end ") != std::string::npos); // still fits its slot
    }

    // T20 (perf P5): SD stream service time and the gap between services
    {
        Profiler* sd = make();
        twProfilerHostSetup(sd, &ft);
        sd->attachStorage(winStore, slotStore);
        sd->sdStreamServiced(1000, 1600);       // 1 us long
        sd->sdStreamServiced(601600, 602200);   // 1000 us after the last one ended
        sd->sdStreamServiced(602200 + 6000, 602200 + 6600); // 10 us gap
        sd->requestClose("sd");
        runBlock(sd, 1000, 0);
        sd->update(false);
        const std::string rs(sd->reportSlot(0)->text, sd->reportSlot(0)->used ? sd->reportSlot(0)->length : 0);
        CHECK(rs.find("  sd_stream 1.0 1.0 3") != std::string::npos);
        CHECK(rs.find("  sd_stream_gap 1000.0 505.0 2") != std::string::npos);
    }

    // T16 (IR-005): calibration runs the real start / stop code (counting timer reads)
    {
        Profiler* cal = make();
        twProfilerHostSetup(cal, &ft);
        ft.autoStep = 7;
        const uint64_t readsBefore = ft.reads;
        cal->calibrate();
        ft.autoStep = 0;
        // 256 empty pairs + 4 x 256 timed blocks (2 reads around + 2 inside) + 256 engine pairs
        CHECK(ft.reads - readsBefore >= 256u * 2u + 4u * 256u * 4u + 256u * 2u);
        cal->attachStorage(winStore, slotStore);
        cal->requestClose("cal");
        runBlock(cal, 1000, 0);
        cal->update(false);
        const std::string rc(cal->reportSlot(0)->text, cal->reportSlot(0)->used ? cal->reportSlot(0)->length : 0);
        const size_t at = rc.find("profiler_cost_cycles min/mean");
        CHECK(at != std::string::npos);
        if (at != std::string::npos)
            printf("calibration line (host, fake timer): %s\n", rc.substr(at, rc.find("\r\n", at) - at).c_str());
    }
#endif

#ifdef TW_SELFTEST_BREAK
    CHECK(!"deliberate failure for the CI self-test");
#endif
    printf(fails ? "%d FAILED\n" : "all profiler checks passed\n", fails);
    return fails != 0;
}
