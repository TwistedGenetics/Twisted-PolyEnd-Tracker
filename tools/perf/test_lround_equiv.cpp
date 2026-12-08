// Twisted P4 (TWP-060, review 07): numerical validation for the per-file -fno-math-errno experiment.
// With that option the compiler turns lroundf(x) into one FPU instruction (VCVTA: round to nearest, ties
// away from zero, saturating; NaN gives 0) instead of calling the C library.
// This test compares, for EVERY 32-bit float value, a model of that instruction with a transcription of
// the library routine (newlib sf_lround.c; long is 32 bits on the Tracker). The library's out-of-range
// path is "(long) x", which the same compiler implements with VCVT: saturating, NaN gives 0.
// Whether the transcription matches the library actually linked is checked by eye against the
// disassembly of lroundf that the build report prints (engine_function_sizes.txt).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

static int32_t satTrunc(float x) // ARM VCVT float -> signed 32-bit: toward zero, saturating, NaN -> 0
{
    if (x != x)
        return 0;
    if (x >= 2147483648.0f)
        return INT32_MAX;
    if (x <= -2147483648.0f)
        return INT32_MIN;
    return (int32_t)x;
}

static int32_t libraryLroundf(float x) // newlib sf_lround.c, with long = int32_t
{
    uint32_t w;
    memcpy(&w, &x, 4);
    const int32_t exponent = (int32_t)((w & 0x7f800000u) >> 23) - 127;
    const int32_t sign = (w & 0x80000000u) != 0 ? -1 : 1;
    uint32_t result;
    w &= 0x7fffffu;
    w |= 0x800000u;
    if (exponent < 31)
    {
        if (exponent < 0)
            return exponent < -1 ? 0 : sign;
        else if (exponent >= 23)
            result = w << (exponent - 23);
        else
        {
            w += 0x400000u >> exponent;
            result = w >> (23 - exponent);
        }
    }
    else
        return satTrunc(x);
    return (int32_t)((uint32_t)sign * result);
}

static int32_t vcvta(float x) // ARMv7E-M FPv5 VCVTA.S32.F32
{
    if (x != x)
        return 0;
    if (x >= 2147483648.0f)
        return INT32_MAX;
    if (x <= -2147483648.0f)
        return INT32_MIN;
    const double d = (double)x; // exact
    const double r = d < 0 ? -std::floor(-d + 0.5) : std::floor(d + 0.5);
    return (int32_t)r;
}

int main()
{
    uint64_t differ = 0;
    uint32_t firstBits = 0;
    for (uint64_t b = 0; b <= 0xFFFFFFFFull; b++)
    {
        const uint32_t bits = (uint32_t)b;
        float x;
        memcpy(&x, &bits, 4);
        if (libraryLroundf(x) != vcvta(x))
        {
            if (differ == 0)
                firstBits = bits;
            differ++;
        }
    }
#ifdef TW_SELFTEST_BREAK
    differ++;
#endif
    printf("lroundf: library routine against the single instruction, all 4294967296 float values: %llu differ",
           (unsigned long long)differ);
    if (differ)
        printf(" (first at bits %08x)", firstBits);
    printf("\n");
    return differ ? 1 : 0;
}
