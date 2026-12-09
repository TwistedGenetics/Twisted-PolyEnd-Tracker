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
        // TWP-068: holds that began while the file manager had stopped the audio engine on purpose
        volatile uint32_t audioStopCount;
        volatile uint32_t audioStopMaxCycles;
        volatile uint32_t audioStopMaxCaller;
        volatile uint32_t audioStopIntended; // set by stopAudioEngine, cleared by startAudioEngine
    } TwPerfCounters;

    extern TwPerfCounters twPerfCounters;

    // Atomic +1. Lives in flash on purpose: callers in fast RAM (ITC) only pay for
    // the call, and only on the failure path.
    void twPerfCount(volatile uint32_t* counter);

#ifdef __cplusplus
}
#endif

#define TW_PERF_COUNT(field) twPerfCount(&twPerfCounters.field)

// Twisted (perf P2, TWP-042): who takes the shared 768 KB scratch buffer, and whether a
// taker ever finds the SD preview stream still running in it. Developer builds only;
// main-loop context only. In release builds the calls compile to nothing.
enum
{
    TW_SCRATCH_SD_STREAM = 0,   // a preview stream starts (0 .. 320 KB)
    TW_SCRATCH_PROJECT_BROWSER, // project file browser name list (from 0)
    TW_SCRATCH_PATCH_LIST,      // synth editor patch-file list (from 0)
    TW_SCRATCH_PTFX_SCAN,       // .ptfx plug-in scan list (from 0)
    TW_SCRATCH_PTFX_CODE,       // .ptfx plug-in code is loaded (0 .. 128 KB)
    TW_SCRATCH_PTFX_WORK,       // .ptfx plug-in work area handed out (128 .. 768 KB)
    TW_SCRATCH_EXPORT,          // exporter render buffer (from 0)
    TW_SCRATCH_OWNERS
};
#ifdef TWISTED_PERF
#ifdef __cplusplus
extern "C"
{
#endif
    void twScratchUse(int owner);
    // Clears the watch and switches it on. Called by Profiler::init, once external RAM is usable (IR-013).
    void twScratchWatchReset(void);
    int twSdStreamActive(void); // defined beside the audio engine's SD stream
#ifdef __cplusplus
}
#endif
#else
#define twScratchUse(owner) ((void)0)
#endif

#endif /* TWISTED_PERF_H_ */
