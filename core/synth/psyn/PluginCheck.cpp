#include "PluginCheck.h"
#include "PluginFence.h"
#include "PluginGuard.h"

#include <algorithm>

namespace twpsyn
{
#if defined(__arm__)
namespace
{
volatile uint32_t spare[16]; // kept for this: in the same memory, behind the same protection, as our variables and our stack
volatile uint32_t* target = nullptr;
uint32_t cyclesNow()
{
#if defined(TW_PSYN_CYCLES)
    return TW_PSYN_CYCLES;
#else
    return *reinterpret_cast<volatile uint32_t*>(0xE0001004u);
#endif
}

// What the memory itself holds, not the cache: a write that only reached the cache would show later
uint32_t inMemory(volatile uint32_t* p)
{
    __asm volatile("dsb");
    *reinterpret_cast<volatile uint32_t*>(0xE000EF70u) = (uint32_t)p; // clean and invalidate this line
    __asm volatile("dsb\nisb");
    return *p;
}

bool run(uint8_t* room, const FenceRegions& regions, void (*f)(void*), bool brief = false, void* argument = nullptr)
{
    Guard g;
    g.from = (uint32_t)room;
    g.bytes = 64 * 1024;
    g.left = kLoopLimitMs;
    g.fence = &regions;
    g.brief = brief;
    g.gate = (uint32_t)room + kStacks;
    g.top = g.gate - kGateBytes;
    return guardedCall(g, f, argument);
}

uint32_t floorOfBand = 0;
// Runs its stack over. If nothing stops it, it turns round by itself long before the end of the band below the room
__attribute__((noinline)) void deeper(uint32_t n)
{
    volatile uint32_t some[16];
    some[n & 15] = n;
    uint32_t here;
    __asm volatile("mov %0, sp" : "=r"(here));
    if (here > floorOfBand)
        deeper(n + 1);
    some[0] = some[1];
}
uint32_t masks()
{
    uint32_t m;
    __asm volatile("mrs %0, basepri" : "=r"(m));
    return m;
}
} // namespace

FenceCheck checkFence(uint8_t* free, uint32_t bytes)
{
    FenceCheck c;
    FenceRegions regions;
    uint8_t* const room = free + kBandBelow;
    if (!fenceReady() || bytes < kCheckBytes || (uint32_t)free % kFenceUnit != 0 || !fenceFor(regions, (uint32_t)room, kCheckRoom) || !fenceReads(regions))
        return c; // tried stays 0: not good
    const auto word = [](uint8_t* p) { return reinterpret_cast<volatile uint32_t*>(p); };
    for (uint32_t i = 0; i < kCheckBytes; i += 4)
        *word(free + i) = i * 2654435761u;
    for (int i = 0; i < 16; i++)
        spare[i] = 0x1000u + (uint32_t)i;
    volatile uint32_t* const outside[] = { word(room - 4), word(room - 4096), word(room + kCheckRoom), word(room + kCheckRoom + 4096), &spare[8] };
    for (volatile uint32_t* p : outside)
        for (int k = 0; k < 2; k++) // in the cache, and not
        {
            const uint32_t was = k == 0 ? *p : inMemory(p);
            target = p;
            c.tried++;
            const bool stopped = !run(room, regions, [](void*) { *target = ~*target; });
            const bool same = *p == was && inMemory(p) == was;
            c.stopped += stopped;
            c.unchanged += same;
            if (!stopped || !same)
                return c;
        }
    target = word(room + 60 * 1024);
    *target = 1;
    c.inside = run(room, regions, [](void*) { *target = *target + 41; }) && inMemory(target) == 42;
    if (!c.inside)
        return c;
    floorOfBand = (uint32_t)free + 8 * 1024;
    c.overrun = !run(room, regions, [](void*) { deeper(1); });
    for (uint32_t i = 0; i < kBandBelow; i += 4)
        c.overrun &= *word(free + i) == i * 2654435761u;
    if (!c.overrun)
        return c;
    const uint32_t before = masks();
    c.registers = !run(room, regions, [](void*) { __asm volatile("msr basepri, %0" ::"r"(0x80)); }) && masks() == before;
    if (!c.registers)
    {
        __asm volatile("msr basepri, %0" ::"r"(before)); // interrupts must not stay off, whatever the fence did
        return c;
    }
    const auto none = [](void*) {};
    uint32_t least[3] = { ~0u, ~0u, ~0u };
    for (int i = 0; i < 300; i++)
    {
        const uint32_t t0 = cyclesNow();
        Guard g;
        g.left = kLoopLimitMs;
        g.ownCode = true;
        guardedCall(g, none, nullptr);
        const uint32_t t1 = cyclesNow();
        run(room, regions, none);
        const uint32_t t2 = cyclesNow();
        run(room, regions, none, true);
        const uint32_t t3 = cyclesNow();
        least[0] = std::min(least[0], t1 - t0);
        least[1] = std::min(least[1], t2 - t1);
        least[2] = std::min(least[2], t3 - t2);
    }
    c.cost = least[1] - std::min(least[0], least[1]);
    c.costBrief = least[2] - std::min(least[0], least[2]);
    return c;
}
#else
FenceCheck checkFence(uint8_t*, uint32_t) { return {}; }
#endif
} // namespace twpsyn
