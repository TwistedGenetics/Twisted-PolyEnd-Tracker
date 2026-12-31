#include "Profiler.h"
#include "config.h"
#include "limits.h"
#include "log.h"
#include "malloc.h"
#include <polyassert.h>

#include "DisplayTelemetry.h"
#include "Platform.h"
#include "Tracker.h"
#include "math.h"
#if defined(FEATURE_SYNTH) && defined(__arm__)
#include "psyn/PsynEngine.h"
#endif
#include <algorithm>
#include <atomic>
#include <stdio.h>
#include <string.h>
#include <vector>

#ifdef TWISTED_PERF
#include "interruptsControl.h"
#endif
#include "TwistedCrash.h"
#include "TwistedHeap.h"
#if defined(PLATFORM_IMX) && defined(FEATURE_SYNTH) && defined(TWISTED_PERF) && defined(TWISTED_CR_STAGES) && !defined(TW_PROFILER_NO_STACK_SCAN)
extern "C" { volatile unsigned long long twCrProf[8]; }
#endif

#ifdef PLATFORM_IMX
#include <cr_section_macros.h>
// Twisted: perf data stays out of DTC, whose free space is the stack's overflow
// margin (MEMORY_BUDGET.md). SRAM_OC .bss is zeroed by the reset handler.
// IR-013: nothing may be placed in external RAM .bss or .data. The reset handler
// zeroes and copies those before main(), and the SDRAM controller is only set up
// in main() (BOARD_InitBootPeripherals). External RAM data is NOINIT, like every
// other SDRAM object in the firmware, and is cleared by hand once SDRAM is running.
#define TW_PERF_OC_BSS     __BSS(SRAM_OC)
#define TW_PERF_EXT_NOINIT __NOINIT(EXTERNAL_RAM)
#else
#define TW_PERF_OC_BSS
#define TW_PERF_EXT_NOINIT
#endif

// extern uint32_t _estack;
extern "C"
{
    extern void _vStackTop(void); // symbols from linker script
    extern void _vStackBase(void);
}
Profiler* Profiler::instance = nullptr;

#ifdef TW_PROFILER_TEST_HOOK
void TW_PROFILER_TEST_HOOK(Profiler* p);      // host test: runs inside the writer's bracket
#endif
#ifdef TW_PROFILER_TEST_READ_HOOK
void TW_PROFILER_TEST_READ_HOOK(Profiler* p); // host test: runs between copy and re-check
#endif

TW_PERF_OC_BSS TwPerfCounters twPerfCounters;

extern "C" __attribute__((noinline)) void twPerfCount(volatile uint32_t* counter)
{
    // LDREX/STREX on Cortex-M4/M7: safe against every interrupt priority, no masking
    __atomic_fetch_add(counter, 1u, __ATOMIC_RELAXED);
}

#ifdef TWISTED_PERF
// Shared scratch buffer watch (TWP-042); see TwistedPerf.h. Since boot.
namespace
{
struct ScratchWatch
{
    uint32_t uses[TW_SCRATCH_OWNERS];
    uint32_t usedWhileStreamActive[TW_SCRATCH_OWNERS];
    uint32_t pluginCodeAreaReused;   // another user wrote from offset 0 while plug-in code was loaded
    uint32_t pluginRunAfterReuse;    // the plug-in work area was handed out after that, with no reload
    bool pluginCodeLoaded;
    bool pluginCodeStale;
};
TW_PERF_EXT_NOINIT ScratchWatch scratchWatch;
TW_PERF_OC_BSS bool scratchWatchReady; // set by Profiler::init, after scratchWatch is cleared
} // namespace

extern "C" void twScratchWatchReset(void)
{
    memset(static_cast<void*>(&scratchWatch), 0, sizeof(scratchWatch));
    scratchWatchReady = true;
}

extern "C" void twScratchUse(int owner)
{
    if (owner < 0 || owner >= TW_SCRATCH_OWNERS || !scratchWatchReady)
        return;
    ScratchWatch& w = scratchWatch;
    w.uses[owner]++;
    if (owner != TW_SCRATCH_SD_STREAM && twSdStreamActive())
        w.usedWhileStreamActive[owner]++;
    switch (owner)
    {
        case TW_SCRATCH_PTFX_CODE:
            w.pluginCodeLoaded = true;
            w.pluginCodeStale = false;
            break;
        case TW_SCRATCH_PTFX_WORK:
            if (w.pluginCodeStale)
                w.pluginRunAfterReuse++;
            break;
        default: // every other user writes from offset 0, over the plug-in code area
            if (w.pluginCodeLoaded && !w.pluginCodeStale)
            {
                w.pluginCodeStale = true;
                w.pluginCodeAreaReused++;
            }
            break;
    }
}
#endif

// Orders memory accesses against the audio interrupt (same core, so the compiler is
// the only thing that could reorder them).
static inline void interruptFence()
{
    std::atomic_signal_fence(std::memory_order_seq_cst);
}

void Profiler::init()
{
    // allocate and then free all available memory for malloc to claim all space
    // from sbrk, so that mallinfo data includes all of it

    std::vector<void*> allocations;
    allocations.reserve(128);
    size_t allocSize = 4096;
    do
    {
        void* buf = malloc(allocSize);
        if (buf != nullptr)
        {
            allocations.push_back(buf);
        }
        else
        {
            allocSize /= 2;
        }
    } while (allocSize > 16);

    std::for_each(std::rbegin(allocations), std::rend(allocations), [](void* buf) { free(buf); });
    allocations.clear();
    allocations.shrink_to_fit();

    struct mallinfo mi = mallinfo();
    (void)mi;
    LOGF(
      "memory on init: arena: %d, allocated: %d, free: %d\r\n", mi.arena, mi.uordblks, mi.fordblks);

    Platform* platform = Tracker::getInstance()->getPlatform();
    if (platform != nullptr && platform->getTimer() != nullptr)
    {
        cyclesPerMicro = std::max<uint32_t>(platform->getTimer()->clockCyclesPerUs(), 1u);
        setPeriod(AUDIO_BLOCK_SAMPLES);
        clearStats(stats);
#ifdef TWISTED_PERF
        static TW_PERF_EXT_NOINIT Window windowStore[2];
        static TW_PERF_EXT_NOINIT ReportSlot slotStore[kReportSlots];
        // NOINIT: cleared here, after the SDRAM controller is running (IR-013).
        // Review 06: nothing may use this storage before it is cleared and attached. The audio interrupt reaches
        // it only through `windows` / `slots`, which are null until attachStorage() below. Detach first, so that
        // this also holds if init() were ever called a second time.
        timer = nullptr;
        windows = nullptr;
        slots = nullptr;
        interruptFence();
        memset(static_cast<void*>(windowStore), 0, sizeof(windowStore));
        memset(static_cast<void*>(slotStore), 0, sizeof(slotStore));
        twScratchWatchReset();
        timer = nullptr; // nothing measured until set up
        attachStorage(windowStore, slotStore);
        timer = platform->getTimer();
        calibrate();
        timer = nullptr;
        windowStartMs = msNow();
#endif
        // Set last: the audio interrupt only measures once the timer is known
        interruptFence();
        timer = platform->getTimer();
    }

    resetMeasuringAudio();
}

