#include "PluginFence.h"
#include "PluginGuard.h"

namespace twpsyn
{
#if defined(__arm__)
extern "C" Guard* volatile twInnermost; // PluginGuard.cpp
namespace
{
volatile uint32_t& reg(uint32_t address) { return *reinterpret_cast<volatile uint32_t*>(address); }
constexpr uint32_t kVtor = 0xE000ED08, kMpuType = 0xE000ED90, kMpuCtrl = 0xE000ED94, kRnr = 0xE000ED98, kRbar = 0xE000ED9C, kRasr = 0xE000EDA0;

// The regions of board.c that can be written: around the flash, fast memory (ITC, DTC, OCRAM), external memory, devices
constexpr uint8_t kOurs[] = { 2, 5, 6, 7, 8, 10 };
constexpr int kOursCount = sizeof(kOurs);
uint32_t normal[kOursCount];   // their RASR as board.c set it
uint32_t ourVectors = 0;       // 0: no fence
void (*tickBody)(uint32_t*) = nullptr;
volatile bool caught = false, strange = false; // strange: the fence was not as it had been closed
volatile uint32_t visits = 0;

constexpr uint32_t kAccess = 7u << 24, kReadOnly = 5u << 24, kFull = 3u << 24, kCached = 3u << 16;

struct Masked // no interrupt may find it half done
{
    uint32_t was;
    Masked() { __asm volatile("mrs %0, primask\ncpsid i" : "=r"(was)::"memory"); }
    ~Masked() { __asm volatile("msr primask, %0" ::"r"(was) : "memory"); }
};
void barrier() { __asm volatile("dsb\nisb" ::: "memory"); }

// Region with its eighths that covers exactly from to end. 2^power bytes
bool cover(uint32_t from, uint32_t end, int power, uint32_t& base, uint32_t& rasr)
{
    const uint32_t size = 1u << power, part = size / 8u;
    base = from & ~(size - 1u);
    if (from % part != 0 || end % part != 0 || end - base > size)
        return false;
    uint32_t off = 0;
    for (uint32_t i = 0; i < 8; i++)
        if (base + i * part < from || base + i * part >= end)
            off |= 1u << i;
    rasr = kFull | kCached | off << 8 | (uint32_t)(power - 1) << 1 | 1u;
    return true;
}
} // namespace

extern "C"
{
    __attribute__((used)) uint32_t twFenceOpen() { return fenceOpen(); }
    __attribute__((used)) void twFenceClose() { fenceClose(*fenceOfGuard()); }
    // The registers that were saved may not be there (its stack had run over). A copy, or what stands for them, goes to our stack,
    // where the real handler finds it. The plugin is always cut off afterwards, so no other register is needed
    __attribute__((used)) uint32_t* twFenceCaught(const uint32_t* frame)
    {
        fenceOpen();
        caught = true;
        const Guard& g = *twInnermost;
        uint32_t* const to = reinterpret_cast<uint32_t*>((g.ours - 64u) & ~7u);
        const bool lost = (reg(0xE000ED28) & (3u << 3 | 1u << 5 | 3u << 11 | 1u << 13)) != 0;
        for (int i = 0; i < 8; i++)
            to[i] = !lost ? frame[i] : i == 5 || i == 6 ? g.from : i == 7 ? 1u << 24 | g.level : 0u;
        to[7] &= ~(1u << 9);
        return to;
    }
    __attribute__((used)) uint32_t twFenceHandler() // the real one of the interrupt that runs
    {
        uint32_t n;
        __asm volatile("mrs %0, ipsr" : "=r"(n));
        return reinterpret_cast<const uint32_t*>(ourVectors)[n & 511u];
    }
    __attribute__((used)) void twFenceTick(uint32_t* frame) { tickBody(frame); }

    __attribute__((naked, noinline)) void twOnOurs(void (*)(void*), void*)
    {
        __asm volatile("push {r4, r5, r6, lr}\n"
                       "mov r4, r0\n"
                       "mov r5, r1\n"
                       "bl twFenceOpen\n"
                       "cbz r0, 1f\n"
                       "movw r3, #:lower16:twInnermost\n"
                       "movt r3, #:upper16:twInnermost\n"
                       "ldr r3, [r3]\n"
                       "str sp, [r3, #16]\n" // from here on it may be called once more
                       "mov r6, sp\n"
                       "ldr r2, [r3, #8]\n"
                       "mov sp, r2\n"
                       "mov r0, r5\n"
                       "blx r4\n"
                       "mov sp, r6\n"
                       "bl twFenceClose\n"
                       "pop {r4, r5, r6, pc}\n"
                       "1: mov r0, r5\n"
                       "blx r4\n"
                       "pop {r4, r5, r6, pc}\n");
    }
    __attribute__((used)) uint32_t twFenceEnter() // our stack
    {
        fenceOpen();
        visits = visits + 1;
        return twInnermost->ours;
    }

    // While the fence is closed ours can't be written, and the plugin's may be full: each gate begins in the words that are kept
    // for it. No other interrupt comes before it has left them
    __attribute__((naked, used)) void twGateIrq()
    {
        __asm volatile("cpsid i\n"
                       "mov r1, sp\n"
                       "movw r0, #:lower16:twInnermost\n"
                       "movt r0, #:upper16:twInnermost\n"
                       "ldr r0, [r0]\n"
                       "ldr r0, [r0, #12]\n"
                       "mov sp, r0\n"
                       "push {r1, r4, r5, lr}\n"
                       "bl twFenceEnter\n"
                       "mov r4, sp\n"
                       "mov sp, r0\n"
                       "cpsie i\n"
                       "isb\n"
                       "bl twFenceHandler\n"
                       "blx r0\n"
                       "cpsid i\n"
                       "mov sp, r4\n"
                       "bl twFenceClose\n"
                       "pop {r1, r4, r5, lr}\n"
                       "mov sp, r1\n"
                       "cpsie i\n"
                       "bx lr\n");
    }
    __attribute__((naked, used)) void twGateTick() // the highest priority. Its body needs the registers that were saved
    {
        __asm volatile("mov r1, sp\n"
                       "movw r0, #:lower16:twInnermost\n"
                       "movt r0, #:upper16:twInnermost\n"
                       "ldr r0, [r0]\n"
                       "ldr r0, [r0, #12]\n"
                       "mov sp, r0\n"
                       "push {r1, r4, r5, lr}\n"
                       "mov r5, r1\n"
                       "bl twFenceEnter\n"
                       "mov r4, sp\n"
                       "mov sp, r0\n"
                       "mov r0, r5\n"
                       "bl twFenceTick\n"
                       "mov sp, r4\n"
                       "bl twFenceClose\n"
                       "pop {r1, r4, r5, lr}\n"
                       "mov sp, r1\n"
                       "bx lr\n");
    }
    // As if the real handler had been called; the fence stays open. First of all: no floating-point registers are still to be
    // saved below a stack that has run over (FPCCR.LSPACT); and the return takes only the eight that are there
    __attribute__((naked, used)) void twGateFault()
    {
        __asm volatile("movw r2, #0xEF34\n"
                       "movt r2, #0xE000\n"
                       "ldr r3, [r2]\n"
                       "bic r3, r3, #1\n"
                       "str r3, [r2]\n"
                       "mov r1, sp\n"
                       "movw r0, #:lower16:twInnermost\n"
                       "movt r0, #:upper16:twInnermost\n"
                       "ldr r0, [r0]\n"
                       "ldr r0, [r0, #12]\n"
                       "mov sp, r0\n"
                       "orr lr, lr, #16\n"
                       "push {r1, lr}\n"
                       "mov r0, r1\n"
                       "bl twFenceCaught\n"
                       "pop {r1, lr}\n"
                       "mov sp, r0\n"
                       "push {r0, lr}\n"
                       "bl twFenceHandler\n"
                       "mov r12, r0\n"
                       "pop {r0, lr}\n"
                       "bx r12\n");
    }
}

#define G4 twGateIrq, twGateIrq, twGateIrq, twGateIrq
#define G16 G4, G4, G4, G4
// 16 of the processor, 160 devices. Flash; the processor wants them on a border of 1 KB
alignas(1024) extern void (*const fenceVectors[176])();
void (*const fenceVectors[176])() = { nullptr,     nullptr,     twGateIrq,   twGateFault, twGateFault, twGateFault, twGateFault, twGateIrq,
                                      twGateIrq,   twGateIrq,   twGateIrq,   twGateIrq,   twGateIrq,   twGateIrq,   twGateIrq,   twGateTick,
                                      G16,         G16,         G16,         G16,         G16,         G16,         G16,         G16,
                                      G16,         G16 };
#undef G4
#undef G16

void fenceInit(void (*tick)(uint32_t*))
{
    ourVectors = 0;
    if (tick == nullptr || (reg(kMpuCtrl) & 1u) == 0 || (reg(kMpuType) >> 8 & 255u) < 16)
        return;
    const Masked masked;
    for (int i = 0; i < kOursCount; i++)
    {
        reg(kRnr) = kOurs[i];
        normal[i] = reg(kRasr);
    }
    tickBody = tick;
    ourVectors = reg(kVtor);
}

bool fenceReady() { return ourVectors != 0; }

bool fenceFor(FenceRegions& r, uint32_t from, uint32_t bytes)
{
    constexpr int kPower = 17; // 128 KB, in eighths of kFenceUnit
    r.rbar[0] = r.rasr[0] = 0;
    const uint32_t end = from + bytes;
    for (int i = 1; i < FenceRegions::kCount; i++)
    {
        r.rbar[i] = r.rasr[i] = 0;
        if (from >= end)
            continue;
        const uint32_t border = (from & ~((1u << kPower) - 1u)) + (1u << kPower), to = border < end ? border : end;
        if (!cover(from, to, kPower, r.rbar[i], r.rasr[i]))
            return false;
        from = to;
    }
    return bytes != 0 && from >= end;
}

#ifdef TW_PSYN_TEST
} // namespace twpsyn
bool noFence = false; // the emulator's test of a protection that does nothing
namespace twpsyn
{
#endif
void fenceClose(const FenceRegions& r)
{
#ifdef TW_PSYN_TEST
    if (noFence)
        return;
#endif
    const Masked masked;
    reg(kVtor) = (uint32_t)reinterpret_cast<uintptr_t>(fenceVectors);
    __asm volatile("dmb" ::: "memory");
    for (int i = 0; i < FenceRegions::kCount; i++)
    {
        reg(kRbar) = r.rbar[i] | 1u << 4 | (uint32_t)(FenceRegions::kFirst + i);
        reg(kRasr) = r.rasr[i];
    }
    for (int i = 0; i < kOursCount; i++)
    {
        reg(kRnr) = kOurs[i];
        reg(kRasr) = (normal[i] & ~kAccess) | kReadOnly;
    }
    barrier();
}

bool fenceOpen()
{
    if (ourVectors == 0 || reg(kVtor) == ourVectors)
        return false;
    const Masked masked;
    __asm volatile("dmb" ::: "memory");
    bool as = reg(kVtor) == (uint32_t)reinterpret_cast<uintptr_t>(fenceVectors);
    for (int i = 0; i < kOursCount; i++)
    {
        reg(kRnr) = kOurs[i];
        as &= reg(kRasr) == ((normal[i] & ~kAccess) | kReadOnly);
        reg(kRasr) = normal[i];
    }
    for (int i = 0; i < FenceRegions::kCount; i++)
    {
        reg(kRnr) = (uint32_t)(FenceRegions::kFirst + i);
        reg(kRasr) = 0;
    }
    reg(kVtor) = ourVectors;
    barrier();
    if (!as)
        strange = true;
    return true;
}

bool fenceReads(const FenceRegions& r)
{
    if (ourVectors == 0)
        return false;
    const Masked masked;
    bool good = reg(kVtor) == ourVectors && (reg(kMpuCtrl) & 1u) != 0;
    for (int i = 0; i < kOursCount; i++) // what will be made read-only: there, switched on, and writable now
    {
        reg(kRnr) = kOurs[i];
        good &= reg(kRasr) == normal[i] && (normal[i] & 1u) != 0 && (normal[i] & kAccess) == kFull;
    }
    for (int i = 0; i < FenceRegions::kCount; i++)
    {
        reg(kRbar) = r.rbar[i] | 1u << 4 | (uint32_t)(FenceRegions::kFirst + i);
        reg(kRasr) = r.rasr[i];
        good &= reg(kRasr) == r.rasr[i] && ((r.rasr[i] & 1u) == 0 || (reg(kRbar) & ~31u) == (r.rbar[i] & ~31u));
        reg(kRasr) = 0;
    }
    barrier();
    return good;
}

bool fenceCaught()
{
    const bool was = caught;
    caught = false;
    return was;
}

namespace
{
constexpr uint32_t kFixedAt[Processor::kFixed] = {
    0xE000E010, 0xE000E014, // the 1 ms timer
    0xE000ED08, 0xE000ED14, // vectors; caches, branch prediction
    0xE000ED18, 0xE000ED1C, 0xE000ED20, // priorities of its own interrupts
    0xE000ED88, 0xE000EF34, // floating point
    0xE000ED10, 0xE000ED94, // sleep; MPU on
    0xE000EDFC, // debug, cycle counter
};
constexpr uint32_t kFixedMask[Processor::kFixed] = { 7, 0xFFFFFF, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, 0xC0000000, ~0u, ~0u, 1u << 24 };
uint32_t masksNow()
{
    uint32_t p, b, f, c;
    __asm volatile("mrs %0, primask\nmrs %1, basepri\nmrs %2, faultmask\nmrs %3, control" : "=r"(p), "=r"(b), "=r"(f), "=r"(c));
    return p | f << 1 | (c & 3u) << 2 | b << 8; // not CONTROL.FPCA
}
uint32_t interruptAt(int i) { return i < 5 ? 0xE000E100u + i * 4u : 0xE000E400u + (i - 5) * 4u; } // on or off; priorities
} // namespace

void processorRead(Processor& p, bool all)
{
    p.all = all;
    strange = false;
    p.masks = masksNow();
    const Masked masked;
    for (int i = 0; i < Processor::kFixed; i++)
        p.fixed[i] = reg(kFixedAt[i]) & kFixedMask[i];
    if (!all)
        return;
    for (int i = 0; i < Processor::kRegions; i++)
    {
        reg(kRnr) = (uint32_t)i;
        p.base[i] = reg(kRbar);
        p.size[i] = reg(kRasr);
    }
    p.visits = visits;
    for (int i = 0; i < Processor::kInterrupts; i++)
        p.interrupts[i] = reg(interruptAt(i));
}

bool processorCheck(const Processor& p)
{
    const uint32_t masks = masksNow();
    bool same = masks == p.masks && !strange;
    if ((masks & 2u) != 0 && (p.masks & 2u) == 0)
        __asm volatile("cpsie f");
    if (masks >> 8 != p.masks >> 8)
        __asm volatile("msr basepri, %0" ::"r"(p.masks >> 8));
    if (((masks ^ p.masks) & 12u) != 0)
        __asm volatile("mrs r3, control\nbic r3, r3, #3\norr r3, r3, %0\nmsr control, r3\nisb" ::"r"(p.masks >> 2 & 3u) : "r3");
    {
        const Masked masked;
        bool regions = true;
        for (int i = 0; i < (p.all ? Processor::kRegions : 0); i++)
        {
            reg(kRnr) = (uint32_t)i;
            if (((p.size[i] & 1u) != 0 && reg(kRbar) != p.base[i]) || reg(kRasr) != p.size[i])
            {
                regions = false;
                reg(kRasr) = 0;
                reg(kRbar) = p.base[i] & ~31u;
                reg(kRasr) = p.size[i];
            }
        }
        same &= regions;
        for (int i = 0; i < Processor::kFixed; i++)
            if ((reg(kFixedAt[i]) & kFixedMask[i]) != p.fixed[i])
            {
                same = false;
                reg(kFixedAt[i]) = (reg(kFixedAt[i]) & ~kFixedMask[i]) | p.fixed[i];
            }
        if (p.all && visits == p.visits) // otherwise one of our interrupts may have switched another on or off
            for (int i = 0; i < Processor::kInterrupts; i++)
                if (const uint32_t now = reg(interruptAt(i)); now != p.interrupts[i])
                {
                    same = false;
                    if (i < 5)
                        reg(interruptAt(i) + 0x80u) = now & ~p.interrupts[i]; // off again
                    reg(interruptAt(i)) = p.interrupts[i];
                }
        barrier();
    }
    if ((masks & 1u) == 0 && (p.masks & 1u) != 0)
        __asm volatile("cpsid i");
    if ((masks & 1u) != 0 && (p.masks & 1u) == 0)
        __asm volatile("cpsie i");
    return same;
}
#else // the host tests have no MPU
extern "C" void twOnOurs(void (*f)(void*), void* argument) { f(argument); }
void fenceInit(void (*)(uint32_t*)) {}
void processorRead(Processor&, bool) {}
bool processorCheck(const Processor&) { return true; }
bool fenceReady() { return false; }
bool fenceFor(FenceRegions&, uint32_t, uint32_t) { return false; }
void fenceClose(const FenceRegions&) {}
bool fenceOpen() { return false; }
bool fenceReads(const FenceRegions&) { return false; }
bool fenceCaught() { return false; }
#endif
} // namespace twpsyn
