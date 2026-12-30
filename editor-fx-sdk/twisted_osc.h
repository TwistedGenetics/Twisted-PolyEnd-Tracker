// Twisted: what the generators share: phases that come out exactly after a number of samples, a sawtooth and a pulse without
// aliasing, notes, and a filter that can be moved while it sounds.
#ifndef TWISTED_OSC_H_
#define TWISTED_OSC_H_

#include "tracker_plugin.h"

// cycles / length as a phase step of 2^32: after "length" samples the phase is back where it was. length below 2^30
static uint32_t tw_step(uint32_t cycles, uint32_t length) {
    uint32_t rest = cycles % length, step = 0;
    for (int i = 0; i < 32; i++) {
        rest <<= 1; step <<= 1;
        if (rest >= length) { rest -= length; step |= 1u; }
    }
    return step;
}

static inline float tw_unit(uint32_t phase) { return (float)(phase >> 8) * (1.0f / 16777216.0f); }

static inline float tw_blep(float t, float dt) { // rounds off a step of 2 at t = 0
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

static inline float tw_saw(uint32_t phase, uint32_t step) {
    float t = tw_unit(phase), dt = tw_unit(step) + 1e-9f;
    return 2.0f * t - 1.0f - tw_blep(t, dt);
}

static inline float tw_square(uint32_t phase, uint32_t step) {
    return 0.5f * (tw_saw(phase, step) - tw_saw(phase + 0x80000000u, step)) * 2.0f;
}

static inline float tw_hz(const PtfxHostApi* h, float note) { return 440.0f * h->powf(2.0f, (note - 69.0f) * (1.0f / 12.0f)); }

typedef struct { float a, b; } TwSvf; // state variable filter, 12 dB an octave

// g = tan(pi hz / rate), k = 1 / resonance (2: none, 0.1: a lot)
static inline float tw_svf_low(TwSvf* f, float x, float g, float k) {
    float a1 = 1.0f / (1.0f + g * (g + k)), v3 = x - f->b, v1 = a1 * f->a + g * a1 * v3, v2 = f->b + g * v1;
    f->a = 2.0f * v1 - f->a;
    f->b = 2.0f * v2 - f->b;
    return v2;
}

static inline float tw_limit(float x, float low, float high) { return x < low ? low : (x > high ? high : x); }

static inline int16_t tw_out(float x) { return (int16_t)(tw_limit(x, -1.0f, 1.0f) * 32767.0f + (x >= 0.0f ? 0.5f : -0.5f)); }

#endif
