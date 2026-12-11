#ifndef SOURCE_PROFILER_H_
#define SOURCE_PROFILER_H_
#include "AudioStream.h"
#include "TwistedPerf.h"
#include "config.h"
#include "stddef.h"
#include "stdint.h"

class Timer;
class Profiler;
void twProfilerHostSetup(Profiler* p, Timer* t); // host test only (tools/perf)

// Audio and system load measurement.
//
// Twisted (Performance Recovery Programme, Phase 1, corrected after review 01):
// - times in CPU cycles with wrap-safe unsigned differences; every block is also
//   expressed as a share of its own deadline (Q16, 65536 = 100 %), so blocks of
//   different lengths can be mixed (IR-008)
// - the audio interrupt is the only writer of the meter figures; every write,
//   including the period and the interval figures, sits inside one sequence-counter
//   bracket, and the main loop only accepts a copy with an even, unchanged sequence
//   (IR-002)
// - developer builds (TWISTED_PERF) keep two measurement windows. The audio
//   interrupt only writes the active one and swaps them at a block boundary when
//   the main loop asks, so the closed window (stats, histogram, engine times,
//   counters) is one coherent run (IR-001). The main loop formats it into a report
//   slot, clears it and hands it back. Reports that cannot be kept are counted
//   (IR-003); SD writes are checked and retried a bounded number of times, and only
//   happen while stopped and with no streaming read in flight (IR-004).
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

    static constexpr uint32_t kUtilOne = 65536u; // Q16: one full block period
    static constexpr uint32_t kCeilingPercent = 80;

    struct AudioStats
    {
        uint32_t lastCycles;
        uint32_t minCycles;
        uint32_t maxCycles;
        uint32_t tempMaxCycles;
        uint32_t lastUtil; // Q16 share of the block's own deadline
        uint32_t minUtil;
        uint32_t maxUtil;
        uint32_t tempMaxUtil;
        uint64_t sumCycles;
        uint64_t sumUtil;
        uint64_t sumIntervalCycles; // start-to-start time covered
        uint64_t clockCycles;       // the same, uninterrupted intervals only (within a quarter of nominal) ...
        uint64_t clockNominal;      // ... and what those intervals should have measured
        uint32_t clockBlocks;
        uint32_t blocks;
        uint32_t overruns;          // longer than the block's own period
        uint32_t overCeiling;       // above kCeilingPercent of the block's period
        uint32_t lateCallbacks;     // start-to-start interval above 1.5 periods
        uint32_t maxIntervalCycles;
        uint32_t lengthChanges;     // block length differed from the previous block
        uint16_t minLength;
        uint16_t maxLength;
    };

    struct AudioSnapshot : AudioStats
    {
        uint32_t periodCycles; // deadline of the latest block length
    };

    void init();

    size_t freeRamBytes();
    size_t maxStackBytes();
    void getAudioProcessingUsageUs(AudioProcessorUsage& usage, bool resetTempMaximum = false);
    void getAudioProcessingUsagePercent(AudioProcessorUsage& usage, bool resetTempMaximum = false);

    // Audio interrupt only
    void startMeasuringAudio();
    void stopMeasuringAudio(int blockSamples = AUDIO_BLOCK_SAMPLES);
#ifdef TWISTED_PERF
    // Twisted (developer builds): the end of a part of the block (0 MIDI, 1 sequencer, 2 engine update; the
    // rest is the render), for the parts of the slowest block and each part's own maximum
    void audioMark(int part);
#endif
    void audioCallbackSkipped(); // no audio work this time (render mode)

    // Main loop: applied by the audio interrupt at its next block
    void resetMeasuringAudio();

    // Main loop: consistent copy of the meter figures. False if there is nothing yet.
    bool getAudioSnapshot(AudioSnapshot& out);

    uint32_t cycles();
    uint32_t cyclesPerUs();
    static float audioSampleRate();
    static uint32_t periodCyclesFor(uint32_t cyclesPerMicro, int blockSamples);