size_t Profiler::freeRamBytes()
{
#if defined(PLATFORM_IMX) && !defined(TW_PROFILER_NO_STACK_SCAN)
    uint32_t freeBytes = 0;
    return twHeapCheck(&freeBytes) ? freeBytes : 0; // TWP-067: 0 when the list is damaged
#else
    return mallinfo().fordblks;
#endif
}

size_t Profiler::maxStackBytes()
{
#if defined(PLATFORM_IMX) && !defined(TW_PROFILER_NO_STACK_SCAN)
    const uint8_t* base = (uint8_t*)&_vStackBase;
    const uint8_t* top = (uint8_t*)&_vStackTop;

    const uint8_t* addr = top - 1;

    int watermarksCounter = 0;
    static constexpr int kConsecutiveWatermarksToSuccess = 3;
    while (addr >= base)
    {

        if (*addr-- == kStackWatermark)
        {
            watermarksCounter++;
        }
        else
        {
            watermarksCounter = 0;
        }

        if (watermarksCounter == kConsecutiveWatermarksToSuccess)
        {
            break;
        }
    }

    return (size_t)(top - addr) - watermarksCounter;
#else
    return 0;
#endif
}

float Profiler::audioSampleRate()
{
    // Exact hardware I2S sample rate (see TrackerImpl::updateAudioBuffers):
    // - IMX (Tracker+ and Tracker Mini): 44100.0 Hz
    // - MK66 (Original Tracker): 180 MHz * 16 / 255 / 256 = 44117.6470588 Hz
#ifdef PLATFORM_IMX
    return 44100.0f;
#else
    return 44117.6470588f;
#endif
}

uint32_t Profiler::cycles()
{
    Timer* t = timer;
    return t != nullptr ? t->clockCycles() : 0;
}

uint32_t Profiler::cyclesPerUs()
{
    return cyclesPerMicro;
}

uint32_t Profiler::periodCyclesFor(uint32_t cpuPerUs, int blockSamples)
{
    if (blockSamples <= 0)
    {
        blockSamples = AUDIO_BLOCK_SAMPLES;
    }
    const double cyclesPerSecond = (double)cpuPerUs * 1000000.0;
    const uint32_t p = (uint32_t)(cyclesPerSecond * blockSamples / audioSampleRate() + 0.5);
    return p != 0 ? p : 1;
}

// Audio interrupt (inside the sequence bracket), or before the audio starts
void Profiler::setPeriod(int blockSamples)
{
    if (blockSamples <= 0)
    {
        blockSamples = AUDIO_BLOCK_SAMPLES;
    }
    periodSamples = blockSamples;
    periodCycles = periodCyclesFor(cyclesPerMicro, blockSamples);
    ceilingCycles = (uint32_t)(((uint64_t)periodCycles * kCeilingPercent) / 100u);
    // Fast path for the share of the deadline: (cycles * factor) >> 32. Needs the
    // factor to fit in 32 bits, i.e. a period of at least 65536 cycles.
    utilFactor = periodCycles >= 65536u ? (uint32_t)((1ull << 48) / periodCycles) : 0u;
}

uint32_t Profiler::utilOf(uint32_t elapsedCycles) const
{
    if (utilFactor != 0u)
    {
        return (uint32_t)(((uint64_t)elapsedCycles * utilFactor) >> 32);
    }
    const uint64_t u = ((uint64_t)elapsedCycles * kUtilOne) / periodCycles;
    return u > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)u;
}

void Profiler::clearStats(AudioStats& s)
{
    memset(&s, 0, sizeof(s));
    s.minCycles = UINT32_MAX;
    s.minUtil = UINT32_MAX;
    s.minLength = 0xFFFF;
}

void Profiler::resetMeasuringAudio()
{
    resetRequest = true;
}

void Profiler::audioCallbackSkipped()
{
    havePreviousStart = false;
    haveInterval = false;
    measuring = false;
#ifdef TWISTED_PERF
    handoffIfRequested(); // run boundaries still work in render mode
#endif
}

void Profiler::startMeasuringAudio()
{
    Timer* t = timer;
    if (t == nullptr)
    {
        return;
    }

#ifdef TWISTED_PERF
    handoffIfRequested(); // before the timestamp: profiler cost, not audio work
#endif

    if (resetRequest)
    {
        resetRequest = false;
        resetPending = true;        // applied inside the bracket at stop
        havePreviousStart = false;  // an interval across a reset is not counted
    }

    const uint32_t now = t->clockCycles();
    haveInterval = havePreviousStart;
    pendingInterval = now - previousStart; // unsigned: correct across the counter wrap
    previousStart = now;
    havePreviousStart = true;
    startCycles = now;
    marks[0] = marks[1] = marks[2] = now; // a part not marked this block counts as 0
    measuring = true;
}

#ifdef TWISTED_PERF
void Profiler::audioMark(int part)
{
    Timer* t = timer;
    if (measuring && t != nullptr && part >= 0 && part < 3)
        marks[part] = t->clockCycles();
}
#endif

// Audio interrupt: one block into one set of figures
void Profiler::recordBlock(AudioStats& s, uint32_t elapsed, uint32_t util, int blockSamples,
                           bool lengthChanged, bool countInterval, uint32_t intervalPeriod)
{
    s.lastCycles = elapsed;
    s.lastUtil = util;
    if (elapsed < s.minCycles)
        s.minCycles = elapsed;
    if (elapsed > s.maxCycles)
        s.maxCycles = elapsed;
    if (util < s.minUtil)
        s.minUtil = util;
    if (util > s.maxUtil)
        s.maxUtil = util;
    if (elapsed > s.tempMaxCycles)
        s.tempMaxCycles = elapsed;
    if (util > s.tempMaxUtil)
        s.tempMaxUtil = util;
    s.sumCycles += elapsed;
    s.sumUtil += util;
    s.blocks++;
    if (elapsed > periodCycles)
        s.overruns++;
    if (elapsed > ceilingCycles)
        s.overCeiling++;
    if (lengthChanged)
        s.lengthChanges++;
    const uint16_t len = (uint16_t)std::min(blockSamples, 0xFFFF);
    if (len < s.minLength)
        s.minLength = len;
    if (len > s.maxLength)
        s.maxLength = len;
    if (countInterval)
    {
        s.sumIntervalCycles += pendingInterval;
        // The clock check uses only intervals that ran undisturbed: a held-off or late
        // callback says nothing about the processor's speed
        if (pendingInterval > intervalPeriod - intervalPeriod / 4 && pendingInterval < intervalPeriod + intervalPeriod / 4)
        {
            s.clockCycles += pendingInterval;
            s.clockNominal += intervalPeriod;
            s.clockBlocks++;
        }
        if (pendingInterval > s.maxIntervalCycles)
            s.maxIntervalCycles = pendingInterval;
        // The interval spans the previous block, so it is judged by that block's period
        if (pendingInterval > intervalPeriod + intervalPeriod / 2)
            s.lateCallbacks++;
    }
}

