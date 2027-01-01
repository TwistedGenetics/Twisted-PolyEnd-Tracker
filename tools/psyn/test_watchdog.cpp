// Twisted (CE-009): WatchdogSteps.h against a model of the i.MX RT1050's RTWDOG, as its reference manual describes it. What the
// model can't tell is whether the chip follows its manual: that is a step of the hardware test.
#include "../../platforms/imx/source/WatchdogSteps.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
struct Chip
{
    uint32_t cs = 0x2980, toval = 0x400, win = 0, count = 0; int open = 0, half = 0, settle = 0; bool restart = false, slow = false; long now = 0;
    void clock(int bus = 1) { now += bus; if (open > 0 && (open -= bus) <= 0) { open = 0; } if (settle > 0 && (settle -= bus) <= 0) { settle = 0; cs |= watchdog::kTaken; } }
    void ms(int n) { for (; n > 0; n--) if (cs & watchdog::kOn) { count += 33; if (count >= toval) restart = true; } }
    struct Cs { Chip& c; operator uint32_t() { c.clock(); return (c.cs & ~watchdog::kOpen) | (c.open > 0 ? watchdog::kOpen : 0); } void operator=(uint32_t v) { c.clock(); if (c.open <= 0) { c.restart = c.restart || (c.cs & watchdog::kOn); return; } c.cs = v & ~(watchdog::kTaken | watchdog::kOpen); c.open = 0; c.count = 0; c.settle = c.slow ? 60000 : 300; } } CS{ *this };
    struct Cnt { Chip& c; void operator=(uint32_t v) { c.clock(); const bool wide = c.cs & watchdog::kWide; if (wide ? v == watchdog::kKey : c.half == 1 && v == 0xD928) { if (c.cs & watchdog::kUpdate) c.open = 128; c.half = 0; } else if (!wide && v == 0xC520) c.half = 1; else if (wide && v == watchdog::kFeed) c.count = 0; else if (c.cs & watchdog::kOn) c.restart = true; /* a wrong word restarts at once */ } } CNT{ *this };
    struct Set { Chip& c; uint32_t Chip::*to; void operator=(uint32_t v) { c.clock(); if (c.open > 0) c.*to = v; else if (c.cs & watchdog::kOn) c.restart = true; } } TOVAL{ *this, &Chip::toval }, WIN{ *this, &Chip::win };
};
int main()
{
    for (int slow = 0; slow < 2; slow++) for (uint32_t start : { 0x2920u, 0x0920u }) // as SystemInit() leaves it; and with narrow words
    {
        Chip c; c.cs = start; c.slow = slow; CHECK(watchdog::set(c, true) && !c.restart && (c.cs & watchdog::kOn) && c.toval == watchdog::kCount);
        for (int i = 0; i < 600000; i++) { c.ms(1); watchdog::feed(c); } CHECK(!c.restart); // ten minutes of music
        for (int i = 0; i < 5; i++) { CHECK(watchdog::set(c, false) && !c.restart && !(c.cs & watchdog::kOn)); c.ms(60000); CHECK(!c.restart); CHECK(watchdog::set(c, true) && !c.restart); } // closed: it never comes, and it can be switched on again
        c.ms(1500); CHECK(!c.restart); c.ms(600); CHECK(c.restart); // the 1 ms interrupt has stopped: after about 2 s
    }
    { Chip c; c.cs = 0x2100 | watchdog::kWide; CHECK(!watchdog::set(c, true) && !c.restart && !(c.cs & watchdog::kOn)); } // shut for good: it says so
    { Chip c; c.cs = 0; struct Dead { uint32_t CS = watchdog::kUpdate | watchdog::kWide, CNT = 0, TOVAL = 0, WIN = 0; } d; CHECK(!watchdog::set(d, true)); } // never answers: no endless wait
    puts("watchdog: steps, ten minutes of music, switched off and on, a stopped interrupt: passed");
}
