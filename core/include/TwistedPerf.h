// Twisted: performance counters (Performance Recovery Programme, Phase 1).
//
// The counters below are always built in. Each one costs a single increment, and
// only on a failure path (no audio block free, sample stream data missing, a
// synchronous SD fallback), so the normal audio path does not change.
//
// TWISTED_PERF (developer builds only, set with CUSTOM_DEFINES=-DTWISTED_PERF=1)
// adds the heavier measurements: the audio-time histogram, how long the audio
// interrupt is held off, main-loop timings, heap and stack watch, and the
// /TwistedPerf.txt report. Release builds do not define it.
#ifndef TWISTED_PERF_H_
#define TWISTED_PERF_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct
    {
        // Audio interrupt context
        volatile uint32_t audioAllocFail;    // AudioStream::allocate() found no free block
        volatile uint32_t streamMissSamples; // VoiceStreamManager::getSample(): data not loaded yet
        // Main loop context
        volatile uint32_t streamSyncFill;     // a stream job read synchronously (no async read possible)
        volatile uint32_t streamSyncFallback; // an async read could not start, read synchronously instead
        // Developer builds (TWISTED_PERF): audio interrupt held off by DISABLE_AUDIO_INTERRUPTS()
        volatile uint32_t audioIrqOffCount;
        volatile uint32_t audioIrqOffMaxCycles;
        volatile uint32_t audioIrqOffMaxCaller; // return address of the disable call behind the maximum
    } TwPerfCounters;

    extern TwPerfCounters twPerfCounters;

#ifdef __cplusplus
}
#endif

// Each counter is only ever incremented from one context (see the comments above),
// so a plain increment is safe.
#define TW_PERF_COUNT(field) (twPerfCounters.field = twPerfCounters.field + 1u)

#endif /* TWISTED_PERF_H_ */
