#pragma once
// Twisted (CE-009): the steps that the watchdog RTWDOG (WDOG3) wants, for any object with its four registers: the real one, and
// the model in tools/psyn/test_watchdog.cpp. Once it is open, all of them must be written within 128 bus clocks.
#include <cstdint>

namespace watchdog
{
constexpr uint32_t kOn = 1u << 7, kUpdate = 1u << 5, kLowPowerClock = 1u << 8, kTaken = 1u << 10, kOpen = 1u << 11, kWide = 1u << 13;
constexpr uint32_t kKey = 0xD928C520u, kFeed = 0xB480A602u, kCount = 0xFFFFu; // 2 s of 32 kHz

// Interrupts must be off. false: it did not take the setting
template<class Registers> bool set(Registers& r, bool on)
{
    const auto wait = [&r](uint32_t flag)
    {
        for (int i = 0; i < 100000; i++) // some clocks of 32 kHz at the most
            if ((r.CS & flag) != 0)
                return true;
        return false;
    };
    if ((r.CS & kUpdate) == 0)
        return ((r.CS & kOn) != 0) == on; // shut for good: nobody in this firmware does that
    if ((r.CS & kWide) != 0)
        r.CNT = kKey;
    else
    {
        r.CNT = kKey & 0xFFFFu;
        r.CNT = kKey >> 16;
    }
    if (!wait(kOpen))
        return false;
    r.TOVAL = kCount;
    r.WIN = 0;
    r.CS = kWide | kUpdate | kLowPowerClock | (on ? kOn : 0u);
    return wait(kTaken) && ((r.CS & kOn) != 0) == on;
}
template<class Registers> void feed(Registers& r) { r.CNT = kFeed; }
} // namespace watchdog
