// PTFX_NAME: Multiband Drive
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-049): three bands, each driven by itself: grit on the mids of a Reese while the sub stays clean. The bands add up
// to the original level at every frequency when nothing is driven.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[8] = {
    PTFX_PARAM_INT  ("Low",    0.0f, 36.0f, 0.0f, 1.0f, "dB"),
    PTFX_PARAM_INT  ("Mid",    0.0f, 36.0f, 12.0f, 1.0f, "dB"),
    PTFX_PARAM_INT  ("High",   0.0f, 36.0f, 6.0f, 1.0f, "dB"),
    PTFX_PARAM_INT  ("LowHz",  40.0f, 500.0f, 120.0f, 10.0f, "Hz"),
    PTFX_PARAM_INT  ("HighHz", 800.0f, 8000.0f, 2500.0f, 100.0f, "Hz"),
    PTFX_PARAM_LIST ("Shape",  0, "Soft|Hard|Fold"),
    PTFX_PARAM_FLOAT("Out",   -24.0f, 12.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("Mix",    0.0f, 100.0f, 100.0f, 1.0f, "%")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[8][3] = { { 0.0f, 36.0f, 0.0f }, { 0.0f, 36.0f, 12.0f }, { 0.0f, 36.0f, 6.0f }, { 40.0f, 500.0f, 120.0f }, { 800.0f, 8000.0f, 2500.0f }, { 0.0f, 2.0f, 0.0f }, { -24.0f, 12.0f, 0.0f }, { 0.0f, 100.0f, 100.0f } };

static const PtfxHostApi* s_host;
static float s_par[8];
static TwSvf s_split[2][5];

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    for (int c = 0; c < 2; c++) for (int k = 0; k < 5; k++) s_split[c][k].a = s_split[c][k].b = 0.0f;
    for (int i = 0; i < 8; i++) s_par[i] = kRange[i][2];
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 8) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

typedef struct { float low, high, all; } Parts; // all: every frequency at its level, turned as low + high are

static Parts split(TwSvf* one, TwSvf* two, float x, float g) { // 24 dB an octave, Linkwitz-Riley
    const float r = 1.41421356f, a1 = 1.0f / (1.0f + g * (g + r));
    Parts p;
    float v3 = x - one->b, v1 = a1 * one->a + g * a1 * v3, v2 = one->b + g * v1;
    one->a = 2.0f * v1 - one->a; one->b = 2.0f * v2 - one->b;
    p.all = x - 2.0f * r * v1;
    const float low = v2;
    v3 = low - two->b; v1 = a1 * two->a + g * a1 * v3; v2 = two->b + g * v1;
    two->a = 2.0f * v1 - two->a; two->b = 2.0f * v2 - two->b;
    p.low = v2;
    p.high = p.all - p.low;
    return p;
}

static float bend(float x, float db, int shape) {
    if (db <= 0.0f) return x;
    const float up = s_host->powf(10.0f, db * 0.05f);
    if (shape == 0) return s_host->tanhf(x * (up - 1.0f)) / s_host->tanhf(up - 1.0f);
    if (shape == 1) return tw_limit(x * up, -1.0f, 1.0f) * (1.0f / (1.0f + db * 0.02f));
    return s_host->sinf(tw_limit(x * up, -40.0f, 40.0f) * 1.57079633f) * (1.0f / (1.0f + db * 0.02f));
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1, shape = (int)(s_par[5] + 0.5f);
    if (s_par[7] == 0.0f || (s_par[0] == 0.0f && s_par[1] == 0.0f && s_par[2] == 0.0f && s_par[6] == 0.0f)) {
        for (int c = 0; c < n; c++) for (uint32_t i = 0; i < samples; i++) out[c][i] = in[c][i];
        return (int32_t)samples;
    }
    const float rate = (float)s_host->sample_rate, mix = s_par[7] * 0.01f, last = s_host->powf(10.0f, s_par[6] * 0.05f);
    const float g1 = s_host->tanf(3.14159265f * s_par[3] / rate), g2 = s_host->tanf(3.14159265f * s_par[4] / rate);
    for (int c = 0; c < n; c++) {
        TwSvf* f = s_split[c];
        for (uint32_t i = 0; i < samples; i++) {
            const float x = (float)in[c][i] * (1.0f / 32767.0f);
            const Parts a = split(&f[0], &f[1], x, g1), b = split(&f[2], &f[3], a.high, g2);
            // The low band goes through the second split's turn as well, or it would not add up with the others
            const float r = 1.41421356f, a1 = 1.0f / (1.0f + g2 * (g2 + r)), v3 = a.low - f[4].b, v1 = a1 * f[4].a + g2 * a1 * v3, v2 = f[4].b + g2 * v1;
            f[4].a = 2.0f * v1 - f[4].a; f[4].b = 2.0f * v2 - f[4].b;
            const float low = a.low - 2.0f * r * v1, dry = low + b.low + b.high;
            const float wet = bend(low, s_par[0], shape) + bend(b.low, s_par[1], shape) + bend(b.high, s_par[2], shape);
            out[c][i] = tw_out((dry + (wet - dry) * mix) * last);
        }
    }
    return (int32_t)samples;
}
