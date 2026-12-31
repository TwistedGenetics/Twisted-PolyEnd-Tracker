// IR-013 / review 06: host tests of the crash recorder's SNVS handling and the boot trace.
// Builds platforms/imx/source/TwistedCrash.cpp itself against a stand-in register header
// (tools/perf/stubs). A "restart" keeps the SNVS registers and, optionally, the RAM record,
// as a warm reset does on the unit.
//
//   g++ -std=gnu++20 -DTWISTED_HOST_TEST -DTWISTED_BOOT_TRACE=1 -Itools/perf/stubs
//       platforms/imx/source/TwistedCrash.cpp tools/perf/test_crash_trace.cpp
// Built a second time without TWISTED_BOOT_TRACE: the trace must then do nothing.
#include "fsl_device_registers.h"

#define PLATFORM_IMX
#include "../../core/include/TwistedCrash.h"

#include <cstdio>
#include <cstring>
#include <string>

TwFakeSnvs twFakeSnvs;
TwFakeSrc twFakeSrc;
TwFakeScb twFakeScb;
std::jmp_buf twFakeResetJump;
int twFakeResets = 0;
volatile uint32_t msTicks = 0;
volatile uint32_t cyclesTicks = 0;

extern "C"
{
    void twCrashCapture(uint32_t* frame, uint32_t type, uint32_t size);
    void twCrashInit();
    int twCrashTakeReport(char* out, int len, const char* version);
    void twCrashReportDelivered(int written);
    void twBootStage(uint32_t stage);
    void twBootDone();
    void twBootLoopTick(uint32_t nowMs);
    void twCrashCrumb(uint32_t id);
    void twCrashTestRestart(int keepRam);
    void twCrashTick(uint32_t* frame);
}

bool twHeapCheck(uint32_t* freeBytes) // TWP-067: stand-in for the firmware's checked heap walk
{
    *freeBytes = 4321;
    return true;
}

