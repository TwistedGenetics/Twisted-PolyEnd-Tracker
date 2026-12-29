// Twisted: what the vintage sampler effects share: the filter in front of the converter, and a converter that
// holds each value until the next one, as old samplers do. The hold is drawn at 44.1 kHz by area, so the steps sit
// where they belong between two output samples and the rate can be set freely.
#ifndef TWISTED_HOLD_H_
#define TWISTED_HOLD_H_

#include "tracker_plugin.h"

typedef struct { float b0, b1, b2, a1, a2, z1, z2; } TwBiquad;

static void tw_lowpass(TwBiquad* f, const PtfxHostApi* h, float hz, float q) {
    float w = 6.28318531f * hz / (float)h->sample_rate;
    float c = h->cosf(w), alpha = h->sinf(w) / (2.0f * q), a0 = 1.0f / (1.0f + alpha);
    f->b0 = (1.0f - c) * 0.5f * a0; f->b1 = (1.0f - c) * a0; f->b2 = f->b0;
    f->a1 = -2.0f * c * a0; f->a2 = (1.0f - alpha) * a0;
}

static inline float tw_biquad(TwBiquad* f, float x) {
    float y = f->b0 * x + f->z1;
    f->z1 = f->b1 * x - f->a1 * y + f->z2;
    f->z2 = f->b2 * x - f->a2 * y;
    return y;
}

typedef struct {
    float next;  // time to the next conversion, in output samples from the present one
    float held;  // the value on the converter
    float last;  // the input one sample ago
} TwHold;

// The converter: each effect writes its own. (Not passed in: a plugin has no fixed address, so it can't hold pointers
// to its own functions.)
static inline float quantise(float x);

// One output sample. period: output samples per conversion, 1 or more.
static inline float tw_hold(TwHold* s, float x, float period) {
    float out;
    if (s->next < 1.0f) {
        float at = s->next; // the conversion falls between the last input sample (0) and this one (1)
        float fresh = quantise(s->last + (x - s->last) * at);
        out = s->held * at + fresh * (1.0f - at);
        s->held = fresh;
        s->next += period;
    } else {
        out = s->held;
    }
    s->next -= 1.0f;
    s->last = x;
    return out;
}

static inline float tw_round(float x) { return (float)(int32_t)(x + (x >= 0.0f ? 0.5f : -0.5f)); }

static inline float tw_clip(float x, float top) { return x > top ? top : (x < -top ? -top : x); }

static inline int16_t tw_pcm(float x) { return (int16_t)tw_round(tw_clip(x, 1.0f) * 32767.0f); }

#endif
