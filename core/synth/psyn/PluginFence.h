#pragma once
// Twisted (CE-009): while a plugin's own code runs, the processor's memory protection (MPU) makes everything outside the
// plugin's memory and the stack read-only: our variables, all samples, the project, the screen and the devices. A plugin that
// writes anywhere else is stopped at that write, before anything has changed, and is cut off as after a crash (PluginGuard.h).
//
// Interrupts that come meanwhile are our own code and must write. So the fence comes with a table of interrupt vectors of its
// own, whose entries open the fence, call the real handler, and close it again. Without a plugin running the MPU, the vectors and
// every interrupt are as they always were.
//
// Not covered: the stack (also of the functions that called the plugin), and the processor's own registers (0xE0000000 on).
#include <cstdint>

namespace twpsyn
{
struct FenceRegions // the plugin's memory and the stack, as MPU registers
{
    static constexpr int kCount = 5, kFirst = 11;
    uint32_t rbar[kCount], rasr[kCount];
};
static constexpr uint32_t kFenceUnit = 16 * 1024;            // a plugin's memory begins and ends on such a border
static constexpr uint32_t kFenceMost = 3 * 128 * 1024 + kFenceUnit; // and can be this long wherever it lies

// After the MPU and the vectors are set up. tick: the body of the 1 ms interrupt. Until then, or if the MPU is off or the stack
// does not fit a region, nothing is ever fenced
void fenceInit(uint32_t stackFrom, uint32_t stackEnd, void (*tick)(uint32_t* frame));
bool fenceReady();
bool fenceFor(FenceRegions& r, uint32_t from, uint32_t bytes); // false: not on the borders, or too long

void fenceClose(const FenceRegions& r);
bool fenceOpen(); // true: it was closed. Our own functions that a plugin calls open it, and close it if it was
bool fenceCaught(); // once after a fault: the fence was closed when it happened
const FenceRegions* fenceOfGuard(); // PluginGuard.cpp: those of the innermost call

struct Opened
{
    const bool was = fenceOpen();
    ~Opened()
    {
        if (was && fenceOfGuard() != nullptr)
            fenceClose(*fenceOfGuard());
    }
};
} // namespace twpsyn
