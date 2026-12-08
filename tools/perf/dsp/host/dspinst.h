// Host stand-in for libs/Audio/utility/dspinst.h (sample-player render harness only).
// The firmware's header implements its helpers with ARM instructions (KINETISK) and also carries the
// library authors' own C versions of the same operations (KINETISL). On the host the C versions are
// selected. One helper the sample player uses, SHADD16, has no C version there; it is given below.
// It is force-included first in every file of the harness build (-include dspinst.h), so that the real
// header is always read with the C versions selected, whichever file includes it first.
#pragma once
#define KINETISL 1
#define signed_halving_add_16_and_16 twArmOnlySignedHalvingAdd16
#include_next "dspinst.h"
#undef signed_halving_add_16_and_16
#undef KINETISL
#include <stdint.h>
// SHADD16: for each 16-bit half, (a + b) >> 1 with the sum taken in full precision
static inline int32_t signed_halving_add_16_and_16(int32_t a, int32_t b)
{
    const int32_t lo = ((int32_t)(int16_t)(a & 0xFFFF) + (int32_t)(int16_t)(b & 0xFFFF)) >> 1;
    const int32_t hi = ((int32_t)(int16_t)((uint32_t)a >> 16) + (int32_t)(int16_t)((uint32_t)b >> 16)) >> 1;
    return (int32_t)(((uint32_t)hi << 16) | ((uint32_t)lo & 0xFFFFu));
}
