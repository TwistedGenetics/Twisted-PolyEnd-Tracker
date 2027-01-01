// Twisted: a crash and freeze recorder. The stock firmware stops dead on a fault ("B ." / while (1)), which looks
// like a freeze and leaves nothing to go on. Here a fault, running out of heap memory, or the main loop not coming
// round for 10 seconds (while the file manager is idle, so long loads and saves never trip it) records where the
// processor was into memory that survives a reset, then restarts the Tracker. The next start writes the report to
// /TwistedCrash.txt on the SD card and says so on screen.

#include "fsl_device_registers.h" // host tests supply a stand-in (tools/perf/stubs)

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <malloc.h>

bool twHeapCheck(uint32_t* freeBytes); // TWP-067 (TwistedHeap.h): the heap's free bytes, false if its list is damaged

extern volatile uint32_t msTicks;
extern volatile uint32_t cyclesTicks;

namespace
{
constexpr uint32_t kMagic = 0x54574352u; // "TWCR"
constexpr uint32_t kFreezeMs = 10000;
constexpr uint32_t kStartFreezeMs = 60000; // while starting, also in the middle of a long load
constexpr int kCrumbs = 8;

enum Type : uint32_t
{
    kHardFault = 1,
    kMemFault,
    kBusFault,
    kUsageFault,
    kFreeze,
    kOutOfMemory,
    kBootStage, // IR-013: start-up did not reach the main loop; "pc" holds the last stage reached
    kHeapDamaged, // TWP-067: the heap's free list failed its check; "size" holds the bad link
};

struct Record
{
    uint32_t magic;
    uint32_t type;
    uint32_t pc, lr, xpsr, sp;
    uint32_t cfsr, hfsr, mmfar, bfar;
    uint32_t size, heapFree;
    uint32_t uptimeMs;
    uint32_t crumbs[kCrumbs];
    uint32_t crumbHead;
    uint32_t sum;
};

__attribute__((section(".noinit.twcrash"))) Record rec;
Record pending;
bool havePending = false;
uint32_t resetReason = 0; // SRC->SRSR at start-up

// A copy of the essentials in the SNVS general-purpose registers, which keep their contents through a reset even
// when the boot loader reuses the RAM the full record is in.
constexpr uint32_t kSnvsMagic = 0x5457u; // "TW"
void snvsSave(const Record& r)
{
    const uint32_t count = r.crumbHead < kCrumbs ? r.crumbHead : kCrumbs;
    uint32_t packed = 0;
    for (uint32_t i = 0; i < 4 && i < count; i++)
        packed |= (r.crumbs[(r.crumbHead - 1 - i) % kCrumbs] & 0xFFu) << (8 * i); // newest first
    SNVS->LPGPR[2] = (kSnvsMagic << 16) | ((r.type & 0xFFu) << 8) | (r.xpsr & 0xFFu);
    SNVS->LPGPR[3] = r.pc;
    SNVS->LPGPR[4] = r.lr;
    SNVS->LPGPR[5] = r.cfsr;
    SNVS->LPGPR[6] = packed;
    SNVS->LPGPR[7] = (r.uptimeMs / 1000u) | (r.size << 20);
}
bool snvsLoad(Record& r)
{
    const uint32_t w = SNVS->LPGPR[2];
    if ((w >> 16) != kSnvsMagic)
        return false;
    std::memset(&r, 0, sizeof(r));
    r.type = (w >> 8) & 0xFFu;
    r.xpsr = w & 0xFFu;
    r.pc = SNVS->LPGPR[3];
    r.lr = SNVS->LPGPR[4];
    r.cfsr = SNVS->LPGPR[5];
    const uint32_t packed = SNVS->LPGPR[6];
    for (uint32_t i = 0; i < 4; i++)
        r.crumbs[3 - i] = (packed >> (8 * i)) & 0xFFu;
    r.crumbHead = 4;
    r.uptimeMs = (SNVS->LPGPR[7] & 0xFFFFFu) * 1000u;
    r.size = SNVS->LPGPR[7] >> 20;
    return true;
}
void snvsClear()
{
    SNVS->LPGPR[2] = 0;
}

#ifdef TWISTED_BOOT_TRACE
// IR-013: the last start-up stage reached, in the same registers and layout as a crash record, so that whichever
// firmware starts next (this one, or the v1.20.1 recovery firmware) reports it in /TwistedCrash.txt. Only called
// from main(), after twCrashInit() has taken any earlier record. A real fault overwrites it with its own record.
void snvsBootStage(uint32_t stage)
{
    SNVS->LPGPR[3] = stage;
    SNVS->LPGPR[4] = 0;
    SNVS->LPGPR[5] = 0;
    SNVS->LPGPR[6] = 0;
    SNVS->LPGPR[7] = 0;
    SNVS->LPGPR[2] = (kSnvsMagic << 16) | (static_cast<uint32_t>(kBootStage) << 8);
}
#endif

// Safe Boot (TG-179): how the last starts ended, in a register of its own that also keeps its contents through a reset.
// A start that crashed counts 3, one that was switched off before it had finished 2. From kSafeScore on - two crashes, or
// three starts that hung - the next start does not open the last project by itself.
constexpr uint32_t kStartMagic = 0x5453u, kStartOpen = 0x100u, kSafeScore = 6;
uint32_t startScore = 0;
bool starting = false;
void startSave(bool open)
{
    SNVS->LPGPR[1] = (kStartMagic << 16) | (open ? kStartOpen : 0u) | startScore;
}
void startBegin(bool crashed)
{
    const uint32_t w = SNVS->LPGPR[1];
    startScore = (w >> 16) == kStartMagic ? w & 0xFFu : 0u;
    if ((w >> 16) == kStartMagic && (w & kStartOpen) != 0u)
        startScore += crashed ? 3u : 2u;
    if (startScore > 30u)
        startScore = 30u;
    starting = true;
    startSave(true);
}

uint32_t checksum(const Record& r)
{
    const uint32_t* w = reinterpret_cast<const uint32_t*>(&r);
    uint32_t s = 0x9E3779B9u;
    for (size_t i = 0; i < offsetof(Record, sum) / 4; i++)
        s = (s ^ w[i]) * 16777619u;
    return s;
}

volatile uint32_t crumbs[kCrumbs];
volatile uint32_t crumbHead = 0;
volatile uint32_t heartbeat = 0;
volatile uint32_t armed = 0;
uint32_t lastBeat = 0, lastBeatMs = 0;
bool capturing = false;
uint32_t oomFree = 0;

#ifdef TWISTED_BOOT_TRACE
// IR-013 boot trace state (internal RAM .bss)
constexpr uint32_t kBootSettleMs = 5000; // main-loop time after which start-up counts as finished
bool traceHeld = false;   // a real record from before this start is still in the SNVS registers: do not touch them
bool loopSeen = false;    // the main loop has come round at least once
bool bootFinished = false;
uint32_t loopStartMs = 0;
#endif
} // namespace