void Profiler::stopMeasuringAudio(int blockSamples)
{
    Timer* t = timer;
    if (t == nullptr || !measuring)
    {
        return;
    }
    measuring = false;

    const uint32_t elapsed = t->clockCycles() - startCycles; // unsigned: wrap-safe
    if (blockSamples <= 0)
    {
        blockSamples = AUDIO_BLOCK_SAMPLES;
    }
    const bool lengthChanged = blockSamples != periodSamples;

    // Every write the main loop can read sits inside this bracket (IR-002)
    sequence = sequence + 1; // odd: readers retry
    interruptFence();

    if (resetPending)
    {
        clearStats(stats);
        resetPending = false;
    }
    const uint32_t intervalPeriod = periodCycles; // the previous block's deadline
    if (lengthChanged)
    {
        setPeriod(blockSamples); // each block is judged against its own deadline (IR-008)
    }
    if (tempMaxResetRequest)
    {
        stats.tempMaxCycles = 0;
        stats.tempMaxUtil = 0;
        tempMaxResetRequest = false;
    }
    const uint32_t util = utilOf(elapsed);
#ifdef TW_PROFILER_TEST_HOOK
    TW_PROFILER_TEST_HOOK(this);
#endif
    recordBlock(stats, elapsed, util, blockSamples, lengthChanged, haveInterval, intervalPeriod);

    interruptFence();
    sequence = sequence + 1; // even: stable

#if defined(FEATURE_SYNTH) && defined(__arm__)
    twpsyn::audioBlock(elapsed, periodCycles); // Twisted (CE-009): all plugins and the rest of the audio together
#endif

#ifdef TWISTED_PERF
    Window* w = windows;
    if (w != nullptr)
    {
        Window& win = w[activeWindow];
        recordBlock(win.audio, elapsed, util, blockSamples, lengthChanged, haveInterval,
                    intervalPeriod);
        win.periodCycles = periodCycles;
        uint32_t bin = util >= 2u * kUtilOne ? kHistOverflow : (util * 200u) >> 16;
        if (bin > kHistOverflow)
        {
            bin = kHistOverflow;
        }
        win.histogram[bin]++;
        // the parts of the block (audioMark): MIDI, sequencer, engine update, render
        uint32_t part[4];
        part[0] = marks[0] - startCycles;
        part[1] = marks[1] - marks[0];
        part[2] = marks[2] - marks[1];
        part[3] = elapsed - (marks[2] - startCycles);
        for (int i = 0; i < 4; i++)
        {
            if (part[i] > win.partMax[i])
                win.partMax[i] = part[i];
        }
        if (elapsed > win.peakTotal)
        {
            win.peakTotal = elapsed;
            for (int i = 0; i < 4; i++)
                win.peakParts[i] = part[i];
        }
    }
#endif
    haveInterval = false;
}

bool Profiler::getAudioSnapshot(AudioSnapshot& out)
{
    // The audio interrupt can only interrupt this loop, never the other way round,
    // so a few retries are always enough in the firmware.
    for (int attempt = 0; attempt < 16; attempt++)
    {
        const uint32_t before = sequence;
        interruptFence();
        if ((before & 1u) != 0u)
        {
            continue;
        }
        AudioSnapshot copy;
        static_cast<AudioStats&>(copy) = stats;
        copy.periodCycles = periodCycles;
#ifdef TW_PROFILER_TEST_READ_HOOK
        TW_PROFILER_TEST_READ_HOOK(this);
#endif
        interruptFence();
        if (sequence == before)
        {
            if (copy.blocks == 0)
            {
                return false;
            }
            out = copy;
            return true;
        }
    }
    return false;
}

int Profiler::toPercent(uint32_t util)
{
    return (int)(((uint64_t)util * 100u) >> 16);
}

void Profiler::getAudioProcessingUsageUs(AudioProcessorUsage& usage, bool resetTempMaximum)
{
    AudioSnapshot s;
    if (!getAudioSnapshot(s))
    {
        usage = AudioProcessorUsage{0, 0, 0, 0, 0};
        return;
    }
    const uint32_t cpu = cyclesPerMicro;
    usage.average = (int)((s.sumCycles / s.blocks) / cpu);
    usage.last = (int)(s.lastCycles / cpu);
    usage.maximum = (int)(s.maxCycles / cpu);
    usage.minimum = (int)(s.minCycles / cpu);
    usage.tempMaximum = (int)(s.tempMaxCycles / cpu);

    if (resetTempMaximum)
    {
        tempMaxResetRequest = true;
    }
}

void Profiler::getAudioProcessingUsagePercent(AudioProcessorUsage& usage, bool resetTempMaximum)
{
    AudioSnapshot s;
    if (!getAudioSnapshot(s))
    {
        usage = AudioProcessorUsage{0, 0, 0, 0, 0};
        return;
    }
    usage.average = toPercent((uint32_t)(s.sumUtil / s.blocks));
    usage.last = toPercent(s.lastUtil);
    usage.maximum = toPercent(s.maxUtil);
    usage.minimum = toPercent(s.minUtil);
    usage.tempMaximum = toPercent(s.tempMaxUtil);

    if (resetTempMaximum)
    {
        tempMaxResetRequest = true;
    }
}

#ifdef TWISTED_PERF

#ifndef FW_BUILD_TAG
#define FW_BUILD_TAG "unknown"
#endif

void Profiler::clearWindow(Window& w)
{
    memset(&w, 0, sizeof(w));
    clearStats(w.audio);
}

void Profiler::attachStorage(Window* pair, ReportSlot* reportSlots)
{
    if (pair != nullptr)
    {
        clearWindow(pair[0]);
        clearWindow(pair[1]);
        pair[0].allocFailStart = pair[0].allocFailEnd = twPerfCounters.audioAllocFail;
        pair[0].streamMissStart = pair[0].streamMissEnd = twPerfCounters.streamMissSamples;
        pair[0].periodCycles = periodCycles;
    }
    activeWindow = 0;
    closedWindow = 1;
    closeRequest = false;
    closedReady = false;
    windows = pair;
    slots = reportSlots;
    if (slots != nullptr)
    {
        memset(slots, 0, sizeof(ReportSlot) * kReportSlots);
    }
    syncFillStart = twPerfCounters.streamSyncFill;
    syncFallbackStart = twPerfCounters.streamSyncFallback;
    stopCountStart = twPerfCounters.audioStopCount;
    irqOffCountStart = twPerfCounters.audioIrqOffCount;
    irqOffHandlerStart = twPerfCounters.audioIrqOffFromHandler;
}

