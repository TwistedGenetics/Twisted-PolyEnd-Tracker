#pragma once
// Twisted (CE-009): gets the processor out of a plugin that never comes back. The 1 ms timer (highest priority) counts how
// often it finds the processor inside the plugin's own memory during one call. At the limit it does not return there, but
// to the end of guardedCall(), which then says so. Host code, the card and other interrupts are never cut short: their
// time is not counted, and only an address inside the plugin is ever replaced.
#include <cstdint>

#include "PluginFence.h"

namespace twpsyn
{
struct Guard
{
    uint32_t stack = 0; // written by guardedCall(); must stay first
    uint32_t from = 0, bytes = 0;
    uint32_t left = 0; // milliseconds
    Guard* outer = nullptr;
    const FenceRegions* fence = nullptr; // nullptr: everything can be written (PluginFence.h)
    bool startsOpen = false;             // our own code runs first, and closes it itself
};

// Found inside the same call twice: it has lasted 1 to 2 ms, where one voice's block takes about 0.1 to 0.3. The audio
// block lasts 2.9 ms, so the block in which a plugin hangs can still be finished in time.
static constexpr uint32_t kAudioLimitMs = 2;
static constexpr uint32_t kLoopLimitMs = 20; // from the main loop, which may hold the audio off meanwhile

// false: the plugin was cut off. Its state is unusable from then on
bool guardedCall(Guard& guard, void (*f)(void*), void* argument);

// From the 1 ms interrupt, with the registers that it saved (r0 to r3, r12, lr, pc, xpsr)
void guardTick(uint32_t* frame);
// From a fault handler, with CFSR. true: it was the plugin, which is cut off in the same way when the handler returns
bool guardFault(uint32_t* frame, uint32_t cause);
} // namespace twpsyn
