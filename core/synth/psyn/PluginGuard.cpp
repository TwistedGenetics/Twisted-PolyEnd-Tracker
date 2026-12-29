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

bool guardedCall(Guard& guard, void (*f)(void*), void* argument)
{
    guard.outer = innermost;
    innermost = &guard;
    const bool cut = twGuardEnter(&guard, f, argument) != 0;
    innermost = guard.outer;
    return !cut;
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
    frame[0] = (uint32_t)reinterpret_cast<uintptr_t>(g);
    frame[6] = (uint32_t)reinterpret_cast<uintptr_t>(&twGuardLeave) & ~1u;
    frame[7] &= ~0x0600FC00u; // not in the middle of an IT block or a multiple load
}
} // namespace twpsyn
