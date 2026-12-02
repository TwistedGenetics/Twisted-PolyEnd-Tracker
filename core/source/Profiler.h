#ifndef SOURCE_PROFILER_H_
#define SOURCE_PROFILER_H_
#include "AudioStream.h"
#include "TwistedPerf.h"
#include "config.h"
#include "stddef.h"
#include "stdint.h"

class Timer;

// Audio and system load measurement.
//
// Twisted (Performance Recovery Programme, Phase 1):
// - times in CPU cycles, with wrap-safe unsigned differences
// - 64-bit sum, so the average does not overflow
// - the deadline comes from the real block length and the platform's sample rate
// - the audio interrupt is the only writer; the main loop reads a consistent copy
//   (sequence counter) and asks for resets with flags, so nothing is torn
// - deadline overruns, 80 % ceiling breaches and late callbacks are counted
// - developer builds (TWISTED_PERF) add a histogram (p50 / p99 / p99.9), main-loop
//   timings, heap and stack watch, and the /TwistedPerf.txt report
class Profiler
{
  public:
    static Profiler* getInstance()
    {
        if (instance == nullptr)
        {
            instance = new Profiler;
        }

        return instance;
    }

    struct AudioProcessorUsage
    {
        int minimum;
        int maximum;
        int tempMaximum;
        int average;
        int last;
    };

    struct AudioSnapshot
    {
        uint32_t lastCycles;
        uint32_t minCycles;
        uint32_t maxCycles;
        uint32_t tempMaxCycles;
        uint64_t sumCycles;
        uint32_t blocks;
        uint32_t periodCycles;      // deadline of one block
        uint32_t overruns;          // callbacks longer than the block period
        uint32_t overCeiling;       // callbacks above kCeilingPercent of the period
        uint32_t lateCallbacks;     // start-to-start interval above 1.5 periods
        uint32_t maxIntervalCycles; // longest start-to-start interval
    };

    static constexpr uint32_t kCeilingPercent = 80;

    void init();

    size_t freeRamBytes();
    size_t maxStackBytes();
    void getAudioProcessingUsageUs(AudioProcessorUsage& usage, bool resetTempMaximum = false);
    void getAudioProcessingUsagePercent(AudioProcessorUsage& usage, bool resetTempMaximum = false);

    // Audio interrupt only
    void startMeasuringAudio();
    void stopMeasuringAudio(int blockSamples = AUDIO_BLOCK_SAMPLES);
    void audioCallbackSkipped(); // no audio work this time (render mode): the next interval is not late

    // Main loop: applied by the audio interrupt at the start of its next block
    void resetMeasuringAudio();

    // Main loop: consistent copy of the audio figures. False if there is nothing yet.
    bool getAudioSnapshot(AudioSnapshot& out);

    uint32_t cycles();
    uint32_t cyclesPerUs();
    static float audioSampleRate();

#ifdef TWISTED_PERF
    enum MainSlot
    {
        kMainSdStream,
        kMainDisplay,
        kMainBacklight,
        kMainExporter,
        kMainSliceDetector,
        kMainFileManager,
        kMainInterface,
        kMainSequencer,
        kMainUpdateTotal,
        kMainLoopPeriod,
        kMainSlotCount
    };

    struct MainStat
    {
        uint32_t maxCycles;
        uint64_t sumCycles;
        uint32_t count;
    };

    // Main loop only
    void mainLoopBegin();
    void addMainTime(MainSlot slot, uint32_t cycles);
    void update(bool playing); // heap / stack watch, run start and end on play / stop
    void serviceReport();      // writes a waiting report (called when the file manager is idle)
    bool requestReport(const char* reason); // false if the last report is not written yet
    uint32_t audioPercentileTenths(uint32_t permille); // e.g. 990 -> p99, in 0.1 % of the period
#endif

  private:
    static constexpr uint8_t kStackWatermark =
      0xAA; // this value should match the same value from initial code;
    static Profiler* instance;

    struct AudioStats
    {
        uint32_t lastCycles;
        uint32_t minCycles;
        uint32_t maxCycles;
        uint32_t tempMaxCycles;
        uint64_t sumCycles;
        uint32_t blocks;
        uint32_t overruns;
        uint32_t overCeiling;
        uint32_t lateCallbacks;
        uint32_t maxIntervalCycles;
    };

    Timer* timer = nullptr;
    uint32_t cyclesPerMicro = 1;

    // Written by the audio interrupt only
    AudioStats stats{};
    volatile uint32_t sequence = 0; // odd while the interrupt is writing
    uint32_t startCycles = 0;
    uint32_t previousStart = 0;
    bool havePreviousStart = false;
    bool measuring = false;
    int periodSamples = 0;
    uint32_t periodCycles = 0;
    uint32_t ceilingCycles = 0;

    // Set by the main loop, cleared by the audio interrupt
    volatile bool resetRequest = true;
    volatile bool tempMaxResetRequest = false;

    void applyReset();
    void setPeriod(int blockSamples);
    static int toPercent(uint32_t cycles, uint32_t periodCycles);

#ifdef TWISTED_PERF
    static constexpr uint32_t kHistBins = 401; // 0.5 % of the period per bin, last bin = 200 % and over
    uint32_t* histogram = nullptr;
    MainStat mainStats[kMainSlotCount]{};
    uint32_t mainLoopStart = 0;
    bool haveMainLoopStart = false;
    uint32_t overheadCycles = 0;
    uint32_t emptyRegionCycles = 0;

    // Run bookkeeping (main loop)
    bool wasPlaying = false;
    uint32_t runStartMs = 0;
    uint32_t runNumber = 0;
    TwPerfCounters countersAtRunStart{};
    size_t heapFreeMin = (size_t)-1;
    size_t heapFreeNow = 0;
    size_t stackMax = 0;
    uint32_t lastWatchMs = 0;
    bool reportPending = false;

    void startRun();
    void calibrate();
    void watchMemory();
    uint32_t msNow();
#endif
};

#endif /* SOURCE_PROFILER_H_ */
