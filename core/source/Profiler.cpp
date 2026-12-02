#include "Profiler.h"
#include "config.h"
#include "limits.h"
#include "log.h"
#include "malloc.h"
#include <polyassert.h>

#include "Platform.h"
#include "Tracker.h"
#include "math.h"
#include <algorithm>
#include <atomic>
#include <stdio.h>
#include <string.h>
#include <vector>

// extern uint32_t _estack;
extern "C"
{
    extern void _vStackTop(void); // symbols from linker script
    extern void _vStackBase(void);
}
Profiler* Profiler::instance = nullptr;

TwPerfCounters twPerfCounters{};

// Orders memory accesses against the audio interrupt (same core, so the compiler
// is the only thing that could reorder them).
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
#ifdef TWISTED_PERF
        histogram = static_cast<uint32_t*>(calloc(kHistBins, sizeof(uint32_t)));
        timer = platform->getTimer();
        calibrate();
#endif
        // Set last: the audio interrupt only measures once the timer is known
        interruptFence();
        timer = platform->getTimer();
    }

    resetMeasuringAudio();
}

size_t Profiler::freeRamBytes()
{
    return mallinfo().fordblks;
}

size_t Profiler::maxStackBytes()
{
#ifdef PLATFORM_IMX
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

void Profiler::setPeriod(int blockSamples)
{
    if (blockSamples <= 0)
    {
        blockSamples = AUDIO_BLOCK_SAMPLES;
    }
    periodSamples = blockSamples;
    const double cyclesPerSecond = (double)cyclesPerMicro * 1000000.0;
    periodCycles = (uint32_t)(cyclesPerSecond * blockSamples / audioSampleRate() + 0.5);
    if (periodCycles == 0)
    {
        periodCycles = 1;
    }
    ceilingCycles = (uint32_t)(((uint64_t)periodCycles * kCeilingPercent) / 100u);
}

void Profiler::resetMeasuringAudio()
{
    resetRequest = true;
}

// Audio interrupt
void Profiler::applyReset()
{
    sequence = sequence + 1;
    interruptFence();
    memset(&stats, 0, sizeof(stats));
    stats.minCycles = UINT32_MAX;
#ifdef TWISTED_PERF
    if (histogram != nullptr)
    {
        memset(histogram, 0, kHistBins * sizeof(uint32_t));
    }
#endif
    interruptFence();
    sequence = sequence + 1;
    havePreviousStart = false;
    resetRequest = false;
}

void Profiler::audioCallbackSkipped()
{
    havePreviousStart = false;
    measuring = false;
}

void Profiler::startMeasuringAudio()
{
    Timer* t = timer;
    if (t == nullptr)
    {
        return;
    }

    if (resetRequest)
    {
        applyReset();
    }

    const uint32_t now = t->clockCycles();
    if (havePreviousStart)
    {
        const uint32_t interval = now - previousStart; // unsigned: correct across the counter wrap
        if (interval > stats.maxIntervalCycles)
        {
            stats.maxIntervalCycles = interval;
        }
        if (periodCycles != 0 && interval > periodCycles + periodCycles / 2)
        {
            stats.lateCallbacks++;
        }
    }
    previousStart = now;
    havePreviousStart = true;
    startCycles = now;
    measuring = true;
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

    if (blockSamples != periodSamples)
    {
        setPeriod(blockSamples);
    }

    sequence = sequence + 1; // odd: readers retry
    interruptFence();

    stats.lastCycles = elapsed;
    if (elapsed < stats.minCycles)
    {
        stats.minCycles = elapsed;
    }
    if (elapsed > stats.maxCycles)
    {
        stats.maxCycles = elapsed;
    }
    if (tempMaxResetRequest)
    {
        stats.tempMaxCycles = 0;
        tempMaxResetRequest = false;
    }
    if (elapsed > stats.tempMaxCycles)
    {
        stats.tempMaxCycles = elapsed;
    }
    stats.sumCycles += elapsed;
    stats.blocks++;
    if (elapsed > periodCycles)
    {
        stats.overruns++;
    }
    if (elapsed > ceilingCycles)
    {
        stats.overCeiling++;
    }

#ifdef TWISTED_PERF
    if (histogram != nullptr)
    {
        uint32_t bin = (uint32_t)(((uint64_t)elapsed * 200u) / periodCycles);
        if (bin >= kHistBins)
        {
            bin = kHistBins - 1;
        }
        histogram[bin]++;
    }
#endif

    interruptFence();
    sequence = sequence + 1; // even: stable
}

bool Profiler::getAudioSnapshot(AudioSnapshot& out)
{
    AudioStats copy;
    uint32_t period;
    // The audio interrupt can only interrupt this loop, never the other way round,
    // so a few retries are always enough.
    for (int attempt = 0; attempt < 16; attempt++)
    {
        const uint32_t before = sequence;
        interruptFence();
        if ((before & 1u) != 0u)
        {
            continue;
        }
        copy = stats;
        period = periodCycles;
        interruptFence();
        if (sequence == before)
        {
            if (copy.blocks == 0)
            {
                return false;
            }
            out.lastCycles = copy.lastCycles;
            out.minCycles = copy.minCycles;
            out.maxCycles = copy.maxCycles;
            out.tempMaxCycles = copy.tempMaxCycles;
            out.sumCycles = copy.sumCycles;
            out.blocks = copy.blocks;
            out.periodCycles = period;
            out.overruns = copy.overruns;
            out.overCeiling = copy.overCeiling;
            out.lateCallbacks = copy.lateCallbacks;
            out.maxIntervalCycles = copy.maxIntervalCycles;
            return true;
        }
    }
    return false;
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

int Profiler::toPercent(uint32_t cyclesValue, uint32_t period)
{
    if (period == 0)
    {
        return 0;
    }
    return (int)(((uint64_t)cyclesValue * 100u) / period);
}

void Profiler::getAudioProcessingUsagePercent(AudioProcessorUsage& usage, bool resetTempMaximum)
{
    AudioSnapshot s;
    if (!getAudioSnapshot(s))
    {
        usage = AudioProcessorUsage{0, 0, 0, 0, 0};
        return;
    }
    usage.average = toPercent((uint32_t)(s.sumCycles / s.blocks), s.periodCycles);
    usage.last = toPercent(s.lastCycles, s.periodCycles);
    usage.maximum = toPercent(s.maxCycles, s.periodCycles);
    usage.minimum = toPercent(s.minCycles, s.periodCycles);
    usage.tempMaximum = toPercent(s.tempMaxCycles, s.periodCycles);

    if (resetTempMaximum)
    {
        tempMaxResetRequest = true;
    }
}

#ifdef TWISTED_PERF

#ifndef FW_BUILD_TAG
#define FW_BUILD_TAG "unknown"
#endif

uint32_t Profiler::msNow()
{
    Platform* platform = Tracker::getInstance()->getPlatform();
    return (platform != nullptr && platform->getTimer() != nullptr) ? platform->getTimer()->millis()
                                                                     : 0;
}

// Cost of the measuring itself, so the report can state it. Uses a local copy of
// the bookkeeping: nothing the audio interrupt owns is touched.
void Profiler::calibrate()
{
    uint32_t emptyMin = UINT32_MAX;
    uint32_t bookMin = UINT32_MAX;
    AudioStats scratch{};
    scratch.minCycles = UINT32_MAX;
    uint32_t scratchHist[4] = {};
    for (int i = 0; i < 64; i++)
    {
        const uint32_t a = cycles();
        const uint32_t b = cycles();
        emptyMin = std::min(emptyMin, b - a);

        const uint32_t c = cycles();
        // Same work as startMeasuringAudio() + stopMeasuringAudio()
        const uint32_t now = cycles();
        const uint32_t interval = now - c;
        if (interval > scratch.maxIntervalCycles)
            scratch.maxIntervalCycles = interval;
        const uint32_t elapsed = cycles() - now;
        interruptFence();
        scratch.lastCycles = elapsed;
        scratch.minCycles = std::min(scratch.minCycles, elapsed);
        scratch.maxCycles = std::max(scratch.maxCycles, elapsed);
        scratch.tempMaxCycles = std::max(scratch.tempMaxCycles, elapsed);
        scratch.sumCycles += elapsed;
        scratch.blocks++;
        uint32_t bin = (uint32_t)(((uint64_t)elapsed * 200u) / (periodCycles ? periodCycles : 1));
        scratchHist[bin & 3u]++;
        interruptFence();
        const uint32_t d = cycles();
        bookMin = std::min(bookMin, d - c);
    }
    emptyRegionCycles = emptyMin;
    overheadCycles = bookMin;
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

uint32_t Profiler::audioPercentileTenths(uint32_t permille)
{
    if (histogram == nullptr)
    {
        return 0;
    }
    uint64_t total = 0;
    for (uint32_t i = 0; i < kHistBins; i++)
    {
        total += histogram[i];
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
        running += histogram[i];
        if (running >= wanted)
        {
            return (i + 1u) * 5u; // upper edge of the bin, in 0.1 %
        }
    }
    return kHistBins * 5u;
}

void Profiler::watchMemory()
{
    heapFreeNow = mallinfo().fordblks;
    if (heapFreeNow < heapFreeMin)
    {
        heapFreeMin = heapFreeNow;
    }
    stackMax = std::max(stackMax, maxStackBytes());
}

void Profiler::startRun()
{
    resetMeasuringAudio();
    memset(mainStats, 0, sizeof(mainStats));
    haveMainLoopStart = false;
    countersAtRunStart = twPerfCounters;
    heapFreeMin = (size_t)-1;
    runStartMs = msNow();
    runNumber++;
}

void Profiler::update(bool playing)
{
    const uint32_t now = msNow();
    if (now - lastWatchMs >= 1000u)
    {
        lastWatchMs = now;
        watchMemory();
    }

    // One report per run: Play to Stop, and every 2 minutes while stopped (idle and
    // long operations such as loading or sample editing)
    static constexpr uint32_t kStoppedWindowMs = 120000u;
    if (playing && !wasPlaying)
    {
        startRun();
    }
    else if (!playing && wasPlaying)
    {
        requestReport("play-stop");
        startRun();
    }
    else if (!playing && now - runStartMs >= kStoppedWindowMs)
    {
        if (requestReport("stopped-120s"))
        {
            startRun();
        }
    }
    wasPlaying = playing;
}

static char* perfReportText = nullptr;
static int perfReportLength = 0;

#define PERF_LINE(...)                                                                             \
    do                                                                                             \
    {                                                                                              \
        if (n < kCap)                                                                              \
        {                                                                                          \
            int w = snprintf(text + n, kCap - n, __VA_ARGS__);                                     \
            if (w > 0)                                                                             \
                n += w;                                                                            \
        }                                                                                          \
    } while (0)

bool Profiler::requestReport(const char* reason)
{
    if (perfReportText != nullptr)
    {
        return false; // the last one is not written yet
    }
    static constexpr int kCap = 3072;
    char* text = static_cast<char*>(malloc(kCap));
    if (text == nullptr)
    {
        return false;
    }
    int n = 0;

    watchMemory();
    AudioSnapshot s{};
    const bool haveAudio = getAudioSnapshot(s);
    const uint32_t cpu = cyclesPerMicro;
    const uint32_t durationMs = msNow() - runStartMs;
    const TwPerfCounters c = twPerfCounters;
    const TwPerfCounters& c0 = countersAtRunStart;

#if defined(PLATFORM_IMX) && defined(TRACKER_MINI)
    const char* hw = "IMX RT1051 (Tracker Mini)";
#elif defined(PLATFORM_IMX)
    const char* hw = "IMX RT1051 (Tracker+)";
#else
    const char* hw = "MK66 (Original Tracker)";
#endif

    PERF_LINE("=== Twisted perf run %lu (%s) ===\r\n", (unsigned long)runNumber, reason);
    PERF_LINE("firmware: v%d.%d.%d build %s, TWISTED_PERF developer build\r\n", FW_VER_MAJOR,
              FW_VER_MINOR, FW_VER_PATCH, FW_BUILD_TAG);
    PERF_LINE("hardware: %s, %lu MHz, %.4f Hz, block %d samples\r\n", hw, (unsigned long)cpu,
              (double)audioSampleRate(), periodSamples);
    PERF_LINE("duration_ms: %lu\r\n", (unsigned long)durationMs);
    PERF_LINE("profiler: empty region %lu cycles, start+stop bookkeeping %lu cycles per block\r\n",
              (unsigned long)emptyRegionCycles, (unsigned long)overheadCycles);

    if (haveAudio)
    {
        const double periodUs = (double)s.periodCycles / cpu;
        const uint32_t meanCycles = (uint32_t)(s.sumCycles / s.blocks);
        PERF_LINE("audio_period_us: %.1f (%lu cycles)\r\n", periodUs, (unsigned long)s.periodCycles);
        PERF_LINE("audio_blocks: %lu\r\n", (unsigned long)s.blocks);
        PERF_LINE("audio_cpu_mean_pct: %.1f\r\n", 100.0 * meanCycles / s.periodCycles);
        PERF_LINE("audio_cpu_p50_pct: %.1f\r\n", audioPercentileTenths(500) / 10.0);
        PERF_LINE("audio_cpu_p99_pct: %.1f\r\n", audioPercentileTenths(990) / 10.0);
        PERF_LINE("audio_cpu_p99_9_pct: %.1f\r\n", audioPercentileTenths(999) / 10.0);
        PERF_LINE("audio_cpu_min_pct: %.1f\r\n", 100.0 * s.minCycles / s.periodCycles);
        PERF_LINE("audio_cpu_max_pct: %.1f (max_time_us %.1f)\r\n",
                  100.0 * s.maxCycles / s.periodCycles, (double)s.maxCycles / cpu);
        PERF_LINE("deadline_overruns: %lu\r\n", (unsigned long)s.overruns);
        PERF_LINE("over_%lu_pct_ceiling: %lu\r\n", (unsigned long)kCeilingPercent,
                  (unsigned long)s.overCeiling);
        PERF_LINE("late_callbacks: %lu (max interval %.1f us)\r\n", (unsigned long)s.lateCallbacks,
                  (double)s.maxIntervalCycles / cpu);
    }
    else
    {
        PERF_LINE("audio: no blocks measured\r\n");
    }

    PERF_LINE("allocation_failures: %lu\r\n", (unsigned long)(c.audioAllocFail - c0.audioAllocFail));
    PERF_LINE("audio_pool_blocks_max_since_boot: %u\r\n", (unsigned)AudioStream::memory_used_max);
    PERF_LINE("streaming_underrun_samples: %lu\r\n",
              (unsigned long)(c.streamMissSamples - c0.streamMissSamples));
    PERF_LINE("stream_sync_fills: %lu, sync_fallbacks: %lu\r\n",
              (unsigned long)(c.streamSyncFill - c0.streamSyncFill),
              (unsigned long)(c.streamSyncFallback - c0.streamSyncFallback));
    PERF_LINE("audio_irq_off: %lu times, max %.1f us since boot (caller 0x%08lx)\r\n",
              (unsigned long)(c.audioIrqOffCount - c0.audioIrqOffCount),
              (double)c.audioIrqOffMaxCycles / cpu, (unsigned long)c.audioIrqOffMaxCaller);
    PERF_LINE("heap_free_min_bytes: %lu, heap_free_now_bytes: %lu\r\n",
              (unsigned long)(heapFreeMin == (size_t)-1 ? heapFreeNow : heapFreeMin),
              (unsigned long)heapFreeNow);
    PERF_LINE("stack_high_water_bytes: %lu\r\n", (unsigned long)stackMax);

    static const char* const kSlotNames[kMainSlotCount] = {
      "sd_stream", "display",   "backlight", "exporter",  "slice_detector",
      "file_mgr",  "interface", "sequencer", "update_all", "loop_period"};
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
    PERF_LINE("\r\n");

    perfReportText = text;
    perfReportLength = std::min(n, kCap - 1);
    reportPending = true;
    return true;
}

void Profiler::serviceReport()
{
    if (!reportPending || perfReportText == nullptr)
    {
        return;
    }
    reportPending = false;

    Platform* platform = Tracker::getInstance()->getPlatform();
    FileSystem* fs = platform != nullptr ? platform->getFileSystem() : nullptr;
    if (fs != nullptr && fs->isSdCardInserted())
    {
        static constexpr char kPath[] = "/TwistedPerf.txt";
        static constexpr size_t kMaxFileBytes = 512u * 1024u; // start again past this
        const bool exists = fs->exists(kPath);
        const bool append = exists && fs->getFileSize(kPath) < kMaxFileBytes;
        if (exists && !append)
        {
            fs->remove(kPath);
        }
        auto [isOpen, fh] = fs->openFile(kPath, append ? FileSystem::FileOpenMode::kWriteAppend
                                                       : FileSystem::FileOpenMode::kWriteCreateNew);
        if (isOpen)
        {
            fs->writeFile(perfReportText, static_cast<size_t>(perfReportLength), fh);
            fs->closeFile(fh);
        }
    }
    free(perfReportText);
    perfReportText = nullptr;
    perfReportLength = 0;
}

#endif // TWISTED_PERF