static int checks = 0, failed = 0;
#define CHECK(c)                                                                                                   \
    do                                                                                                             \
    {                                                                                                              \
        checks++;                                                                                                  \
        if (!(c))                                                                                                  \
        {                                                                                                          \
            failed++;                                                                                              \
            printf("FAIL line %d: %s\n", __LINE__, #c);                                                            \
        }                                                                                                          \
    } while (0)

static const uint32_t kMagicHi = 0x5457u;
static bool snvsHolds() { return (twFakeSnvs.LPGPR[2] >> 16) == kMagicHi; }
static uint32_t snvsType() { return (twFakeSnvs.LPGPR[2] >> 8) & 0xFFu; }
[[maybe_unused]] static uint32_t snvsPc() { return twFakeSnvs.LPGPR[3]; }
enum { kHardFault = 1, kBootStage = 7 };

// A restart: registers kept; RAM record kept or lost; then the firmware's own start-up call
static void restart(bool keepRam, uint32_t resetReason = 0)
{
    twCrashTestRestart(keepRam ? 1 : 0);
    twFakeSrc.SRSR = resetReason;
    twCrashInit();
}
static std::string report()
{
    char text[600];
    const int n = twCrashTakeReport(text, sizeof(text), "vTEST");
    return n > 0 ? std::string(text, (size_t)n) : std::string();
}
// A real fault at pc: records and "resets" (longjmp back here)
static void fault(uint32_t pc, uint32_t cfsr)
{
    uint32_t frame[8] = { 0, 0, 0, 0, 0, 0x60001111u, pc, 0x01000003u };
    twFakeScb.CFSR = cfsr;
    if (setjmp(twFakeResetJump) == 0)
        twCrashCapture(frame, kHardFault, 0);
}
static void powerOn()
{
    memset(&twFakeSnvs, 0, sizeof(twFakeSnvs));
    restart(false, 1);
    (void)report();
}

int main()
{
#ifdef TWISTED_BOOT_TRACE
    // T1 a clean start: marks at each stage; cleared 5 s after the FIRST main-loop pass, whatever the uptime
    powerOn();
    CHECK(!snvsHolds());
    for (uint32_t s = 1; s <= 5; s++)
    {
        twBootStage(s);
        CHECK(snvsHolds() && snvsType() == kBootStage && snvsPc() == s);
    }
    twBootLoopTick(20000); // start-up took 20 s: the first pass is already past "5000 ms of uptime"
    CHECK(snvsHolds());    // (the old code cleared here)
    twBootLoopTick(24999);
    CHECK(snvsHolds());
    twBootLoopTick(25000);
    CHECK(!snvsHolds());
    twBootStage(9); // after start-up finished, nothing is written
    CHECK(!snvsHolds());

    // T2 the millisecond counter wrapping during the settle time
    powerOn();
    twBootStage(5);
    twBootLoopTick(0xFFFFF000u);
    twBootLoopTick(0xFFFFFFFFu);
    CHECK(snvsHolds());
    twBootLoopTick(0x00000387u); // 4999 ms later
    CHECK(snvsHolds());
    twBootLoopTick(0x00000388u); // 5000 ms later
    CHECK(!snvsHolds());

    // T3 start-up stops at stage 3 (hang, power kept): the next start reports stage 3, once
    powerOn();
    twBootStage(1);
    twBootStage(2);
    twBootStage(3);
    restart(false);
    {
        const std::string r = report();
        CHECK(r.find("start-up did not finish") != std::string::npos);
        CHECK(r.find("pc 00000003") != std::string::npos);
        twCrashReportDelivered(1);
    }
    CHECK(report().empty());
    twBootStage(1); // a stage report is not "held": this start is traced as usual
    CHECK(snvsHolds() && snvsType() == kBootStage && snvsPc() == 1);

    // T4 a real fault during start-up replaces the stage mark, in the registers and in the report
    powerOn();
    twBootStage(4);
    fault(0x600ABCDEu, 0x00008200u);
    CHECK(twFakeResets == 1);
    CHECK(snvsHolds() && snvsType() == kHardFault && snvsPc() == 0x600ABCDEu);
    restart(true);
    {
        const std::string r = report();
        CHECK(r.find("hard fault") != std::string::npos && r.find("pc 600abcde") != std::string::npos);
        CHECK(r.find("start-up did not finish") == std::string::npos);
    }

    // T5 the review's case: a real record is waiting, and the NEXT start fails before it reaches the card.
    //    The record must still be there on the start after that. Stage marks must not overwrite it.
    powerOn();
    twBootStage(5);
    twBootLoopTick(0);
    twBootLoopTick(6000);
    CHECK(!snvsHolds());
    fault(0x60012344u, 0x00000400u); // a fault in normal use
    restart(false);                  // start 2: the RAM copy is gone, the SNVS copy is taken
    CHECK(snvsHolds() && snvsType() == kHardFault && snvsPc() == 0x60012344u); // still in the registers
    twBootStage(1);
    twBootStage(2);
    CHECK(snvsType() == kHardFault && snvsPc() == 0x60012344u); // not overwritten by stage marks
    twBootLoopTick(0);
    twBootLoopTick(9000);
    CHECK(snvsHolds() && snvsType() == kHardFault); // "start-up finished" does not clear a real record
    twBootDone();
    CHECK(snvsHolds() && snvsType() == kHardFault);
    restart(false); // start 2 died before the report was written; start 3
    {
        const std::string r = report();
        CHECK(r.find("hard fault") != std::string::npos && r.find("pc 60012344") != std::string::npos);
        CHECK(snvsHolds()); // taken, not yet written
        twCrashReportDelivered(0); // no card
        CHECK(snvsHolds() && snvsType() == kHardFault);
        twCrashReportDelivered(1); // written
        CHECK(!snvsHolds());
    }
    restart(false);
    CHECK(report().empty());

    // T6 a second real fault while one is held: the newest is kept (one slot)
    powerOn();
    fault(0x60000AAAu, 0);
    restart(false);
    fault(0x60000BBBu, 0);
    restart(false);
    CHECK(report().find("pc 60000bbb") != std::string::npos);
    twCrashReportDelivered(1);

    // T7 with the full RAM record intact, the report has the complete fault (not the short SNVS form)
    powerOn();
    twFakeScb.BFAR = 0x80000010u;
    fault(0x60030300u, 0x00008200u);
    restart(true);
    {
        const std::string r = report();
        CHECK(r.find("pc 60030300") != std::string::npos && r.find("bfar 80000010") != std::string::npos);
        twCrashReportDelivered(1);
    }
    twFakeScb.BFAR = 0;
#else
    // Without TWISTED_BOOT_TRACE the trace does nothing, and the recorder behaves as in v1.20.1
    powerOn();
    twBootStage(3);
    twBootLoopTick(0);
    twBootLoopTick(99999);
    twBootDone();
    CHECK(!snvsHolds());
    fault(0x60012344u, 0x00000400u);
    CHECK(snvsHolds() && snvsType() == kHardFault);
    twBootDone();
    CHECK(snvsHolds()); // never clears a real record
    restart(false);
    CHECK(!snvsHolds()); // v1.20.1 behaviour: taken and cleared at start-up
    CHECK(report().find("pc 60012344") != std::string::npos);
    twCrashReportDelivered(1);
#endif
    // T8 (review 07): "written" means opened, every byte accepted, and the closed file longer by exactly that
    CHECK(twCrashWriteVerified(true, 180, 180, 0, 180));      // new file
    CHECK(twCrashWriteVerified(true, 180, 180, 4000, 4180));  // appended
    CHECK(!twCrashWriteVerified(false, -1, 180, 4000, 4000)); // could not open
    CHECK(!twCrashWriteVerified(true, 100, 180, 4000, 4100)); // short write (card full)
    CHECK(!twCrashWriteVerified(true, -1, 180, 4000, 4000));  // write error
    CHECK(!twCrashWriteVerified(true, 180, 180, 4000, 4000)); // accepted but not on the card after closing
    CHECK(!twCrashWriteVerified(true, 180, 180, 4000, 4100)); // file grew by the wrong amount
    CHECK(!twCrashWriteVerified(true, 0, 0, 4000, 4000));     // nothing to write
    // T9 (TG-179): starts that do not finish
    powerOn();
    twFakeSnvs.LPGPR[1] = 0x12345678u; // whatever is there at first power
    restart(false);
    CHECK(!twStartIsUnsafe() && twStartFailures() == 0);
    twStartWorked();
    for (int i = 0; i < 5; i++) // finished starts, a crash long after the start: never Safe Boot
    {
        fault(0x60012344u, 1);
        restart(false);
        CHECK(!twStartIsUnsafe() && twStartFailures() == 0);
        twStartWorked();
    }
    restart(false);
    fault(0x60012344u, 1); // while starting
    restart(false);
    CHECK(!twStartIsUnsafe() && twStartFailures() == 1);
    fault(0x60012344u, 1);
    restart(false);
    CHECK(twStartIsUnsafe()); // after two crashes, the third start is safe
    twStartWaits();
    restart(false); // switched off while it asks: it asks again
    CHECK(twStartIsUnsafe());
    twStartGoesOn();
    twStartWorked();
    restart(false);
    CHECK(!twStartIsUnsafe() && twStartFailures() == 0);
    (void)report();
    twCrashReportDelivered(1);
    twStartWaits(); // no card, switched off, many times: no failure
    for (int i = 0; i < 9; i++)
    {
        restart(false);
        CHECK(!twStartIsUnsafe());
        twStartWaits();
    }
    twStartGoesOn();
    restart(false);
    twStartGoesOn();
    restart(false);
    CHECK(!twStartIsUnsafe());
    twStartGoesOn();
    restart(false);
    CHECK(twStartIsUnsafe()); // three that hung and were switched off
    for (int i = 0; i < 300; i++)
        restart(false);
    CHECK(twStartIsUnsafe() && twStartFailures() == 10); // stays in its byte
    // a start that hangs where the file manager is busy: restarted after 60 s, not after 10
    uint32_t frame[8] = {};
    twCrashArm(0);
    twStartGoesOn();
    const int resets = twFakeResets;
    for (int t = 0; t < 59000; t += 100)
    {
        msTicks = msTicks + 100;
        if (setjmp(twFakeResetJump) == 0)
            twCrashTick(frame);
    }
    CHECK(twFakeResets == resets);
    for (int t = 0; t < 2000; t += 100)
    {
        msTicks = msTicks + 100;
        if (setjmp(twFakeResetJump) == 0)
            twCrashTick(frame);
    }
    CHECK(twFakeResets > resets);
    restart(false);
    twStartWorked(); // afterwards long loads are not watched, as before
    const int later = twFakeResets;
    for (int t = 0; t < 200000; t += 100)
    {
        msTicks = msTicks + 100;
        if (setjmp(twFakeResetJump) == 0)
            twCrashTick(frame);
    }
    CHECK(twFakeResets == later);
#ifdef TW_SELFTEST_BREAK
    CHECK(!"deliberate failure for the CI self-test");
#endif
    printf("crash recorder / boot trace: %d checks, %d failed\n", checks, failed);
    return failed ? 1 : 0;
}
