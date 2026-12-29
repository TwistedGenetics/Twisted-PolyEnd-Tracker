#include "MK66F18.h"
#include "core_cm4.h"

// Counted before the interrupt goes off and after it was off: a handler that comes in between finds and leaves the same count
static volatile uint32_t audioHolds;

void enableAudioInterrupt()
{
    if (audioHolds != 0u) // D6: a note start is not complete yet
    {
        return;
    }
    NVIC_EnableIRQ(IRQn_Type::DMA1_DMA17_IRQn);
}

bool isAudioInterruptEnabled()
{
    // NVIC Interrupt Set-Enable registers (this CMSIS has no NVIC_GetEnableIRQ)
    const uint32_t irq = (uint32_t)IRQn_Type::DMA1_DMA17_IRQn;
    const volatile uint32_t* iser = (const volatile uint32_t*)0xE000E100u;
    return (iser[irq >> 5] & (1u << (irq & 31u))) != 0u;
}

void disableAudioInterrupt()
{
    NVIC_DisableIRQ(IRQn_Type::DMA1_DMA17_IRQn);
}

void holdAudioInterrupt()
{
    audioHolds = audioHolds + 1u;
    disableAudioInterrupt();
    __DSB();
    __ISB();
}

void releaseAudioInterrupt()
{
    audioHolds = audioHolds - 1u;
    enableAudioInterrupt();
}
