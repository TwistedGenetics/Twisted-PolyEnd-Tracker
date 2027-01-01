#include "PluginCheck.h"
#include "PluginFence.h"
#include "PluginGuard.h"

#include <algorithm>

namespace twpsyn
{
#if defined(__arm__)
namespace
{
volatile uint32_t ours = 0x12345678; // one of our variables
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

__attribute__((noinline)) void deeper(uint32_t n)
{
    volatile uint32_t some[16];
    some[n & 15] = n;
    if (n != 0)
        deeper(n + 1);
    some[0] = some[1];
}
} // namespace

FenceCheck checkFence(uint8_t* room)
{
    FenceCheck c;
    FenceRegions regions;
    if (!fenceReady() || !fenceFor(regions, (uint32_t)room, 64 * 1024))
        return c;
    uint32_t onOurStack = 0x5AA5;
    volatile uint32_t* const outside[] = { &ours, &onOurStack, reinterpret_cast<uint32_t*>(room - 4), reinterpret_cast<uint32_t*>(room - 4096),
                                           reinterpret_cast<uint32_t*>(room + 64 * 1024), reinterpret_cast<uint32_t*>(room + 68 * 1024) };
    for (volatile uint32_t* p : outside)
        for (int k = 0; k < 2; k++) // in the cache, and not
        {
            const uint32_t was = k == 0 ? *p : inMemory(p);
            target = p;
            c.tried++;
            c.stopped += !run(room, regions, [](void*) { *target = ~*target; });
            c.unchanged += *p == was && inMemory(p) == was;
        }
    target = reinterpret_cast<uint32_t*>(room + 60 * 1024);
    *target = 1;
    c.inside = run(room, regions, [](void*) { *target = *target + 41; }) && inMemory(target) == 42;
    uint32_t sum = 0;
    for (int i = 1; i <= 1024; i++)
        sum = sum * 31u + reinterpret_cast<uint32_t*>(room)[-i];
    c.overrun = !run(room, regions, [](void*) { deeper(1); });
    for (int i = 1; i <= 1024; i++)
        reinterpret_cast<volatile uint32_t*>(room)[-i];
    uint32_t after = 0;
    for (int i = 1; i <= 1024; i++)
        after = after * 31u + reinterpret_cast<uint32_t*>(room)[-i];
    c.overrun &= sum == after;
    c.registers = !run(room, regions, [](void*) { __asm volatile("msr basepri, %0" ::"r"(0x80)); });
    const auto none = [](void*) {};
    uint32_t least[3] = { ~0u, ~0u, ~0u };
    for (int i = 0; i < 300; i++)
    {
        const uint32_t t0 = cyclesNow();
        Guard g;
        g.left = kLoopLimitMs;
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
FenceCheck checkFence(uint8_t*) { return {}; }
#endif
} // namespace twpsyn