// Audio interrupt, or the main loop with the audio interrupt held off
void Profiler::swapWindows()
{
    const uint8_t a = activeWindow;
    Window& old = windows[a];
    Window& next = windows[a ^ 1u];
    const uint32_t allocFail = twPerfCounters.audioAllocFail;
    const uint32_t streamMiss = twPerfCounters.streamMissSamples;
    old.allocFailEnd = allocFail;
    old.streamMissEnd = streamMiss;
    old.closeCycles = cycles();
    next.allocFailStart = allocFail;
    next.streamMissStart = streamMiss;
    next.periodCycles = periodCycles;
    closedWindow = a;
    activeWindow = a ^ 1u;
    interruptFence();
    closeRequest = false;
    closedReady = true;
}

// Audio interrupt: O(1), the main loop has already cleared the inactive window
void Profiler::handoffIfRequested()
{
    if (windows != nullptr && closeRequest && !closedReady)
    {
        swapWindows();
    }
}

void Profiler::engineRendered(int instrumentTypeId, uint32_t renderCycles)
{
    Window* w = windows;
    if (w == nullptr || instrumentTypeId < 0 || instrumentTypeId >= kEngineSlots)
    {
        return;
    }
    EngineStat& e = w[activeWindow].engines[instrumentTypeId];
    e.sumCycles += renderCycles;
    if (renderCycles > e.maxCycles)
    {
        e.maxCycles = renderCycles;
    }
    e.renders++;
}

void Profiler::voiceRendered(int instrumentTypeId, uint32_t renderCycles)
{
    Window* w = windows;
    if (w == nullptr || instrumentTypeId < 0 || instrumentTypeId >= kEngineSlots)
    {
        return;
    }
    EngineStat& e = w[activeWindow].engines[instrumentTypeId];
    e.sumVoiceCycles += renderCycles;
    e.voiceRenders++;
}

#if defined(PLATFORM_IMX) && !defined(TW_PROFILER_NO_STACK_SCAN) // the Tracker itself, not the host tests
extern "C" uint32_t twPerfNow(void) { return Profiler::getInstance()->cycles(); }
extern "C" void twPerfVoice(int instrumentTypeId, uint32_t cycles)
{
    if (!AudioStream::renderMode)
    {
        Profiler::getInstance()->voiceRendered(instrumentTypeId, cycles);
    }
}
#endif

uint32_t Profiler::msNow()
{
    Timer* t = timer;
    if (t == nullptr)
    {
        Platform* platform = Tracker::getInstance() != nullptr ? Tracker::getInstance()->getPlatform()
                                                               : nullptr;
        t = platform != nullptr ? platform->getTimer() : nullptr;
    }
    return t != nullptr ? t->millis() : 0;
}

// Keeps the compiler from dropping or merging the work being timed (IR-005)
static inline void keepWork(void* p)
{
    __asm__ volatile("" : : "r"(p) : "memory");
}

static void addCost(uint32_t c, uint32_t& minC, uint64_t& sum)
{
    if (c < minC)
        minC = c;
    sum += c;
}

// Cost of the measuring itself, by running the real start / stop code on a separate
// instance with the same timer. Nothing the audio interrupt owns is touched.
void Profiler::calibrate()
{
    static constexpr int kRuns = 256;
    Window* calWindows = static_cast<Window*>(malloc(2 * sizeof(Window)));
    Profiler* cal = new Profiler;
    if (cal == nullptr || calWindows == nullptr || timer == nullptr)
    {
        delete cal;
        free(calWindows);
        calibrated = false;
        return;
    }
    cal->timer = timer;
    cal->cyclesPerMicro = cyclesPerMicro;
    cal->setPeriod(AUDIO_BLOCK_SAMPLES);
    clearStats(cal->stats);
    cal->resetRequest = false;

    uint32_t emptyMin = UINT32_MAX;
    for (int i = 0; i < kRuns; i++)
    {
        const uint32_t a = cycles();
        keepWork(cal);
        const uint32_t b = cycles();
        emptyMin = std::min(emptyMin, b - a);
    }
    emptyRegionCycles = emptyMin;

    auto measure = [&](Cost& cost, auto&& before) {
        uint32_t minC = UINT32_MAX;
        uint64_t sum = 0;
        for (int i = 0; i < kRuns; i++)
        {
            before();
            keepWork(cal);
            const uint32_t a = cycles();
            cal->startMeasuringAudio();
            cal->stopMeasuringAudio(AUDIO_BLOCK_SAMPLES);
            keepWork(cal);
            const uint32_t b = cycles();
            const uint32_t d = b - a;
            addCost(d > emptyMin ? d - emptyMin : 0u, minC, sum);
        }
        cost.minCycles = minC;
        cost.meanCycles = (uint32_t)(sum / kRuns);
    };

    // Release-build path: meter only
    cal->windows = nullptr;
    measure(costMeter, [] {});

    // Developer path: meter + window + histogram
    cal->attachStorage(calWindows, nullptr);
    measure(costFull, [] {});

    // A block that also takes a window handoff
    measure(costHandoff, [&] {
        cal->closedReady = false;
        cal->closeRequest = true;
    });

    // A block that also applies a meter reset
    measure(costReset, [&] { cal->resetRequest = true; });

    // One engine time record
    {
        uint32_t minC = UINT32_MAX;
        uint64_t sum = 0;
        for (int i = 0; i < kRuns; i++)
        {
            keepWork(cal);
            const uint32_t a = cycles();
            cal->engineRendered(10, 1000u + (uint32_t)i);
            keepWork(cal);
            const uint32_t b = cycles();
            const uint32_t d = b - a;
            addCost(d > emptyMin ? d - emptyMin : 0u, minC, sum);
        }
        costEngine.minCycles = minC;
        costEngine.meanCycles = (uint32_t)(sum / kRuns);
    }

    cal->windows = nullptr;
    cal->timer = nullptr;
    delete cal;
    free(calWindows);
    calibrated = true;
}

void Profiler::mainLoopBegin()
{
    const uint32_t now = cycles();
    if (haveMainLoopStart)
    {
        addMainTime(kMainLoopPeriod, now - mainLoopStart);
    }
    mainLoopStart = now;
    haveMainLoopStart = true;
}

void Profiler::addMainTime(MainSlot slot, uint32_t cyclesValue)
{
    MainStat& m = mainStats[slot];
    if (cyclesValue > m.maxCycles)
    {
        m.maxCycles = cyclesValue;
    }
    m.sumCycles += cyclesValue;
    m.count++;
}

