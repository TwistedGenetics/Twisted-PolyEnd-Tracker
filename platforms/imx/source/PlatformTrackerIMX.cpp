#include "Cpu.h"
#include "DevConsole.h"
#include "ExternalSdram.h"
#include "MIMXRT1051.h"
#include "TimeControl.h"
#include "board.h"
#include "clock_config.h"
#include "fsl_debug_console.h"
#include "log.h"
#include "peripherals.h"
#include "pin_mux.h"

#include "PlatformImpl.h"
#include "Tracker.h"

#include "config.h"
#include <stdio.h>

#define BLINK_LED_ENABLED

void initHardware(PlatformImpl* platform,
                  void (*outputFunct)(void*, void*),
                  void (*inputFunct)(void*),
                  void (*startDisplayFunc)(Platform*));
void updateHardware(void* unusedParam);

Tracker* trackerInstance;
PlatformImpl platform;

void _debuglog(const char* msg)
{
    DevConsole_Printf("%s\n", msg);
}

void _debuglogf(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    DevConsole_Vprintf(format, args);
    va_end(args);
}

void assert_func_play(const char*, int)
{
    asm("bkpt #0");
    while (1)
    {
    }
}

void __assert_func(const char* file, int line, const char*, const char*)
{
    assert_func_play(file, line);
    while (1)
    {
    }
}

int16_t leftBuffer[128];
int16_t rightBuffer[128];

extern "C" void updateUsbOutputBuffers(void* left, void* right, int count);
extern "C" void updateUsbInputBuffers(void* data, int count);

extern void* _malloc_r(struct _reent* r, size_t sz);
#include "TwistedHeap.h"

extern "C"
{
    void twCrashOutOfMemory(size_t size, void* caller);
    void twCrashInit();
    int twStartFailures();
    void twDisplayDirect();
    void twBootStage(uint32_t stage); // IR-013 boot trace; does nothing unless TWISTED_BOOT_TRACE
    void twBootLoopTick(uint32_t nowMs);
    void twCrashHeartbeat();
}

bool enableMallocCheck = false;

// Twisted (TWP-067): the allocator's lock. The C library calls these around every malloc,
// free, realloc and mallinfo; its own versions do nothing, which leaves the heap with no
// protection if anything allocates from an interrupt while the main loop is inside the
// allocator. Interrupts are held off for the allocator's own list work only (it never
// waits on anything), and the state on entry is put back, so this nests and is safe to
// call with interrupts already off.
TwHeapStats twHeapStats;
static uint32_t twMallocDepth;
static uint32_t twMallocPrimask;
static uint32_t twMallocStart;

extern "C"
{
    void __malloc_lock(struct _reent*)
    {
        const uint32_t primask = __get_PRIMASK();
        __disable_irq();
        if (twMallocDepth++ == 0)
        {
            twMallocPrimask = primask;
            twMallocStart = DWT->CYCCNT;
            const uint32_t ipsr = __get_IPSR() & 0x1FFu;
            if (ipsr != 0u)
            {
                if (twHeapStats.handlerCalls == 0u)
                    twHeapStats.firstHandlerIpsr = ipsr;
                twHeapStats.handlerCalls = twHeapStats.handlerCalls + 1u;
            }
        }
    }

    void __malloc_unlock(struct _reent*)
    {
        if (twMallocDepth != 0 && --twMallocDepth == 0)
        {
            const uint32_t held = DWT->CYCCNT - twMallocStart;
            if (held > twHeapStats.lockMaxCycles)
                twHeapStats.lockMaxCycles = held;
            if (twMallocPrimask == 0u)
                __enable_irq();
        }
    }

    // the C library's free list (newlib-nano) and the linker's heap bounds
    extern uint32_t* __malloc_free_list;
    extern uint8_t _pvHeapStart, _pvHeapLimit;
}

