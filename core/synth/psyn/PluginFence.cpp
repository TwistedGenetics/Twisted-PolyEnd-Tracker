#include "PluginFence.h"

namespace twpsyn
{
#if defined(__arm__)
namespace
{
volatile uint32_t& reg(uint32_t address) { return *reinterpret_cast<volatile uint32_t*>(address); }
constexpr uint32_t kVtor = 0xE000ED08, kMpuType = 0xE000ED90, kMpuCtrl = 0xE000ED94, kRnr = 0xE000ED98, kRbar = 0xE000ED9C, kRasr = 0xE000EDA0;

// The regions of board.c that can be written: fast memory (ITC, DTC, OCRAM), external memory, devices
constexpr uint8_t kOurs[] = { 5, 6, 7, 8, 10 };
constexpr int kOursCount = sizeof(kOurs);
uint32_t normal[kOursCount];   // their RASR as board.c set it
uint32_t ourVectors = 0;       // 0: no fence
void (*tickBody)(uint32_t*) = nullptr;
volatile bool caught = false;
uint32_t stackRbar, stackRasr;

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
    __attribute__((used)) void twFenceOpen() { fenceOpen(); }
    __attribute__((used)) void twFenceClose() { fenceClose(*fenceOfGuard()); }
    __attribute__((used)) void twFenceCaught()
    {
        fenceOpen();
        caught = true;
    }
    __attribute__((used)) uint32_t twFenceHandler() // the real one of the interrupt that runs
    {
        uint32_t n;
        __asm volatile("mrs %0, ipsr" : "=r"(n));
        return reinterpret_cast<const uint32_t*>(ourVectors)[n & 511u];
    }
    __attribute__((used)) void twFenceTick(uint32_t* frame) { tickBody(frame); }

    __attribute__((naked, used)) void twGateIrq()
    {
        __asm volatile("push {r4, lr}\n"
                       "bl twFenceOpen\n"
                       "bl twFenceHandler\n"
                       "blx r0\n"
                       "bl twFenceClose\n"
                       "pop {r4, pc}\n");
    }
    __attribute__((naked, used)) void twGateTick() // its body needs the registers that were saved
    {
        __asm volatile("tst lr, #4\n"
                       "ite eq\n"
                       "mrseq r0, msp\n"
                       "mrsne r0, psp\n"
                       "push {r0, lr}\n"
                       "bl twFenceOpen\n"
                       "ldr r0, [sp]\n"
                       "bl twFenceTick\n"
                       "bl twFenceClose\n"
                       "pop {r0, pc}\n");
    }
    __attribute__((naked, used)) void twGateFault() // as if the real handler had been called; the fence stays open
    {
        __asm volatile("push {r0, lr}\n"
                       "bl twFenceCaught\n"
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

void fenceInit(uint32_t stackFrom, uint32_t stackEnd, void (*tick)(uint32_t*))
{
    ourVectors = 0;
    if (tick == nullptr || (reg(kMpuCtrl) & 1u) == 0 || (reg(kMpuType) >> 8 & 255u) < 16)
        return;
    bool fits = false;
    for (int power = 8; power <= 20 && !fits; power++)
        fits = cover(stackFrom, stackEnd, power, stackRbar, stackRasr);
    if (!fits)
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
    r.rbar[0] = stackRbar;
    r.rasr[0] = stackRasr;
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

void fenceClose(const FenceRegions& r)
{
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
    for (int i = 0; i < kOursCount; i++)
    {
        reg(kRnr) = kOurs[i];
        reg(kRasr) = normal[i];
    }
    for (int i = 0; i < FenceRegions::kCount; i++)
    {
        reg(kRnr) = (uint32_t)(FenceRegions::kFirst + i);
        reg(kRasr) = 0;
    }
    reg(kVtor) = ourVectors;
    barrier();
    return true;
}

bool fenceCaught()
{
    const bool was = caught;
    caught = false;
    return was;
}
#else // the host tests have no MPU
void fenceInit(uint32_t, uint32_t, void (*)(uint32_t*)) {}
bool fenceReady() { return false; }
bool fenceFor(FenceRegions&, uint32_t, uint32_t) { return false; }
void fenceClose(const FenceRegions&) {}
bool fenceOpen() { return false; }
bool fenceCaught() { return false; }
#endif
} // namespace twpsyn