void Profiler::sdStreamServiced(uint32_t startCycles, uint32_t endCycles)
{
    addMainTime(kMainSdStream, endCycles - startCycles);
    if (haveSdService)
    {
        addMainTime(kMainSdStreamGap, startCycles - lastSdServiceEnd);
    }
    lastSdServiceEnd = endCycles;
    haveSdService = true;
}

uint32_t Profiler::windowPercentileTenths(const Window& w, uint32_t permille)
{
    uint64_t total = 0;
    for (uint32_t i = 0; i < kHistBins; i++)
    {
        total += w.histogram[i];
    }
    if (total == 0)
    {
        return 0;
    }
    // Smallest bin whose cumulative count reaches the wanted share
    const uint64_t wanted = (total * permille + 999u) / 1000u;
    uint64_t running = 0;
    for (uint32_t i = 0; i < kHistBins; i++)
    {
        running += w.histogram[i];
        if (running >= wanted)
        {
            return i == kHistOverflow ? kPercentileOverflow : (i + 1u) * 5u; // upper bin edge
        }
    }
    return kPercentileOverflow;
}

void Profiler::watchMemory()
{
#if defined(PLATFORM_IMX) && !defined(TW_PROFILER_NO_STACK_SCAN)
    // TWP-067: mallinfo() follows the allocator's free list unchecked: on Build B it faulted
    // there and reported 1.7 GB free. The checked walk reports a damaged list instead.
    uint32_t freeBytes = 0;
    if (!twHeapCheck(&freeBytes))
    {
        twCrashHeapDamaged(twHeapStats.badAddr, __builtin_return_address(0));
        return;
    }
    heapFreeNow = freeBytes;
#else
    heapFreeNow = mallinfo().fordblks;
#endif
    if (heapFreeNow < heapFreeMin)
    {
        heapFreeMin = heapFreeNow;
    }
    stackMax = std::max(stackMax, maxStackBytes());
}

void Profiler::requestClose(const char* reason)
{
    if (windows == nullptr)
    {
        return;
    }
    if (closePending)
    {
        reportTelemetry.boundaryMerges++;
        return;
    }
    closePending = true;
    closeReason = reason;
    closeRequestMs = msNow();
    memcpy(pendingLabel, runLabel, sizeof(pendingLabel));
    runLabel[0] = 0; // a label names one window only
    interruptFence();
    closeRequest = true;
}

void Profiler::update(bool playing)
{
    playingNow = playing;
    const uint32_t now = msNow();
    if (now - lastWatchMs >= 1000u)
    {
        lastWatchMs = now;
        watchMemory();
    }

    if (closedReady)
    {
        takeClosedWindow();
    }
    else if (closePending && closeRequest && now - closeRequestMs > 1000u)
    {
        // The audio interrupt has not run for a second. Swap here. If the audio
        // interrupt is enabled it is held off for a few instructions and then enabled
        // again; if something else had disabled it, it is left disabled (IR-011).
        // This runs from the main loop (thread mode), never inside another
        // audio-interrupt-off section: TrackerImpl::update() calls it at top level.
        const bool audioIrqWasEnabled = isAudioInterruptEnabled();
        if (audioIrqWasEnabled)
        {
            DISABLE_AUDIO_INTERRUPTS();
        }
        if (closeRequest && !closedReady)
        {
            swapWindows();
            reportTelemetry.forcedHandoffs++;
        }
        if (audioIrqWasEnabled)
        {
            ENABLE_AUDIO_INTERRUPTS();
        }
        takeClosedWindow();
    }

    // Run boundaries: every window ends in exactly one report (or a counted loss)
    static constexpr uint32_t kStoppedWindowMs = 120000u;
    if (playing != wasPlaying)
    {
        requestClose(playing ? "play-start" : "play-stop");
    }
    else if (!playing && !closePending && now - windowStartMs >= kStoppedWindowMs)
    {
        requestClose("stopped-120s");
    }
    wasPlaying = playing;
}

// Main loop: the closed window is the audio interrupt's no longer, until handed back
void Profiler::takeClosedWindow()
{
    Window& w = windows[closedWindow];
    const uint32_t takeCycles = cycles();
    takeMs = msNow();
    // Short (well under the 7 s counter wrap at 600 MHz) unless the main loop stalled
    closeSkewCycles = takeCycles - w.closeCycles;
    if (bootId == 0)
    {
        bootId = crc32(&takeCycles, sizeof(takeCycles), takeMs ^ 0x7769u) | 1u;
    }
    watchMemory();
    reportTelemetry.windowsClosed++;
    windowNumber++;

    ReportSlot* slot = nullptr;
    if (slots != nullptr)
    {
        for (int i = 0; i < kReportSlots; i++)
        {
            if (!slots[i].used)
            {
                slot = &slots[i];
                break;
            }
        }
    }
    if (slot != nullptr)
    {
        formatReport(w, slot->text, kReportCap, slot->length);
        slot->order = slotOrder++;
        slot->attempts = 0;
        slot->fileOffset = kNoOffset;
        slot->nextTryMs = msNow();
        slot->used = true;
    }
    else
    {
        reportTelemetry.reportsDropped++; // said in the next report that is written
    }

    // Start the next window's main-loop figures
    memset(mainStats, 0, sizeof(mainStats));
    haveMainLoopStart = false;
    haveSdService = false;
    heapFreeMin = heapFreeNow;
    syncFillStart = twPerfCounters.streamSyncFill;
    syncFallbackStart = twPerfCounters.streamSyncFallback;
    irqOffCountStart = twPerfCounters.audioIrqOffCount;
    irqOffHandlerStart = twPerfCounters.audioIrqOffFromHandler;
    stopCountStart = twPerfCounters.audioStopCount;
    twPerfCounters.audioStopMaxCycles = 0;
    twPerfCounters.audioStopMaxCaller = 0;
    twPerfCounters.audioIrqOffMaxCycles = 0; // only written from thread mode, like here
    twPerfCounters.audioIrqOffMaxCaller = 0;
    windowOpenedBy = closeReason;
    windowStartMs = takeMs; // the main-loop window starts here (IR-010)
    windowOpenSkewCycles = closeSkewCycles;
    memcpy(windowLabel, pendingLabel, sizeof(windowLabel));

    // Hand the window back cleared; the interrupt may take it at the next boundary
    clearWindow(w);
    interruptFence();
    closePending = false;
    closedReady = false;
}

static void formatTenths(char* out, size_t cap, uint32_t tenths)
{
    if (tenths == Profiler::kPercentileOverflow)
    {
        snprintf(out, cap, ">200.0 (overflow bin)");
    }
    else
    {
        snprintf(out, cap, "%lu.%lu", (unsigned long)(tenths / 10u), (unsigned long)(tenths % 10u));
    }
}

// Truncation is intended and handled (the text stops at the slot size)
#pragma GCC diagnostic ignored "-Wformat-truncation"

