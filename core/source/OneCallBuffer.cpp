#include "OneCallBuffer.h"
#include <cr_section_macros.h>

namespace
{
__NOINIT(EXTERNAL_RAM) alignas(32) uint8_t block[kOneCallBufferBytes];
bool taken = false; // only the main loop gets this far

bool inInterrupt()
{
#ifdef __arm__
    uint32_t number;
    __asm volatile("mrs %0, ipsr" : "=r"(number));
    return (number & 0x1FF) != 0;
#else
    return false;
#endif
}
} // namespace

OneCallUse::OneCallUse() : mine(!inInterrupt() && !taken)
{
    if (mine)
        taken = true;
}

void OneCallUse::release()
{
    if (mine)
        taken = false;
    mine = false;
}

void* OneCallUse::memory()
{
    return block;
}