bool twHeapCheck(uint32_t* freeBytes)
{
    uint32_t total = 0, chunks = 0, bad = 0;
    __malloc_lock(nullptr);
    const bool ok = twHeapWalk(
      static_cast<uint32_t>(reinterpret_cast<uintptr_t>(__malloc_free_list)),
      static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&_pvHeapStart)),
      static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&_pvHeapLimit)),
      [](uint32_t a) { return *reinterpret_cast<const uint32_t*>(static_cast<uintptr_t>(a)); }, &total,
      &chunks, &bad);
    __malloc_unlock(nullptr);
    if (!ok)
    {
        twHeapStats.badAddr = bad;
        twHeapStats.damaged = 1u;
        return false;
    }
    twHeapStats.freeChunks = chunks;
    *freeBytes = total;
    return true;
}

void* malloc(size_t size)
{
    auto ptr = _malloc_r(0, size);
    if (ptr == nullptr && enableMallocCheck) [[unlikely]]
    {
        // Twisted: record it (TwistedCrash.cpp) and restart, instead of stopping dead
        twCrashOutOfMemory(size, __builtin_return_address(0));
    }
    return ptr;
}

void updateBuffers(void* bufLeft, void* bufRight)
{
    UsbAudio* usbAudio = platform.getUsbAudio();

    if (trackerInstance != nullptr)
    {
        usbAudio->beginFillData();
        trackerInstance->updateAudioBuffers(bufLeft, bufRight, kAudioBlockSamples);
        usbAudio->finishFillData();
        // updateUsbOutputBuffers(bufLeft, bufRight, kAudioBlockSamples);
    }
}

void updateInputBuffers(void* data)
{
    if (trackerInstance != nullptr)
    {
        static uint32_t usb_rx_buffer[kAudioBlockSamples]{};
        updateUsbInputBuffers(usb_rx_buffer, kAudioBlockSamples);
        trackerInstance->updateInputAudioBuffers(data, usb_rx_buffer, kAudioBlockSamples);
    }
}

TimeControl timeControl;
Cpu mainCpu;

// dummy bytes at end of the file (see linker script)
// workaround for a bug in the bootloader that is not
// erasing last sector if it contains less than 256 bytes
const uint32_t end_dummy[4096] __attribute__((section(".end")))
__attribute__((used)) = { 0xdeadbeef };

int main(void)
{
    twCrashInit(); // a report from before a restart (TwistedCrash.cpp)
    twBootStage(1); // IR-013: main() reached
    if (twStartFailures() > 0)
    {
        twDisplayDirect(); // the last start failed: this one does without what can be done without
    }

    /* Init board hardware. */
    BOARD_ConfigMPU();
    BOARD_InitBootPins();
    BOARD_InitBootClocks();
    BOARD_InitBootPeripherals();
    twBootStage(2); // board set up: clocks, pins, SDRAM controller

    mainCpu.setFrequency(CPU_FREQ);

    Usb* usb = platform.getUsb();

    usb->init();

    DbgConsole_Init(kSerialManager_UsbVirtualControllerEhci0, 0, kSerialPort_Virtual, 0);

    LOG("Started successfully.\n");

    timeControl.init();
#ifdef BLINK_LED_ENABLED
    int output = 0;
    constexpr uint32_t kLedTestBlinkTimeMs = 1000;
    uint32_t timeCounterMs = timeControl.millis();
#endif

    trackerInstance = Tracker::getInstance();

    initHardware(
      &platform, updateBuffers, updateInputBuffers, trackerInstance->getStartDisplayFunc());

    twBootStage(3); // hardware and display started
    platform.init();
    twBootStage(4); // platform ready
    trackerInstance->init(&platform);
    twBootStage(5); // application ready
    enableMallocCheck = true;
    DevConsole_Init(&platform);

    while (1)
    {
        twCrashHeartbeat();
        twBootLoopTick(timeControl.millis()); // IR-013: start-up finished after 5 s of main loop
        usb->update();
        DevConsole_Update();
#ifdef BLINK_LED_ENABLED
        if (timeControl.millis() > timeCounterMs + kLedTestBlinkTimeMs)
        {
            timeCounterMs = timeControl.millis();
            GPIO_PinWrite(
              BOARD_INITPINS_BLINK_LED_PERIPHERAL, BOARD_INITPINS_BLINK_LED_CHANNEL, output);
            output = !output;
        }

        updateHardware(&trackerInstance);

        platform.update();
        trackerInstance->update();
#endif
    }
    return 0;
}