#define PERF_LINE(...)                                                                             \
    do                                                                                             \
    {                                                                                              \
        if (n < limit)                                                                             \
        {                                                                                          \
            int wr = snprintf(text + n, (size_t)(limit - n), __VA_ARGS__);                         \
            if (wr > 0)                                                                            \
                n = std::min(n + wr, limit - 1);                                                   \
        }                                                                                          \
    } while (0)

static const char* const kEngineNames[Profiler::kEngineSlots] = {
  "midi_out", "simple_analog", "fat_analog", "wavetable", "va",   "fm_stock", "drum",
  "shaping",  "chiptune",      "reese",      "crafty",    "sub",  "juno",     "dx7", "sub2"};

uint32_t Profiler::crc32(const void* data, size_t length, uint32_t crc)
{
    // Standard CRC-32 (IEEE 802.3, reflected 0xEDB88320), the same as zlib / Python
    const uint8_t* p = static_cast<const uint8_t*>(data);
    crc = ~crc;
    for (size_t i = 0; i < length; i++)
    {
        crc ^= p[i];
        for (int b = 0; b < 8; b++)
        {
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
    }
    return ~crc;
}

void Profiler::setRunLabel(const char* label)
{
    strncpy(runLabel, label != nullptr ? label : "", sizeof(runLabel) - 1);
    runLabel[sizeof(runLabel) - 1] = 0;
}

void Profiler::formatReport(const Window& w, char* text, int cap, int& length)
{
    int n = 0;
    const uint32_t cpu = cyclesPerMicro;
    const AudioStats& a = w.audio;
    const uint32_t period = w.periodCycles != 0 ? w.periodCycles : periodCycles;
    const TwPerfCounters c = twPerfCounters;

#if defined(PLATFORM_IMX) && defined(TRACKER_MINI)
    const char* hw = "IMX RT1051 (Tracker Mini)";
#elif defined(PLATFORM_IMX)
    const char* hw = "IMX RT1051 (Tracker+)";
#else
    const char* hw = "MK66 (Original Tracker)";
#endif

    // Record = separator, header ... body ..., footer with byte count and CRC-32 of
    // everything from the header's first '=' to the footer (IR-009)
    static constexpr int kFooterRoom = 96;
    int limit = cap - kFooterRoom;
    PERF_LINE("\r\n");
    const int recordStart = n;
    PERF_LINE("=== Twisted perf record %08lX-%lu: window %lu, %s -> %s, label \"%s\" ===\r\n",
              (unsigned long)bootId, (unsigned long)windowNumber, (unsigned long)windowNumber,
              windowOpenedBy, closeReason, windowLabel);
    PERF_LINE("firmware: v%d.%d.%d build %s, TWISTED_PERF developer build\r\n", FW_VER_MAJOR,
              FW_VER_MINOR, FW_VER_PATCH, FW_BUILD_TAG);
    PERF_LINE("hardware: %s, %lu MHz, %.4f Hz\r\n", hw, (unsigned long)cpu,
              (double)audioSampleRate());
    // IR-010: the audio figures cover the interrupt's window (swap to swap); the
    // main-loop figures (main_loop, heap, sync fills, IRQ-off) cover the main loop's
    // window (take to take). The skews give the offset at each end.
    PERF_LINE("audio_window_ms: %lu (sum of block intervals)\r\n",
              (unsigned long)(a.sumIntervalCycles / ((uint64_t)cpu * 1000u)));
    PERF_LINE("main_window_ms: %lu (main loop, take to take)\r\n",
              (unsigned long)(takeMs - windowStartMs));
    PERF_LINE("boundary_skew_us: open %.1f, close %.1f (main loop after audio)\r\n",
              (double)windowOpenSkewCycles / cpu, (double)closeSkewCycles / cpu);
    if (calibrated)
    {
        PERF_LINE("profiler_cost_cycles min/mean: empty %lu; meter %lu/%lu; meter+window %lu/%lu; "
                  "+handoff %lu/%lu; +reset %lu/%lu; engine record %lu/%lu\r\n",
                  (unsigned long)emptyRegionCycles, (unsigned long)costMeter.minCycles,
                  (unsigned long)costMeter.meanCycles, (unsigned long)costFull.minCycles,
                  (unsigned long)costFull.meanCycles, (unsigned long)costHandoff.minCycles,
                  (unsigned long)costHandoff.meanCycles, (unsigned long)costReset.minCycles,
                  (unsigned long)costReset.meanCycles, (unsigned long)costEngine.minCycles,
                  (unsigned long)costEngine.meanCycles);
    }
    else
    {
        PERF_LINE("profiler_cost_cycles: not calibrated (no memory at start-up)\r\n");
    }

    uint64_t histTotal = 0;
    for (uint32_t i = 0; i < kHistBins; i++)
    {
        histTotal += w.histogram[i];
    }

    if (a.blocks > 0)
    {
        char p50[24], p99[24], p999[24];
        formatTenths(p50, sizeof(p50), windowPercentileTenths(w, 500));
        formatTenths(p99, sizeof(p99), windowPercentileTenths(w, 990));
        formatTenths(p999, sizeof(p999), windowPercentileTenths(w, 999));
        PERF_LINE("block_samples: %u..%u, length_changes %lu, period_us %.1f (latest)\r\n",
                  (unsigned)a.minLength, (unsigned)a.maxLength, (unsigned long)a.lengthChanges,
                  (double)period / cpu);
        PERF_LINE("audio_blocks: %lu (histogram total %lu)\r\n", (unsigned long)a.blocks,
                  (unsigned long)histTotal);
        PERF_LINE("audio_cpu_mean_pct: %.1f\r\n", 100.0 * (double)(a.sumUtil / a.blocks) / kUtilOne);
        PERF_LINE("audio_cpu_p50_pct: %s\r\n", p50);
        PERF_LINE("audio_cpu_p99_pct: %s\r\n", p99);
        PERF_LINE("audio_cpu_p99_9_pct: %s\r\n", p999);
        PERF_LINE("audio_cpu_min_pct: %.1f\r\n", 100.0 * a.minUtil / kUtilOne);
        PERF_LINE("audio_cpu_max_pct: %.1f (max_time_us %.1f)\r\n", 100.0 * a.maxUtil / kUtilOne,
                  (double)a.maxCycles / cpu);
        PERF_LINE("audio_slowest_block_us: midi %.1f sequencer %.1f engine_update %.1f render %.1f\r\n",
                  (double)w.peakParts[0] / cpu, (double)w.peakParts[1] / cpu, (double)w.peakParts[2] / cpu,
                  (double)w.peakParts[3] / cpu);
        PERF_LINE("audio_part_max_us: midi %.1f sequencer %.1f engine_update %.1f render %.1f\r\n",
                  (double)w.partMax[0] / cpu, (double)w.partMax[1] / cpu, (double)w.partMax[2] / cpu,
                  (double)w.partMax[3] / cpu);
        PERF_LINE("blocks_over_200_pct: %lu\r\n", (unsigned long)w.histogram[kHistOverflow]);
        PERF_LINE("deadline_overruns: %lu\r\n", (unsigned long)a.overruns);
        PERF_LINE("over_%lu_pct_ceiling: %lu\r\n", (unsigned long)kCeilingPercent,
                  (unsigned long)a.overCeiling);
        PERF_LINE("late_callbacks: %lu (max interval %.1f us)\r\n", (unsigned long)a.lateCallbacks,
                  (double)a.maxIntervalCycles / cpu);
    }
    else
    {
        PERF_LINE("audio: no blocks measured\r\n");
    }

    PERF_LINE("allocation_failures: %lu\r\n", (unsigned long)(w.allocFailEnd - w.allocFailStart));
    PERF_LINE("audio_pool_blocks_max_since_boot: %u\r\n", (unsigned)AudioStream::memory_used_max);
    PERF_LINE("streaming_underrun_samples: %lu\r\n",
              (unsigned long)(w.streamMissEnd - w.streamMissStart));
    PERF_LINE("stream_sync_fills: %lu, sync_fallbacks: %lu\r\n",
              (unsigned long)(c.streamSyncFill - syncFillStart),
              (unsigned long)(c.streamSyncFallback - syncFallbackStart));
    PERF_LINE("audio_irq_off: %lu times, max %.1f us (caller 0x%08lx), %lu from interrupts (not "
              "timed)\r\n",
              (unsigned long)(c.audioIrqOffCount - irqOffCountStart),
              (double)c.audioIrqOffMaxCycles / cpu, (unsigned long)c.audioIrqOffMaxCaller,
              (unsigned long)(c.audioIrqOffFromHandler - irqOffHandlerStart));
    // TWP-068: the file manager stops the audio engine on purpose (project open, save, sample load).
    // Those holds are kept apart, so that audio_irq_off above is only the unintended ones.
    // (A hold longer than 5.9 s wraps the cycle counter and reads short.)
    PERF_LINE("audio_engine_stops: %lu, longest %.1f ms (caller 0x%08lx)\r\n",
              (unsigned long)(c.audioStopCount - stopCountStart), (double)c.audioStopMaxCycles / cpu / 1000.0,
              (unsigned long)c.audioStopMaxCaller);
    if (scratchWatchReady) // (always true here: reports exist only after init; kept as a guard, IR-013)
    {
        const ScratchWatch& sw = scratchWatch;
        uint32_t whileStream = 0;
        for (int i = 0; i < TW_SCRATCH_OWNERS; i++)
            whileStream += sw.usedWhileStreamActive[i];
        PERF_LINE("scratch_buffer_since_boot: stream %lu, project_browser %lu, patch_list %lu, "
                  "ptfx_scan %lu, ptfx_code %lu, ptfx_work %lu, export %lu; used_while_stream_active "
                  "%lu; ptfx_code_area_reused %lu; ptfx_run_after_reuse %lu\r\n",
                  (unsigned long)sw.uses[0], (unsigned long)sw.uses[1], (unsigned long)sw.uses[2],
                  (unsigned long)sw.uses[3], (unsigned long)sw.uses[4], (unsigned long)sw.uses[5],
                  (unsigned long)sw.uses[6], (unsigned long)whileStream,
                  (unsigned long)sw.pluginCodeAreaReused, (unsigned long)sw.pluginRunAfterReuse);
    }
    PERF_LINE("heap_free_min_bytes: %lu, heap_free_now_bytes: %lu\r\n",
              (unsigned long)(heapFreeMin == (size_t)-1 ? heapFreeNow : heapFreeMin),
              (unsigned long)heapFreeNow);
    PERF_LINE("stack_high_water_bytes_since_boot: %lu of 20480\r\n", (unsigned long)stackMax);
#if defined(PLATFORM_IMX) && !defined(TW_PROFILER_NO_STACK_SCAN)
    // TWP-067: heap safety, since boot
    PERF_LINE("heap_check: free_chunks %lu, allocator_calls_from_interrupts %lu (first exception %lu), "
              "allocator_lock_max_us %.1f\r\n",
              (unsigned long)twHeapStats.freeChunks, (unsigned long)twHeapStats.handlerCalls,
              (unsigned long)twHeapStats.firstHandlerIpsr, (double)twHeapStats.lockMaxCycles / cpu);
    // The clock, checked against the audio converter's own crystal-derived block rate
    // Only uninterrupted callback intervals count (review of Build D).
    if (a.clockBlocks > 100 && a.clockNominal != 0)
    {
        PERF_LINE("clock_check: %.2f MHz measured over %lu uninterrupted intervals (%lu set)\r\n",
                  (double)cpu * (double)a.clockCycles / (double)a.clockNominal, (unsigned long)a.clockBlocks,
                  (unsigned long)cpu);
    }
#endif

#if defined(PLATFORM_IMX) && defined(FEATURE_SYNTH) && defined(TWISTED_PERF) && defined(TWISTED_CR_STAGES) && !defined(TW_PROFILER_NO_STACK_SCAN)
    {
        // CRAFTY by stage: one sample in sixteen is timed. Since boot, read twice to avoid a torn value.
        unsigned long long v[8], v2[8];
        do
        {
            for (int i = 0; i < 8; i++) v[i] = twCrProf[i];
            for (int i = 0; i < 8; i++) v2[i] = twCrProf[i];
        } while (memcmp(v, v2, sizeof v) != 0);
        if (v[4] != 0 && v[5] != 0)
        {
            PERF_LINE("crafty_stages_cycles_since_boot: control_per_call %.0f, per_sample: oscillators %.0f, "
                      "filter_chain_and_delay %.0f, chorus_reverb_ott %.0f (%lu samples timed)\r\n",
                      (double)v[0] / (double)v[4], (double)v[1] / (double)v[5], (double)v[2] / (double)v[6],
                      (double)v[3] / (double)v[7], (unsigned long)v[5]);
        }
    }
#endif
    PERF_LINE("engines: name renders mean_us max_us mean_pct_of_period [voices voice_mean_us voice_us_per_render]\r\n");
    for (int i = 0; i < kEngineSlots; i++)
    {
        const EngineStat& e = w.engines[i];
        if (e.renders == 0)
        {
            continue;
        }
        const double meanCycles = (double)e.sumCycles / e.renders;
        if (e.voiceRenders != 0)
        {
            // part time, then the voices' own time: per voice call, and summed per part render
            PERF_LINE("  %s %lu %.1f %.1f %.2f %lu %.1f %.1f\r\n", kEngineNames[i], (unsigned long)e.renders,
                      meanCycles / cpu, (double)e.maxCycles / cpu, 100.0 * meanCycles / period,
                      (unsigned long)e.voiceRenders, (double)e.sumVoiceCycles / e.voiceRenders / cpu,
                      (double)e.sumVoiceCycles / e.renders / cpu);
            continue;
        }
        PERF_LINE("  %s %lu %.1f %.1f %.2f\r\n", kEngineNames[i], (unsigned long)e.renders,
                  meanCycles / cpu, (double)e.maxCycles / cpu, 100.0 * meanCycles / period);
    }

    static const char* const kSlotNames[kMainSlotCount] = {
      "sd_stream", "display",   "backlight", "exporter",   "slice_detector",
      "file_mgr",  "interface", "sequencer", "bench_runner", "sd_stream_gap", "update_all", "loop_period"};
    PERF_LINE("main_loop: name max_us mean_us count\r\n");
    for (int i = 0; i < kMainSlotCount; i++)
    {
        const MainStat& m = mainStats[i];
        if (m.count == 0)
        {
            continue;
        }
        PERF_LINE("  %s %.1f %.1f %lu\r\n", kSlotNames[i], (double)m.maxCycles / cpu,
                  (double)(m.sumCycles / m.count) / cpu, (unsigned long)m.count);
    }
    // since start-up
    PERF_LINE("display: frames %lu, list_bytes_max %lu, lists_left_out %lu, commands_dropped %lu, send_failures %lu\r\n",
              (unsigned long)displayTelemetry.frames, (unsigned long)displayTelemetry.listBytes,
              (unsigned long)displayTelemetry.listsLeftOut, (unsigned long)displayTelemetry.commandsDropped,
              (unsigned long)displayTelemetry.sendFailures);
    const ReportTelemetry& t = reportTelemetry;
    PERF_LINE("report_telemetry: closed %lu, written %lu, dropped %lu, write_failures %lu, "
              "lost %lu, merged_boundaries %lu, forced_handoffs %lu\r\n",
              (unsigned long)t.windowsClosed, (unsigned long)t.reportsWritten,
              (unsigned long)t.reportsDropped, (unsigned long)t.writeFailures,
              (unsigned long)t.reportsLost, (unsigned long)t.boundaryMerges,
              (unsigned long)t.forcedHandoffs);
    const uint32_t bodyBytes = (uint32_t)(n - recordStart);
    const uint32_t crc = crc32(text + recordStart, bodyBytes);
    limit = cap;
    PERF_LINE("=== end %08lX-%lu bytes=%lu crc32=%08lX ===\r\n", (unsigned long)bootId,
              (unsigned long)windowNumber, (unsigned long)bodyBytes, (unsigned long)crc);
    length = n;
}

// Writes /TwistedPerf.txt and checks that every byte landed
namespace
{
struct SdReportSink : Profiler::ReportSink
{
    static constexpr const char* kPath = "/TwistedPerf.txt";
    static constexpr const char* kOldPath = "/TwistedPerf.old.txt";
    static constexpr size_t kMaxFileBytes = 512u * 1024u;

    FileSystem* fs()
    {
        Tracker* tracker = Tracker::getInstance();
        Platform* platform = tracker != nullptr ? tracker->getPlatform() : nullptr;
        return platform != nullptr ? platform->getFileSystem() : nullptr;
    }

    bool ready() override
    {
        FileSystem* f = fs();
        // Never while a streaming read is in flight
        return f != nullptr && f->isSdCardInserted() && !f->isAsyncReadBusy();
    }

    bool write(const char* text, size_t length, uint32_t& offset) override
    {
        FileSystem* f = fs();
        if (f == nullptr || length == 0)
        {
            return false;
        }
        if (offset == Profiler::kNoOffset)
        {
            // First attempt: rotate a full file (kept as .old), then append at the end
            size_t size = f->exists(kPath) ? f->getFileSize(kPath) : 0;
            if (size >= kMaxFileBytes)
            {
                if (f->exists(kOldPath))
                {
                    f->remove(kOldPath);
                }
                if (!f->rename(kPath, kOldPath))
                {
                    return false;
                }
                size = 0;
            }
            offset = (uint32_t)size;
        }
        // Write at the record's own offset. A retry therefore overwrites the partial
        // copy left by a failed attempt with the same bytes, instead of adding a
        // second copy (IR-009). kWriteOpen opens without truncating.
        auto [isOpen, fh] = f->openFile(kPath, f->exists(kPath)
                                                 ? FileSystem::FileOpenMode::kWriteOpen
                                                 : FileSystem::FileOpenMode::kWriteCreateNew);
        if (!isOpen)
        {
            return false;
        }
        bool ok = f->seekFile(offset, fh);
        if (ok)
        {
            ok = f->writeFile(text, length, fh) == (int32_t)length;
        }
        f->closeFile(fh);
        if (!ok || f->getFileSize(kPath) < (size_t)offset + length)
        {
            return false;
        }
        // closeFile() reports nothing: read the record's last bytes back (they hold
        // the footer with the CRC) to prove the data landed
        static constexpr size_t kCheck = 64;
        const size_t check = length < kCheck ? length : kCheck;
        char back[kCheck];
        auto [readOpen, rh] = f->openFile(kPath, FileSystem::FileOpenMode::kRead);
        if (!readOpen)
        {
            return false;
        }
        bool same = f->seekFile(offset + (uint32_t)(length - check), rh) &&
                    f->readFile(back, check, rh) == (int32_t)check &&
                    memcmp(back, text + length - check, check) == 0;
        f->closeFile(rh);
        return same;
    }
};
SdReportSink sdReportSink;
} // namespace

int Profiler::pendingReports() const
{
    int n = (closePending || closedReady) ? 1 : 0;
    for (int i = 0; slots != nullptr && i < kReportSlots; i++)
    {
        n += slots[i].used ? 1 : 0;
    }
    return n;
}

void Profiler::serviceReport()
{
    if (slots == nullptr || playingNow)
    {
        return; // nothing to do, or playing: no diagnostic writes while music plays
    }
    ReportSlot* slot = nullptr;
    for (int i = 0; i < kReportSlots; i++)
    {
        if (slots[i].used && (slot == nullptr || slots[i].order < slot->order))
        {
            slot = &slots[i];
        }
    }
    if (slot == nullptr)
    {
        return;
    }
    const uint32_t now = msNow();
    if ((int32_t)(now - slot->nextTryMs) < 0)
    {
        return;
    }
    ReportSink* sink = reportSink != nullptr ? reportSink : &sdReportSink;
    if (!sink->ready())
    {
        return; // no card or streaming: wait, without using up an attempt
    }
    if (sink->write(slot->text, (size_t)slot->length, slot->fileOffset))
    {
        reportTelemetry.reportsWritten++;
        slot->used = false;
        return;
    }
    reportTelemetry.writeFailures++;
    slot->attempts++;
    if (slot->attempts >= kMaxWriteAttempts)
    {
        reportTelemetry.reportsLost++; // said in the next report that is written
        slot->used = false;
    }
    else
    {
        slot->nextTryMs = now + 2000u;
    }
}

#endif // TWISTED_PERF
