#include "PluginGuard.h"

namespace twpsyn
{
static Guard* volatile innermost = nullptr; // an audio interrupt may call a plugin while the main loop is inside one

#if defined(__arm__)
// 0: f returned. 1: cut off by guardLeave(), which puts the stack and every register that a function must keep back
extern "C" __attribute__((naked, noinline)) uint32_t twGuardEnter(Guard*, void (*)(void*), void*)
{
    __asm volatile("push {r4-r11, lr}\n"
                   "sub sp, #4\n" // eight-byte alignment
                   "vpush {d8-d15}\n"
                   "str sp, [r0]\n"
                   "mov r3, r1\n"
                   "mov r0, r2\n"
                   "blx r3\n"
                   "vpop {d8-d15}\n"
                   "add sp, #4\n"
                   "movs r0, #0\n"
                   "pop {r4-r11, pc}\n");
}
extern "C" __attribute__((naked, noinline)) void twGuardLeave(Guard*)
{
    __asm volatile("ldr sp, [r0]\n"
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

bool guardedCall(Guard& guard, void (*f)(void*), void* argument)
{
    const uint32_t mode = mathMode();
    guard.outer = innermost;
    innermost = &guard;
    if (guard.fence != nullptr && !guard.startsOpen)
        fenceClose(*guard.fence);
    const bool cut = twGuardEnter(&guard, f, argument) != 0;
    fenceOpen(); // also if our own function was in it when the plugin was cut off
    innermost = guard.outer;
    setMathMode(mode);
    return !cut;
}

const FenceRegions* fenceOfGuard() { return innermost->fence; }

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
    const Guard* g = innermost;
    const bool fenced = fenceCaught();
    if (g == nullptr || cause == 0 || (cause & kStacking) != 0)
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
    Guard* g = innermost;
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