namespace twpsyn
{
bool guardFault(uint32_t* frame, uint32_t cause); // synth/psyn/PluginGuard.cpp
}

uint32_t twResetReason() { return resetReason; } // plugin test firmware

extern "C"
{
    // frame: the stacked registers of the code that was running (r0 r1 r2 r3 r12 lr pc xpsr), or 0
    __attribute__((used, noreturn)) void twCrashCapture(uint32_t* frame, uint32_t type, uint32_t size)
    {
        __disable_irq();
        if (!capturing)
        {
            capturing = true;
            std::memset(&rec, 0, sizeof(rec));
            rec.type = type;
            if (frame != nullptr)
            {
                rec.lr = frame[5];
                rec.pc = frame[6];
                rec.xpsr = frame[7];
                rec.sp = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(frame));
            }
            rec.cfsr = SCB->CFSR;
            rec.hfsr = SCB->HFSR;
            rec.mmfar = SCB->MMFAR;
            rec.bfar = SCB->BFAR;
            rec.size = size;
            rec.heapFree = type == kOutOfMemory ? oomFree : 0;
            rec.uptimeMs = msTicks;
            for (int i = 0; i < kCrumbs; i++)
                rec.crumbs[i] = crumbs[i];
            rec.crumbHead = crumbHead;
            // TWP-056: the magic word is part of the checksum, so it must be set first. v1.20.1 set it after, so
            // its full RAM record never passed the check at the next start and only the short SNVS form was used.
            rec.magic = kMagic;
            rec.sum = checksum(rec);
            snvsSave(rec);
            __DSB();
        }
        NVIC_SystemReset();
        while (1)
        {
        }
    }

    void twCrashOutOfMemory(size_t size, void* caller)
    {
        uint32_t frame[8] = {};
        frame[5] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(caller));
        frame[6] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(caller));
        uint32_t freeBytes = 0;
        oomFree = twHeapCheck(&freeBytes) ? freeBytes : 0xFFFFFFFFu; // all ones: the list itself is damaged
        twCrashCapture(frame, kOutOfMemory, static_cast<uint32_t>(size));
    }

    // TWP-067: the once-a-second heap check found the free list damaged. Recorded and restarted at once,
    // while the steps still show what ran in the last second, rather than left to fault somewhere unrelated.
    void twCrashHeapDamaged(uint32_t badLink, void* caller)
    {
        uint32_t frame[8] = {};
        frame[5] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(caller));
        frame[6] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(caller));
        twCrashCapture(frame, kHeapDamaged, badLink);
    }

    // from the SysTick interrupt (the highest priority), every millisecond
    void twCrashTick(uint32_t* frame)
    {
        const uint32_t beat = heartbeat;
        if (beat != lastBeat || (!armed && !starting))
        {
            lastBeat = beat;
            lastBeatMs = msTicks;
            return;
        }
        if (msTicks - lastBeatMs > (starting && !armed ? kStartFreezeMs : kFreezeMs))
            twCrashCapture(frame, kFreeze, 0);
    }

    // Safe Boot (TG-179)
    int twStartFailures() { return static_cast<int>(startScore / 3u); }
    int twStartIsUnsafe() { return startScore >= kSafeScore ? 1 : 0; }
    void twStartWaits() // for the owner or a card: being switched off now is no failure
    {
        if (starting)
            startSave(false);
        starting = false;
    }
    void twStartGoesOn()
    {
        if (!starting)
            startSave(true);
        lastBeatMs = msTicks;
        starting = true;
    }
    void twStartWorked()
    {
        startScore = 0;
        starting = false;
        startSave(false);
    }

    void twCrashHeartbeat()
    {
        heartbeat = heartbeat + 1;
    }

    void twCrashArm(int on)
    {
        if (on && !armed)
            lastBeatMs = msTicks; // count from now
        armed = on ? 1u : 0u;
    }

    // IR-013 boot trace (builds with TWISTED_BOOT_TRACE only; otherwise these do nothing)
    // Rules (review 06):
    //  - a stage mark is only written when the SNVS registers hold no real record. While a record from before
    //    this start is waiting to be written to the card (traceHeld), the registers are left alone;
    //  - a real fault always overwrites a stage mark (twCrashCapture -> snvsSave);
    //  - clearing only ever removes a stage mark, never a real record.
    void twBootStage(uint32_t stage)
    {
#ifdef TWISTED_BOOT_TRACE
        if (!traceHeld && !bootFinished)
            snvsBootStage(stage);
#else
        (void)stage;
#endif
    }
    void twBootDone()
    {
#ifdef TWISTED_BOOT_TRACE
        bootFinished = true;
        if ((SNVS->LPGPR[2] >> 8) == ((kSnvsMagic << 8) | static_cast<uint32_t>(kBootStage)))
            snvsClear();
#endif
    }
    // Called on every pass of the main loop. Start-up counts as finished once the main loop has been running for
    // kBootSettleMs, measured from its first pass, not from power-on.
    void twBootLoopTick(uint32_t nowMs)
    {
#ifdef TWISTED_BOOT_TRACE
        if (bootFinished)
            return;
        if (!loopSeen)
        {
            loopSeen = true;
            loopStartMs = nowMs;
            return;
        }
        if (nowMs - loopStartMs >= kBootSettleMs)
            twBootDone();
#else
        (void)nowMs;
#endif
    }
    // The caller of twCrashTakeReport says whether the report reached the card.
    void twCrashReportDelivered(int written)
    {
#ifdef TWISTED_BOOT_TRACE
        if (traceHeld && written)
        {
            snvsClear();
            traceHeld = false; // (start-up is long over by now; no stage mark is written after this)
            bootFinished = true;
        }
#else
        (void)written;
#endif
    }

    void twCrashCrumb(uint32_t id)
    {
        const uint32_t h = crumbHead;
        crumbs[h % kCrumbs] = id;
        crumbHead = h + 1;
    }

    // at start-up: keep a report from before the reset, if there is one
    void twCrashInit()
    {
        resetReason = SRC->SRSR;
        SRC->SRSR = resetReason; // (write 1 to clear)
        if (rec.magic == kMagic && rec.sum == checksum(rec))
        {
            pending = rec;
            havePending = true;
        }
        else if (snvsLoad(pending))
        {
            havePending = true; // the RAM copy was lost: the short one from the SNVS registers
        }
        rec.magic = 0;
        snvsClear();
        startBegin(havePending || (resetReason & ~1u) != 0u);
#ifdef TWISTED_BOOT_TRACE
        // IR-013: with the boot trace, a record of a real fault stays in the SNVS registers until its report has
        // been written to the card (twCrashReportDelivered). If this start fails too, the record is not lost, and
        // no stage mark is written over it. A stage mark from the last start is not held: it is reported once.
        traceHeld = false;
        loopSeen = false;
        bootFinished = false;
        if (havePending && pending.type != kBootStage)
        {
            snvsSave(pending);
            traceHeld = true;
        }
#endif
    }

    // the report as text (once), or 0
    int twCrashTakeReport(char* out, int len, const char* version)
    {
        if (out == nullptr || len < 64)
            return 0;
        if (!havePending)
        {
            // no record, but not a plain power-on: say what restarted it (bit 0 = power-on reset)
            const uint32_t why = resetReason;
            resetReason = 0;
            if (why == 0 || (why & ~1u) == 0)
                return 0;
            return snprintf(out, len, "---- Twisted Tracker %s: restarted without a record, reset reason %08lx\r\n",
                            version, (unsigned long)why);
        }
        havePending = false;
        const Record& r = pending;
        static const char* const kTypes[] = { "?", "hard fault", "memory fault", "bus fault", "usage fault",
                                              "freeze (main loop stuck 10 s)", "out of heap memory",
                                              "start-up did not finish (pc = last stage reached)",
                                              "heap damaged (size = the bad link; steps = what ran before)" };
        const char* type = r.type < sizeof(kTypes) / sizeof(kTypes[0]) ? kTypes[r.type] : "?";
        const uint32_t exc = r.xpsr & 0x1FFu;
        int n = snprintf(out, len,
                         "---- Twisted Tracker %s: %s after %lu s\r\n"
                         "pc %08lx lr %08lx xpsr %08lx (%s %lu) sp %08lx\r\n"
                         "cfsr %08lx hfsr %08lx mmfar %08lx bfar %08lx size %lu heap free %lu\r\n"
                         "steps:",
                         version, type, static_cast<unsigned long>(r.uptimeMs / 1000), (unsigned long)r.pc,
                         (unsigned long)r.lr, (unsigned long)r.xpsr, exc ? "in interrupt" : "in main loop",
                         (unsigned long)exc, (unsigned long)r.sp, (unsigned long)r.cfsr, (unsigned long)r.hfsr,
                         (unsigned long)r.mmfar, (unsigned long)r.bfar, (unsigned long)r.size,
                         (unsigned long)r.heapFree);
        const uint32_t count = r.crumbHead < kCrumbs ? r.crumbHead : kCrumbs;
        for (uint32_t i = 0; i < count && n > 0 && n < len - 12; i++)
        {
            const uint32_t idx = (r.crumbHead - count + i) % kCrumbs;
            n += snprintf(out + n, len - n, " %lx", (unsigned long)r.crumbs[idx]);
        }
        if (n > 0 && n < len - 3)
            n += snprintf(out + n, len - n, "\r\n");
        return n;
    }

