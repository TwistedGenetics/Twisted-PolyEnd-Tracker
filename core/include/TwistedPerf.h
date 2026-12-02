// Twisted: performance counters (Performance Recovery Programme, Phase 1).
//
// The counters below are always built in. Each costs one call, and only on a failure
// path (no audio block free, sample stream data missing, a synchronous SD read), so
// the normal audio path does not change.
//
// Writer contexts (review 01, IR-006):
//   audioAllocFail      AudioStream::allocate(): audio output interrupt, audio input
//                       interrupt, USB audio interrupt (MK66), render mode (main loop)
//   streamMissSamples   VoiceStreamManager::getSample(): audio interrupt, render mode
//   streamSyncFill      VoiceStreamManager (main loop)
//   streamSyncFallback  VoiceStreamManager (main loop)
// Because some counters have several writers at different interrupt priorities, every
// increment is an atomic read-modify-write (LDREX/STREX on Cortex-M4/M7; no interrupt
// masking). Counters only ever go up; nothing resets them. Readers take deltas between
// two reads, which stay correct across a wrap.
//
// Developer builds (TWISTED_PERF, set with CUSTOM_DEFINES=-DTWISTED_PERF=1) add the
// heavier measurements in Profiler and the IRQ-off timing (IMX). The IRQ-off fields
// are written only from thread mode (the main loop); calls from an interrupt handler
// are counted in audioIrqOffFromHandler instead of being timed.
#ifndef TWISTED_PERF_H_
#define TWISTED_PERF_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif

    typedef struct
    {
        volatile uint32_t audioAllocFail;
        volatile uint32_t streamMissSamples;
        volatile uint32_t streamSyncFill;
        volatile uint32_t streamSyncFallback;
        // Developer builds (TWISTED_PERF), IMX
        volatile uint32_t audioIrqOffCount;     // thread-mode disable/enable pairs
        volatile uint32_t audioIrqOffMaxCycles; // longest, reset by the profiler per window
        volatile uint32_t audioIrqOffMaxCaller; // return address of the disable behind it
        volatile uint32_t audioIrqOffFromHandler;
    } TwPerfCounters;

    extern TwPerfCounters twPerfCounters;

    // Atomic +1. Lives in flash on purpose: callers in fast RAM (ITC) only pay for
    // the call, and only on the failure path.
    void twPerfCount(volatile uint32_t* counter);

#ifdef __cplusplus
}
#endif

#define TW_PERF_COUNT(field) twPerfCount(&twPerfCounters.field)

#endif /* TWISTED_PERF_H_ */
