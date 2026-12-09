// Twisted (review of Build E): DoublePhase (TwistedPresetVoice.h) against the double loop it replaces in
// the JUNO chorus, step for step: the double value itself and the float read from it must be identical.
// Starts: arbitrary times, times aligned so that the phase lands on whole steps after a wrap (where the
// older 64-bit phase rounded a tie differently), zero, and the smallest and largest phases.
#include "TwistedPresetVoice.h"
#include <cstdio>
#include <cstring>
using polysynth::twisted::dsp::DoublePhase;

static uint64_t st = 0x9E3779B97F4A7C15ull;
static uint64_t next() { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }

int main()
{
    const float kSr = 44100.0f;
    const float rates[] = { 0.513f, 0.863f, 9.75f, 0.1f, 20.0f };
    long long values = 0, bad = 0, badT = 0, wraps = 0, starts = 0;
    auto run = [&](double t0, float rate, int steps) {
        double cph = __builtin_fmod(t0 * rate, 1.0);
        const double cstep = rate / kSr;
        DoublePhase p;
        p.start(cph, cstep);
        starts++;
        for (int s = 0; s < steps; s++)
        {
            const float want = static_cast<float>(cph), got = p.read();
            const double back = static_cast<double>(p.hi) / 18446744073709551616.0 + static_cast<double>(p.lo) / 79228162514264337593543950336.0;
            values++;
            if (back != cph && bad++ < 5)
                printf("VALUE  rate %g start %a step %d: double %a, fixed %a\n", rate, t0, s, cph, back);
            if (std::memcmp(&want, &got, 4) != 0 && badT++ < 5)
                printf("FLOAT  rate %g start %a step %d: %a, got %a\n", rate, t0, s, (double)want, (double)got);
            cph += cstep;
            if (cph >= 1.0)
            {
                cph -= 1.0;
                wraps++;
            }
            p.advance();
        }
    };
    for (float r : rates)
    {
        const double step = r / kSr;
        run(0.0, r, 200000);
        for (int i = 0; i < 300000; i++)
        {
            const double mag = (double)(next() >> 11) / 9007199254740992.0;
            double t0 = 1e-3 * __builtin_pow(5e8, mag);
            if ((i & 3) == 0) // aligned: a whole number of steps before a wrap
            {
                const double cycles = __builtin_floor(t0 * r) + 1.0;
                t0 = (cycles - (double)(next() & 63u) * step) / r;
            }
            run(t0, r, (i & 63) == 0 ? 20000 : 128);
        }
        // phases just below 1 and just above 0
        for (int i = 1; i < 2000; i++)
        {
            run((1.0 - i * 1e-16) / r, r, 300);
            run((i * step) / r, r, 300);
        }
    }
#ifdef TW_SELFTEST_BREAK
    bad++;
#endif
    printf("DoublePhase: %lld starts, %lld steps, %lld wraps; %lld values differ, %lld float reads differ\n", starts, values, wraps, bad, badT);
    return (bad || badT) ? 1 : 0;
}