#ifndef TWISTED_HOST_TEST
    // Twisted (CE-009): a fault inside a synth plugin ends only the plugin
    __attribute__((used)) uint32_t twPluginFault(uint32_t* frame)
    {
        const uint32_t cause = SCB->CFSR;
        if (!twpsyn::guardFault(frame, cause))
            return 0;
        SCB->CFSR = cause; // both are cleared by writing them back
        SCB->HFSR = SCB->HFSR;
        __DSB();
        return 1;
    }
// r0: the registers that were saved. Handled: back to where twPluginFault() points them
#define TW_FAULT(type)                                                                                                             \
    __asm volatile("tst lr, #4\n"                                                                                                  \
                   "ite eq\n"                                                                                                      \
                   "mrseq r0, msp\n"                                                                                               \
                   "mrsne r0, psp\n"                                                                                               \
                   "push {r0, lr}\n"                                                                                               \
                   "bl twPluginFault\n"                                                                                            \
                   "cmp r0, #0\n"                                                                                                  \
                   "pop {r0, lr}\n"                                                                                                \
                   "it ne\n"                                                                                                       \
                   "bxne lr\n"                                                                                                     \
                   "movs r1, #" #type "\n"                                                                                         \
                   "movs r2, #0\n"                                                                                                 \
                   "b twCrashCapture\n")
    __attribute__((naked)) void HardFault_Handler(void) { TW_FAULT(1); }
    __attribute__((naked)) void MemManage_Handler(void) { TW_FAULT(2); }
    __attribute__((naked)) void BusFault_Handler(void) { TW_FAULT(3); }
    __attribute__((naked)) void UsageFault_Handler(void) { TW_FAULT(4); }
#else
    // host test: what a restart would wipe, and whether the RAM copy of a record survives it
    void twCrashTestRestart(int keepRam)
    {
        capturing = false;
        havePending = false;
        crumbHead = 0;
        if (!keepRam)
            std::memset(&rec, 0xA5, sizeof(rec));
    }
#endif
}
