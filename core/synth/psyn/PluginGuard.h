#pragma once
// Twisted (CE-009): gets the processor out of a plugin that never comes back. The 1 ms timer (highest priority) counts how
// often it finds the processor inside the plugin's own memory during one call. At the limit it does not return there, but
// to the end of guardedCall(), which then says so. Host code, the card and other interrupts are never cut short: their
// time is not counted, and only an address inside the plugin is ever replaced.
#include <cstdint>

namespace twpsyn
{
struct Guard
{
    uint32_t stack = 0; // written by guardedCall(); must stay first
    uint32_t from = 0, bytes = 0;
    uint32_t left = 0; // milliseconds
    Guard* outer = nullptr;
};

static constexpr uint32_t kAudioLimitMs = 8;  // a block of all voices lasts 2.9 ms and normally takes well under 1
static constexpr uint32_t kLoopLimitMs = 100; // from the main loop

// false: the plugin was cut off. Its state is unusable from then on
bool guardedCall(Guard& guard, void (*f)(void*), void* argument);

// From the 1 ms interrupt, with the registers that it saved (r0 to r3, r12, lr, pc, xpsr)
void guardTick(uint32_t* frame);
} // namespace twpsyn
