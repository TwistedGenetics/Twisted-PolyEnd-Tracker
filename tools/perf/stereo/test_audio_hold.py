#!/usr/bin/env python3
"""D6: AudioHold of both platforms on a computer. A handler that uses the pair or a hold itself is let in at every step."""
import os, subprocess, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
TEST = r'''
#include <cstdint>
#include <cstdio>
static int step = 0, at = -1; static bool on = true, inside = false; static int bad = 0, seen = 0;
void handler();
static void tick() { if (step++ == at && !inside) { inside = true; handler(); inside = false; } }
enum class IRQn_Type { DMA0_DMA16_IRQn, DMA1_DMA17_IRQn };
static void NVIC_EnableIRQ(IRQn_Type) { tick(); on = true; tick(); }
static void NVIC_DisableIRQ(IRQn_Type) { tick(); on = false; tick(); }
static uint32_t NVIC_GetEnableIRQ(IRQn_Type) { return on; }
#define __DSB() tick()
#define __ISB() tick()
#define AUDIO_CORE_RAM
#include "interruptsControl.h"
#include "PLATFORM.cpp"
static int kind;
// any interrupt; the audio interrupt itself only comes while it is on
void handler()
{
    if (kind < 2 && !on) return;
    const bool was = on; seen++;
    if (kind & 1) { AudioHold h; DISABLE_AUDIO_INTERRUPTS(); ENABLE_AUDIO_INTERRUPTS(); }
    else { DISABLE_AUDIO_INTERRUPTS(); ENABLE_AUDIO_INTERRUPTS(); }
    (void)was;
}
int main()
{
    for (kind = 0; kind < 2; kind++)
        for (at = -1; at < 40; at++)
        {
            step = 0; on = true;
            {
                AudioHold a;
                if (on) bad++;
                DISABLE_AUDIO_INTERRUPTS(); ENABLE_AUDIO_INTERRUPTS();
                if (on) bad++;
                { AudioHold b; DISABLE_AUDIO_INTERRUPTS(); ENABLE_AUDIO_INTERRUPTS(); }
                if (on) bad++;
            }
            if (!on || audioHolds) bad++;
            DISABLE_AUDIO_INTERRUPTS();
            if (on) bad++;
            ENABLE_AUDIO_INTERRUPTS();
            if (!on) bad++;
        }
    printf("audio hold: %d handler calls, %d failed\n", seen, bad);
    return bad || !seen;
}
'''
for platform in ("imx", "mk66"):
    with tempfile.TemporaryDirectory() as d:
        for h in ("MIMXRT1051.h", "MK66F18.h", "core_cm4.h", "config.h"):
            open(f"{d}/{h}", "w").write("\n")
        src = open(f"{ROOT}/platforms/{platform}/source/interruptsControl.cpp").read()
        open(d + "/PLATFORM.cpp", "w").write(src)
        open(d + "/t.cpp", "w").write(TEST)
        subprocess.check_call(["g++", "-std=gnu++20", "-I" + d, "-I" + ROOT + "/core/source", d + "/t.cpp", "-o", d + "/t"])
        print(platform, end=": ", flush=True)
        subprocess.check_call([d + "/t"])
