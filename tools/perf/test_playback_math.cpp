// Host test (perf P3): the integer glide conversion equals the double-precision
// expressions it replaces, for every possible input.
#include <cstdint>
#include <cstdio>

static constexpr uint32_t glideMsToSamples(uint16_t milliseconds) // as in play_memory.h
{
    return (static_cast<uint32_t>(milliseconds) * 441u) / 10u;
}

int main()
{
    int bad = 0;
    for (uint32_t v = 0; v <= 65535u; v++)
    {
        const uint16_t value = (uint16_t)v;
        volatile double k = 44.1; // stops the compiler folding the old expression
        const uint32_t oldSetGlide = (uint32_t)(value * k);            // setGlide()
        const uint32_t oldCalc = (uint32_t)((float)value * k);         // calculateGlidePitch()
        const uint32_t now = glideMsToSamples(value);
        if (oldSetGlide != now || oldCalc != now)
            bad++;
    }
    printf("glideMsToSamples: 65536 inputs, %d differ from the double-precision form\n", bad);
    return bad != 0;
}
