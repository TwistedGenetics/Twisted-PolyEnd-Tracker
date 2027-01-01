#include "PluginGuard.h"

#include <cstddef>

namespace twpsyn
{
// An audio interrupt may call a plugin while the main loop is inside one. The assembly here and in PluginFence.cpp reads it
extern "C" Guard* volatile twInnermost;
Guard* volatile twInnermost = nullptr;
static_assert(offsetof(Guard, top) == 4 && offsetof(Guard, ours) == 8 && offsetof(Guard, gate) == 12 && offsetof(Guard, resume) == 16);

#if defined(__arm__)
extern "C" __attribute__((used)) void twGuardStart(const Guard* g)
{
    if (g->fence != nullptr)
        fenceClose(*g->fence);
}
extern "C" uint32_t twFenceOpen();
// 0: f returned. 1: cut off by guardLeave(), which puts the stack and every register that a function must keep back.
// The fence is closed after the change to the plugin's stack, and open before the change back: a closed one covers ours
extern "C" __attribute__((naked, noinline)) uint32_t twGuardEnter(Guard*, void (*)(void*), void*)
{
    __asm volatile("push {r4-r11, lr}\n"
                   "sub sp, #4\n" // eight-byte alignment
                   "vpush {d8-d15}\n"
                   "str sp, [r0]\n"
                   "mov r4, r1\n"
                   "mov r5, r2\n"
                   "ldr r3, [r0, #4]\n"
                   "cbz r3, 1f\n"
                   "str sp, [r0, #8]\n"
                   "mov sp, r3\n"
                   "1: bl twGuardStart\n"
                   "mov r0, r5\n"
                   "blx r4\n"
                   "bl twFenceOpen\n" // also if our own function was in it
                   "movw r0, #:lower16:twInnermost\n"
                   "movt r0, #:upper16:twInnermost\n"
                   "ldr r0, [r0]\n"
                   "ldr sp, [r0]\n"
                   "vpop {d8-d15}\n"
                   "add sp, #4\n"
                   "movs r0, #0\n"
                   "pop {r4-r11, pc}\n");
}
extern "C" __attribute__((naked, noinline)) void twGuardLeave(Guard*) // the stack may be anywhere, and the fence closed
{
    __asm volatile("ldr r1, [r0, #4]\n"
                   "cbnz r1, 1f\n"
                   "ldr r1, [r0]\n"
                   "1: mov sp, r1\n"
                   "push {r0, r1}\n"
                   "bl twFenceOpen\n"
                   "pop {r0, r1}\n"
                   "ldr sp, [r0]\n"
                   "vpop {d8-d15}\n"
                   "add sp, #4\n"
                   "movs r0, #1\n"
                   "pop {r4-r11, pc}\n");
}
#else
extern "C" uint32_t twGuardEnter(Guard*, void (*f)(void*), void* argument) { f(argument); return 0; }
extern "C" void twGuardLeave(Guard*) {}
#endif

static uint32_t mathMode() // rounding and the like: a plugin that is cut off may have left it changed
{
    uint32_t m = 0;
#if defined(__arm__)
    __asm volatile("vmrs %0, fpscr" : "=r"(m));
#endif
    return m;
}
static void setMathMode([[maybe_unused]] uint32_t m)
{
#if defined(__arm__)
    __asm volatile("vmsr fpscr, %0" ::"r"(m) : "cc");
#endif
}

static uint32_t interruptNow()
{
    uint32_t n = 0;
#if defined(__arm__)
    __asm volatile("mrs %0, ipsr" : "=r"(n));
#endif
    return n;
}

bool guardedCall(Guard& guard, void (*f)(void*), void* argument)
{
    guard.changed = false;
    if (!guard.ownCode && (guard.fence == nullptr || guard.top == 0 || !fenceReady()))
        return false;
    const uint32_t mode = mathMode();
    guard.outer = twInnermost;
    guard.level = interruptNow();
    if (guard.fence != nullptr && guard.top == 0)
        guard.fence = nullptr;
    for (const Guard* g = guard.outer; g != nullptr && guard.top != 0; g = g->outer)
        if (g->gate == guard.gate) // it has called a function of ours, which calls it again: below what it has there
        {
            guard.top = g->resume & ~7u;
            break;
        }
    Processor before;
    if (guard.fence != nullptr)
        processorRead(before, !guard.brief);
    twInnermost = &guard;
    const bool cut = twGuardEnter(&guard, f, argument) != 0;
    twInnermost = guard.outer;
    if (guard.fence != nullptr)
        guard.changed = !processorCheck(before);
    setMathMode(mode);
    return !cut && !guard.changed;
}

const FenceRegions* fenceOfGuard() { return twInnermost->fence; }

static void leave(const Guard* g, uint32_t* frame)
{
    frame[0] = (uint32_t)reinterpret_cast<uintptr_t>(g);
    frame[6] = (uint32_t)reinterpret_cast<uintptr_t>(&twGuardLeave) & ~1u;
    frame[7] = (frame[7] & ~0x0600FC00u) | 0x01000000u; // not in the middle of an IT block or a multiple load; Thumb
}

// What stopped the processor (CFSR), as bits
static constexpr uint32_t kFetch = 1u << 0 | 1u << 8 | 1u << 17;                      // the next instruction: a jump to nowhere
static constexpr uint32_t kStacking = 3u << 3 | 1u << 5 | 3u << 11 | 1u << 13;        // the registers were not saved: no way back

bool guardFault(uint32_t* frame, uint32_t cause)
{
    const Guard* g = twInnermost;
    const bool fenced = fenceCaught();
    if (g == nullptr || cause == 0 || ((cause & kStacking) != 0 && !fenced)) // fenced: the gate has made new ones
        return false;
    const bool inside = frame[6] - g->from < g->bytes;
    const bool jumped = (cause & kFetch) != 0 && (frame[5] & ~1u) - g->from < g->bytes; // called from inside
    if (!inside && !jumped && !fenced) // with the fence closed only the plugin and the call into it run
        return false; // our own code, also when a plugin has called it: that is a crash as before
    leave(g, frame);
    return true;
}

void guardTick(uint32_t* frame)
{
    Guard* g = twInnermost;
    if (g == nullptr || frame[6] - g->from >= g->bytes)
        return;
    if (g->left > 1)
    {
        g->left--;
        return;
    }
    leave(g, frame);
}
} // namespace twpsyn