#ifdef TWISTED_PERF
    static constexpr uint32_t kHistBins = 401;               // 0.5 % of the deadline per bin
    static constexpr uint32_t kHistOverflow = kHistBins - 1; // 200 % and above
    static constexpr int kEngineSlots = 15; // polysynth::InstrumentTypeId 0..kLastSynth
    static constexpr int kReportSlots = 2;
    static constexpr int kReportCap = 4096;
    static constexpr uint8_t kMaxWriteAttempts = 3;
    static constexpr uint32_t kPercentileOverflow = UINT32_MAX;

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
        kMainBench,
        kMainSdStreamGap, // time the SD stream went without service (perf P5)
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

    struct EngineStat
    {
        uint64_t sumCycles;
        uint32_t maxCycles;
        uint32_t renders;
        uint64_t sumVoiceCycles; // inside the voices' own renderVoiceAudio (TwistedVoiceTimer.h)
        uint32_t voiceRenders;
    };

    // One measurement window. The audio interrupt writes only the active one.
    struct Window
    {
        AudioStats audio;
        uint32_t histogram[kHistBins];
        EngineStat engines[kEngineSlots];
        uint32_t allocFailStart, allocFailEnd; // audio-context counters at the window edges
        uint32_t streamMissStart, streamMissEnd;
        uint32_t periodCycles; // latest period in this window
        uint32_t closeCycles;  // cycle counter when the audio interrupt closed it (IR-010)
        uint32_t peakParts[4]; // the slowest block's MIDI, sequencer, engine update, render
        uint32_t peakTotal;
        uint32_t partMax[4];   // each part's own maximum
    };

    static constexpr uint32_t kNoOffset = UINT32_MAX;

    // Where reports go. The default writes /TwistedPerf.txt; tests replace it.
    struct ReportSink
    {
        virtual bool ready() = 0; // card present, nothing streaming
        // Stores one complete record. offset == kNoOffset: append at the end and set
        // offset to where the record starts. Otherwise: write the record again at that
        // offset, replacing any partial copy from a failed attempt (IR-009).
        // True only if every byte is stored and read back correctly.
        virtual bool write(const char* text, size_t length, uint32_t& offset) = 0;
        virtual ~ReportSink() = default;
    };

    struct ReportSlot
    {
        char text[kReportCap];
        int length;
        uint32_t order; // oldest is written first
        uint32_t nextTryMs;
        uint32_t fileOffset; // where its first attempt started, kNoOffset before that
        uint8_t attempts;
        bool used;
    };

    struct ReportTelemetry
    {
        uint32_t windowsClosed;
        uint32_t reportsWritten;
        uint32_t reportsDropped; // no free report slot when a window closed
        uint32_t writeFailures;  // a write that did not store all bytes
        uint32_t reportsLost;    // given up after kMaxWriteAttempts
        uint32_t boundaryMerges; // a boundary arrived while the last one was still pending
        uint32_t forcedHandoffs; // the audio interrupt did not take the handoff in time
    };

    // Audio interrupt (synth render) only
    void engineRendered(int instrumentTypeId, uint32_t cycles);
    void voiceRendered(int instrumentTypeId, uint32_t cycles);

    // Main loop only
    void mainLoopBegin();
    void addMainTime(MainSlot slot, uint32_t cycles);
    // One engine.updateSdStream() call, from start to end. Also records how long the
    // stream had gone without service: that gap, not the call itself, is what decides
    // whether a streaming voice runs dry (perf P5).
    void sdStreamServiced(uint32_t startCycles, uint32_t endCycles);
    void update(bool playing); // run boundaries, handoff, heap / stack watch
    void serviceReport();      // writes one waiting report if it is safe now
    void setReportSink(ReportSink* sink) { reportSink = sink; }
    // Name for the next window (benchmark runner); copied, up to 31 characters
    void setRunLabel(const char* label);
    // A window boundary asked for by the benchmark runner
    void markBoundary(const char* reason) { requestClose(reason); }
    static uint32_t crc32(const void* data, size_t length, uint32_t crc = 0);
    const ReportTelemetry& telemetry() const { return reportTelemetry; }
    // Reports not yet on the card: waiting slots plus a window still being handed over
    int pendingReports() const;
    // In 0.1 % of the deadline; kPercentileOverflow when it falls in the 200 %+ bin
    static uint32_t windowPercentileTenths(const Window& w, uint32_t permille);
