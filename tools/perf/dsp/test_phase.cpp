// Host test: polysynth::twisted::dsp::phaseToFloat(x) must equal the correctly rounded float of
// x / 2^64 for every x (reference: 80-bit long double, which holds x exactly on x86).
#include "TwistedPresetVoice.h"
#include <cstdio>
#include <cstdlib>

int main()
{
    if (sizeof(long double) < 10)
    {
        printf("skipped: no 80-bit long double on this machine\n");
        return 0;
    }
    uint64_t state = 0x9E3779B97F4A7C15ull;
    auto next = [&state]() {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    };
    long long bad = 0, n = 0;
    auto check = [&](uint64_t x) {
        const float ref = (float)((long double)x / 18446744073709551616.0L);
        const float got = polysynth::twisted::dsp::phaseToFloat(x);
        n++;
        if (ref != got && bad++ < 5)
            printf("MISMATCH x=%016llx ref=%a got=%a\n", (unsigned long long)x, (double)ref, (double)got);
    };
    for (int i = 0; i < 20000000; i++)
    {
        const uint64_t r = next();
        check(r);
        check(r >> (next() & 63u)); // small phases, every magnitude
    }
    // rounding boundaries: exact ties and their neighbours at every shift
    for (int sh = 0; sh < 64; sh++)
        for (uint64_t m = 0x800000u; m < 0x800000u + 4096u; m++)
            for (int d = -2; d <= 2; d++)
            {
                const uint64_t tie = ((m << 1 | 1u) << 39) + (uint64_t)d; // 25 significant bits
                check(tie >> sh);
            }
    check(0);
    check(1);
    check(~0ull);
    printf("phaseToFloat: %lld values checked, %lld mismatches\n", n, bad);
    return bad != 0;
}
