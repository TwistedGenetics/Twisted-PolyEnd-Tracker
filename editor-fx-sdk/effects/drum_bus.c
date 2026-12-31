// PTFX_NAME: Drum Bus
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-046 to 048): what a break gets before it goes on a record: more hit, glue, drive, weight and air. The two sides
// share one level detector, so the picture stays in place. Mix 0 or everything at zero is the original, bit for bit.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[8] = {
    PTFX_PARAM_FLOAT("Punch", -12.0f, 12.0f, 3.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("Glue",   0.0f, 100.0f, 30.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Drive",  0.0f, 24.0f, 6.0f, 1.0f, "dB"),
    PTFX_PARAM_FLOAT("Low",   -12.0f, 12.0f, 2.0f, 0.5f, "dB"),
    PTFX_PARAM_FLOAT("High",  -12.0f, 12.0f, 2.0f, 0.5f, "dB"),
    PTFX_PARAM_FLOAT("Out",   -24.0f, 12.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("Mix",    0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("LowCut", 0.0f, 80.0f, 0.0f, 5.0f, "Hz")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[8][3] = { { -12.0f, 12.0f, 3.0f }, { 0.0f, 100.0f, 30.0f }, { 0.0f, 24.0f, 6.0f }, { -12.0f, 12.0f, 2.0f }, { -12.0f, 12.0f, 2.0f }, { -24.0f, 12.0f, 0.0f }, { 0.0f, 100.0f, 100.0f }, { 0.0f, 80.0f, 0.0f } };

static const PtfxHostApi* s_host;
static float s_par[8], s_fast, s_slow, s_squeeze, s_low[2], s_high[2];
static TwSvf s_cut[2];

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    for (int i = 0; i < 8; i++) s_par[i] = kRange[i][2];
    s_fast = s_slow = s_squeeze = 0.0f;
    for (int c = 0; c < 2; c++) s_low[c] = s_high[c] = s_cut[c].a = s_cut[c].b = 0.0f;
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 8) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

static float follow(float seconds) { return 1.0f - s_host->expf(-1.0f / (seconds * (float)s_host->sample_rate)); }
static float gain_of(float db) { return s_host->powf(10.0f, db * 0.05f); }

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1;
    int neutral = s_par[6] == 0.0f;
    if (!neutral) {
        neutral = 1;
        for (int i = 0; i < 6; i++) if (s_par[i] != 0.0f) neutral = 0;
        if (s_par[7] != 0.0f) neutral = 0;
    }
    if (neutral) {
        for (int c = 0; c < n; c++) for (uint32_t i = 0; i < samples; i++) out[c][i] = in[c][i];
        return (int32_t)samples;
    }
    const float up = follow(0.001f), down = follow(0.06f), slow_up = follow(0.02f), slow_down = follow(0.12f), glue_up = follow(0.001f), glue_down = follow(0.08f);
    const float low = gain_of(s_par[3]) - 1.0f, high = gain_of(s_par[4]) - 1.0f, drive = gain_of(s_par[2]) - 1.0f, last = gain_of(s_par[5]);
    const float bend = s_par[2] > 0.0f ? 1.0f / s_host->tanhf(drive) : 0.0f; // the loudest peak keeps its level
    const float low_to = follow(1.0f / (6.28318531f * 90.0f)), high_to = follow(1.0f / (6.28318531f * 6000.0f));
    const float mix = s_par[6] * 0.01f, glue = s_par[1] * 0.0075f; // at 100 %: 4 to 1
    const float cut = s_host->tanf(3.14159265f * tw_limit(s_par[7], 5.0f, 80.0f) / (float)s_host->sample_rate);
    for (uint32_t i = 0; i < samples; i++) {
        float x[2] = { 0.0f, 0.0f }, dry[2], loud = 0.0f;
        for (int c = 0; c < n; c++) {
            dry[c] = x[c] = (float)in[c][i] * (1.0f / 32768.0f);
            if (s_par[7] > 0.0f) { // 12 dB an octave high-pass out of the same filter
                TwSvf* f = &s_cut[c];
                const float a1 = 1.0f / (1.0f + cut * (cut + 1.414f)), v3 = x[c] - f->b, v1 = a1 * f->a + cut * a1 * v3, v2 = f->b + cut * v1;
                f->a = 2.0f * v1 - f->a; f->b = 2.0f * v2 - f->b;
                x[c] = x[c] - 1.414f * v1 - v2;
            }
            const float a = x[c] < 0.0f ? -x[c] : x[c];
            if (a > loud) loud = a;
        }
        s_fast += (loud > s_fast ? up : down) * (loud - s_fast);
        s_slow += (loud > s_slow ? slow_up : slow_down) * (loud - s_slow);
        const float hit = tw_limit((s_fast - s_slow) / (s_fast + 0.001f) * 1.4f, 0.0f, 1.0f);
        const float over = s_fast > 0.1f ? s_host->log10f(s_fast * 10.0f) : 0.0f; // above -20 dB, in 20 dB
        s_squeeze += (over > s_squeeze ? glue_up : glue_down) * (over - s_squeeze);
        const float gain = s_host->powf(10.0f, s_par[0] * 0.05f * hit - s_squeeze * glue + glue * 0.2f); // with some of the level given back
        for (int c = 0; c < n; c++) {
            float y = x[c] * gain;
            s_low[c] += low_to * (y - s_low[c]);
            s_high[c] += high_to * (y - s_high[c]);
            y += low * s_low[c] + high * (y - s_high[c]);
            if (s_par[2] > 0.0f) y = s_host->tanhf(y * drive) * bend;
            y = (dry[c] + (y - dry[c]) * mix) * last;
            out[c][i] = tw_out(y);
        }
    }
    return (int32_t)samples;
}