#endif

  private:
    friend void twProfilerHostSetup(Profiler* p, Timer* t);
    static constexpr uint8_t kStackWatermark =
      0xAA; // this value should match the same value from initial code;
    static Profiler* instance;

    Timer* timer = nullptr;
    uint32_t cyclesPerMicro = 1;

    // Written by the audio interrupt only, inside the sequence bracket
    AudioStats stats{};
    volatile uint32_t sequence = 0; // odd while the interrupt is writing
    uint32_t periodCycles = 0;
    uint32_t ceilingCycles = 0;
    uint32_t utilFactor = 0; // Q16 share = (cycles * utilFactor) >> 32
    int periodSamples = 0;

    // Audio interrupt private (between start and stop of one block)
    uint32_t startCycles = 0;
    uint32_t previousStart = 0;
    uint32_t pendingInterval = 0;
    bool havePreviousStart = false;
    bool haveInterval = false;
    bool measuring = false;
    bool resetPending = false; // a reset taken at start, applied inside the bracket at stop
    uint32_t marks[3] = {};    // audioMark (TWISTED_PERF)

    // Set by the main loop, cleared by the audio interrupt
    volatile bool resetRequest = true;
    volatile bool tempMaxResetRequest = false;

    void setPeriod(int blockSamples);
    void recordBlock(AudioStats& s, uint32_t elapsed, uint32_t util, int blockSamples,
                     bool lengthChanged, bool countInterval, uint32_t intervalPeriod);
    static void clearStats(AudioStats& s);
    static int toPercent(uint32_t util);
    uint32_t utilOf(uint32_t elapsedCycles) const;

#ifdef TWISTED_PERF
  public:
    // Test and calibration access (not for general use)
    void attachStorage(Window* pair, ReportSlot* reportSlots);
    bool handoffDone() const { return closedReady; }
    bool closeIsPending() const { return closePending; }
    const ReportSlot* reportSlot(int i) const { return slots != nullptr ? &slots[i] : nullptr; }

  private:
    Window* windows = nullptr;
    volatile uint8_t activeWindow = 0;
    volatile bool closeRequest = false; // main -> interrupt
    volatile bool closedReady = false;  // interrupt -> main
    volatile uint8_t closedWindow = 1;
    void handoffIfRequested(); // audio interrupt
    void swapWindows();        // the swap itself

    // Main loop state
    MainStat mainStats[kMainSlotCount]{};
    uint32_t mainLoopStart = 0;
    uint32_t lastSdServiceEnd = 0;
    bool haveSdService = false;
    bool haveMainLoopStart = false;
    bool wasPlaying = false;
    bool playingNow = false;
    bool closePending = false;
    const char* closeReason = "";
    const char* windowOpenedBy = "boot";
    char runLabel[32] = "";     // for the window that opens at the next boundary
    char pendingLabel[32] = ""; // captured when that boundary is requested
    char windowLabel[32] = "";  // of the window that is open now
    uint32_t bootId = 0;
    uint32_t takeMs = 0;
    uint32_t closeSkewCycles = 0;
    uint32_t windowOpenSkewCycles = 0; // main-loop start minus audio start of this window
    uint32_t closeRequestMs = 0;
    uint32_t windowStartMs = 0;
    uint32_t windowNumber = 0;
    uint32_t syncFillStart = 0;
    uint32_t syncFallbackStart = 0;
    uint32_t irqOffCountStart = 0;
    uint32_t stopCountStart = 0;
    uint32_t irqOffHandlerStart = 0;
    size_t heapFreeMin = (size_t)-1;
    size_t heapFreeNow = 0;
    size_t stackMax = 0;
    uint32_t lastWatchMs = 0;
    ReportTelemetry reportTelemetry{};
    ReportSink* reportSink = nullptr;

    ReportSlot* slots = nullptr;
    uint32_t slotOrder = 0;

    // Calibration (IR-005), in cycles: min and mean of the runs
    struct Cost
    {
        uint32_t minCycles;
        uint32_t meanCycles;
    };
    uint32_t emptyRegionCycles = 0;
    Cost costMeter{};   // start + stop, meter only (the release-build path)
    Cost costFull{};    // start + stop with window, histogram and engine bookkeeping
    Cost costHandoff{}; // a block that also takes a window handoff
    Cost costReset{};   // a block that also applies a meter reset
    Cost costEngine{};  // one engineRendered() call (once per synth part per block)
    bool calibrated = false;

  public:
    void calibrate(); // also used by the host test
    void requestClose(const char* reason);
    void takeClosedWindow(); // main loop: format, clear and hand back the closed window

  private:
    void watchMemory();
    uint32_t msNow();
    void formatReport(const Window& w, char* text, int cap, int& length);
    static void clearWindow(Window& w);
#endif
};

#endif /* SOURCE_PROFILER_H_ */
