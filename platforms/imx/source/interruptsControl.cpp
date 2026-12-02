#include "MIMXRT1051.h"
#include "config.h"

#ifdef TWISTED_PERF
// Twisted (developer builds): how long the audio interrupt is held off, for the
// profiler's /TwistedPerf.txt. The NVIC enable/disable does not nest, so the time
// runs from the first disable to the next enable.
#include "TwistedPerf.h"

static volatile uint32_t audioIrqOffStart;
static volatile uint32_t audioIrqOffCaller;
static volatile bool audioIrqOff;
#endif

AUDIO_CORE_FLASH void enableAudioInterrupt()
{
    NVIC_EnableIRQ(IRQn_Type::DMA0_DMA16_IRQn);
#ifdef TWISTED_PERF
    if (audioIrqOff)
    {
        audioIrqOff = false;
        const uint32_t held = DWT->CYCCNT - audioIrqOffStart;
        twPerfCounters.audioIrqOffCount = twPerfCounters.audioIrqOffCount + 1u;
        if (held > twPerfCounters.audioIrqOffMaxCycles)
        {
            twPerfCounters.audioIrqOffMaxCycles = held;
            twPerfCounters.audioIrqOffMaxCaller = audioIrqOffCaller;
        }
    }
#endif
}

AUDIO_CORE_FLASH void disableAudioInterrupt()
{
    NVIC_DisableIRQ(IRQn_Type::DMA0_DMA16_IRQn);
#ifdef TWISTED_PERF
    if (!audioIrqOff)
    {
        audioIrqOffStart = DWT->CYCCNT;
        audioIrqOffCaller = (uint32_t)__builtin_return_address(0);
        audioIrqOff = true;
    }
#endif
}
