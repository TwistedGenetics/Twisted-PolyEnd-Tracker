// Twisted P3 (review 09, item 4): investigation of the granular envelope index.
// The granular loops work out, for every sample, the position in a 1000-entry envelope table:
//     index = (v - lo) * 999 / (hi - lo)          (mapClamped<int>, v clamped to lo..hi)
// one integer division per sample. This test checks an exact division-free form for EVERY valid input:
//     per block:   M = floor(999 * 2^32 / d),  d = hi - lo
//     per sample:  q = (n * M) >> 32;  if ((q + 1) * d <= n * 999) q++;        n = v - lo, 0 <= n <= d
// It is an investigation only: the firmware is NOT changed. Whether this form is any faster than the
// Cortex-M7's hardware divide (which finishes early for small quotients) has to be measured on the unit.
#include <cstdint>
#include <cstdio>

int main()
{
    const uint32_t kMaxSpan = 2u * 44100u; // twice MAX_GRANULAR_LENGTH, to be safe
    uint64_t pairs = 0, differ = 0, corrections = 0;
    for (uint32_t d = 1; d <= kMaxSpan; d++)
    {
        const uint64_t M = (999ull << 32) / d;
        for (uint32_t n = 0; n <= d; n++)
        {
            const int32_t expect = (int32_t)n * 999 / (int32_t)d; // the firmware's expression
            uint32_t q = (uint32_t)(((uint64_t)n * M) >> 32);
            if ((uint64_t)(q + 1) * d <= (uint64_t)n * 999u)
            {
                q++;
                corrections++;
            }
            differ += (int32_t)q != expect;
            pairs++;
        }
    }
#ifdef TW_SELFTEST_BREAK
    differ++;
#endif
    printf("granular envelope index, exact reciprocal form against the division: %llu input pairs "
           "(every span 1..%u, every position): %llu differ; the correction step was needed %llu times\n",
           (unsigned long long)pairs, kMaxSpan, (unsigned long long)differ, (unsigned long long)corrections);
    return differ ? 1 : 0;
}
