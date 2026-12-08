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

    // The JUNO chorus tick, old and new, side by side: the old loop kept the phase in a
    // double (add, compare, subtract one, convert); the new one adds a 64-bit integer
    // that wraps by itself. Start times are arbitrary (on the Tracker they come from the
    // microsecond clock), from the first second to several days of running, and every
    // tick is checked across its wrap. Rates and tick length are the engine's own.
    const float kSr = 44100.0f;
    const float rates[3] = {0.513f, 0.863f, 9.75f};
    long long ticks = 0, values = 0, differ = 0, wraps = 0;
    long long differRandom = 0, valuesRandom = 0, differAligned = 0, valuesAligned = 0;
    double worst = 0.0;
    for (int r = 0; r < 3; r++)
    {
        for (int i = 0; i < 1500000; i++)
        {
            // seconds since start: uniform in magnitude from 1e-3 to 5e5 (about 6 days)
            const double mag = (double)(next() >> 11) / 9007199254740992.0;
            double t0 = 1e-3 * __builtin_pow(5e8, mag);
            const bool aligned = (i & 7) == 0;
            if (aligned) // worst case: start a whole number of steps before a wrap, so the
            {            // phase after the wrap lands on exact multiples of the step
                const double cycles = __builtin_floor(t0 * rates[r]) + 1.0;
                t0 = (cycles - (double)(next() & 31u) * (rates[r] / kSr)) / rates[r];
            }
            double cph = __builtin_fmod(t0 * rates[r], 1.0);
            const double cstep = rates[r] / kSr;
            uint64_t phase = (uint64_t)(__builtin_fmod(t0 * rates[r], 1.0) * 18446744073709551616.0);
            const uint64_t step = (uint64_t)(cstep * 18446744073709551616.0);
            ticks++;
            for (int s = 0; s < 32; s++)
            {
                const float oldT = (float)cph;
                cph += cstep;
                if (cph >= 1.0)
                {
                    cph -= 1.0;
                    wraps++;
                }
                const float newT = polysynth::twisted::dsp::phaseToFloat(phase);
                phase += step;
                values++;
                (aligned ? valuesAligned : valuesRandom)++;
                if (oldT != newT)
                {
                    differ++;
                    (aligned ? differAligned : differRandom)++;
                    const double d = __builtin_fabs((double)oldT - (double)newT);
                    if (d > worst)
                        worst = d;
                }
            }
        }
    }
    printf("JUNO chorus tick: %lld ticks, %lld phase values, %lld wraps inside a tick\n", ticks, values, wraps);
    printf("  arbitrary start times:        %lld of %lld phase values differ\n", differRandom, valuesRandom);
    printf("  starts aligned to the step:   %lld of %lld differ (rounding ties after a wrap)\n", differAligned, valuesAligned);
    printf("  largest phase difference: %.3e of a cycle (one unit in the last place of a float)\n", worst);
    // SUB fold: the candidate skips fmod() when |d| < 4T. The renders never drive the
    // fold past 4T (checked with a mutant), so both forms of the expression are compared
    // here directly, for every magnitude, both signs, the edges and the special values.
    {
        constexpr float T = 0.61f;
        auto oldFold = [](float d) {
            float u = __builtin_fmodf(d, 4.0f * T);
            if (u < 0.0f)
                u += 4.0f * T;
            return u;
        };
        auto newFold = [](float d) {
            float u = (d > -4.0f * T && d < 4.0f * T) ? d : __builtin_fmodf(d, 4.0f * T);
            if (u < 0.0f)
                u += 4.0f * T;
            return u;
        };
        long long foldN = 0, foldBad = 0;
        auto same = [&](float d) {
            const float a = oldFold(d), b = newFold(d);
            foldN++;
            if (__builtin_memcmp(&a, &b, sizeof(a)) != 0 && !(a != a && b != b))
                foldBad++;
        };
        for (int i = 0; i < 30000000; i++)
        {
            const uint64_t r = next();
            const float unit = (float)(r >> 40) / 16777216.0f;          // 0 .. 1
            const float mag = __builtin_powf(2.0f, (float)((r >> 8) & 63u) - 40.0f); // 2^-40 .. 2^23
            same((r & 1u) ? unit * mag : -unit * mag);
            same(((r & 2u) ? 1.0f : -1.0f) * unit * 6.0f);              // dense around +-4T
        }
        const float edge = 4.0f * T;
        for (float d : {0.0f, -0.0f, edge, -edge, __builtin_nextafterf(edge, 0.0f), __builtin_nextafterf(edge, 9.0f),
                        -__builtin_nextafterf(edge, 0.0f), -__builtin_nextafterf(edge, 9.0f),
                        __builtin_inff(), -__builtin_inff(), __builtin_nanf("")})
            same(d);
        printf("SUB fold expression: %lld values, %lld differ\n", foldN, foldBad);
        if (foldBad != 0)
            bad++;
    }

    // Arbitrary start times must match exactly. The aligned worst case may differ by one
    // unit in the last place at exact ties; the bound keeps that honest.
    return (bad != 0 || differRandom != 0 || worst > 1e-9) ? 1 : 0;
}
