#include "MIMXRT1051.h"
#include "config.h"

#ifdef TWISTED_PERF
// Twisted (developer builds): how long the audio interrupt is held off, for the
// profiler's /TwistedPerf.txt. The NVIC enable/disable does not nest, so the time
// runs from the first disable to the next enable. Only thread-mode (main loop) calls
// are timed, so the timing fields have one writer; calls from an interrupt handler
// are only counted (atomically).
#include "TwistedPerf.h"

static uint32_t audioIrqOffStart;
static uint32_t audioIrqOffCaller;
static bool audioIrqOff;
static bool audioIrqOffIntended;

static inline bool inHandlerMode()
{
    return (__get_IPSR() & 0x1FFu) != 0u;
}
#endif

// Counted before the interrupt goes off and after it was off: a handler that comes in between finds and leaves the same count
static volatile uint32_t audioHolds;

AUDIO_CORE_RAM void enableAudioInterrupt() // Twisted (OD-011): small, called from ITC
{
    if (audioHolds != 0u) // D6: a note start is not complete yet
    {
        return;
    }
    NVIC_EnableIRQ(IRQn_Type::DMA0_DMA16_IRQn);
#ifdef TWISTED_PERF
    if (inHandlerMode())
    {
        twPerfCount(&twPerfCounters.audioIrqOffFromHandler);
        return;
    }
    if (audioIrqOff)
    {
        audioIrqOff = false;
        const uint32_t held = DWT->CYCCNT - audioIrqOffStart;
        if (audioIrqOffIntended) // TWP-068: the file manager's own stop of the audio engine
        {
            twPerfCounters.audioStopCount = twPerfCounters.audioStopCount + 1u;
            if (held > twPerfCounters.audioStopMaxCycles)
            {
                twPerfCounters.audioStopMaxCycles = held;
                twPerfCounters.audioStopMaxCaller = audioIrqOffCaller;
            }
            return;
        }
        twPerfCounters.audioIrqOffCount = twPerfCounters.audioIrqOffCount + 1u;
        if (held > twPerfCounters.audioIrqOffMaxCycles)
        {
            twPerfCounters.audioIrqOffMaxCycles = held;
            twPerfCounters.audioIrqOffMaxCaller = audioIrqOffCaller;
        }
    }
#endif
}

bool isAudioInterruptEnabled()
{
    return NVIC_GetEnableIRQ(IRQn_Type::DMA0_DMA16_IRQn) != 0u;
}

AUDIO_CORE_RAM void disableAudioInterrupt() // Twisted (OD-011): small, called from ITC
{
    NVIC_DisableIRQ(IRQn_Type::DMA0_DMA16_IRQn);
#ifdef TWISTED_PERF
    if (inHandlerMode())
    {
        return; // counted once, at the matching enable
    }
    if (!audioIrqOff)
    {
        audioIrqOffStart = DWT->CYCCNT;
        audioIrqOffCaller = (uint32_t)__builtin_return_address(0);
        audioIrqOffIntended = twPerfCounters.audioStopIntended != 0u;
        audioIrqOff = true;
    }
#endif
}

AUDIO_CORE_RAM void holdAudioInterrupt()
{
    audioHolds = audioHolds + 1u;
    disableAudioInterrupt();
    __DSB();
    __ISB();
}

AUDIO_CORE_RAM void releaseAudioInterrupt()
{
    audioHolds = audioHolds - 1u;
    enableAudioInterrupt();
}
