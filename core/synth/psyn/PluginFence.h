#pragma once
// Twisted (CE-009): while a plugin's own code runs, the processor's memory protection (MPU) makes everything outside the
// plugin's memory read-only: our variables and our stack, all samples, the project, the screen and the devices. A plugin that
// writes anywhere else is stopped at that write, before anything has changed, and is cut off as after a crash (PluginGuard.h).
//
// Interrupts that come meanwhile are our own code and must write. So the fence comes with a table of interrupt vectors of its
// own, whose entries open the fence, call the real handler, and close it again. Without a plugin running the MPU, the vectors and
// every interrupt are as they always were.
//
// A plugin has two stacks in its own memory, one for calls from the main loop, one for calls from the audio interrupt: the
// second can come while the first is in use. They lie at the beginning, so one that runs over is stopped like any other write
// outside. Our interrupts leave them at once and work on our own stack: what they need can't be changed by the plugin, and it
// needs no room for them.
//
// The processor's own registers (0xE0000000 on) can't be fenced. They are compared after each call, and put back: processorCheck().
#include <cstdint>
#include <type_traits>

namespace twpsyn
{
struct FenceRegions // the plugin's memory, as MPU registers
{
    static constexpr int kCount = 5, kFirst = 11;
    uint32_t rbar[kCount], rasr[kCount];
};
static constexpr uint32_t kFenceUnit = 16 * 1024;            // a plugin's memory begins and ends on such a border
static constexpr uint32_t kGateBytes = 512;          // at the top of each stack
static constexpr uint32_t kLoopStack = 10 * 1024, kAudioStack = 6 * 1024, kStacks = kLoopStack + kAudioStack;
static constexpr uint32_t kFenceMost = 3 * 128 * 1024 + kFenceUnit; // and can be this long wherever it lies

// After the MPU and the vectors are set up. tick: the body of the 1 ms interrupt. Until then, or if the MPU is off, nothing is
// ever fenced
void fenceInit(void (*tick)(uint32_t* frame));
bool fenceReady();
bool fenceFor(FenceRegions& r, uint32_t from, uint32_t bytes); // false: not on the borders, or too long

// Before a plugin is loaded: the protection is as it was at the start, and takes these regions. false: nothing may run
bool fenceReads(const FenceRegions& r);

void fenceClose(const FenceRegions& r);
bool fenceOpen(); // true: it was closed
bool fenceCaught(); // once after a fault: the fence was closed when it happened
const FenceRegions* fenceOfGuard(); // PluginGuard.cpp: those of the innermost call

// The registers of the processor that code can change although the fence is closed: clock tick, priorities, memory protection,
// caches, fault handling, interrupts on or off
struct Processor
{
    static constexpr int kFixed = 12, kRegions = 16, kInterrupts = 5 + 40;
    uint32_t masks, fixed[kFixed], base[kRegions], size[kRegions], interrupts[kInterrupts];
    uint32_t visits; // of our own interrupts
    bool all;
};
void processorRead(Processor& p, bool all); // all: also the regions of the memory protection, and each device's interrupt
bool processorCheck(const Processor& before); // false: something was changed, and is as before again

// Our own functions that a plugin calls: with the fence open and on our own stack, and back as it was
extern "C" void twOnOurs(void (*f)(void*), void* argument);
template<class T, class F> T onOurs(F&& f)
{
    struct Work
    {
        F& f;
        std::conditional_t<std::is_void_v<T>, char, T> result{};
    } work{ f };
    twOnOurs(
      [](void* p)
      {
          Work& w = *static_cast<Work*>(p);
          if constexpr (std::is_void_v<T>)
              w.f();
          else
              w.result = w.f();
      },
      &work);
    if constexpr (!std::is_void_v<T>)
        return work.result;
}
} // namespace twpsyn
