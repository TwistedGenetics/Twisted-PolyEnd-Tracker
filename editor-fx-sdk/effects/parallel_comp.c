// PTFX_NAME: Parallel Compressor
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-048): a hard squeezed copy under the untouched sound: weight and room without losing the hits. Both sides share
// one gain, so the picture stands still.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[7] = {
    PTFX_PARAM_FLOAT("Squeeze", 0.0f, 48.0f, 24.0f, 1.0f, "dB"),
    PTFX_PARAM_FLOAT("Attack",  0.1f, 50.0f, 3.0f, 0.1f, "ms"),
    PTFX_PARAM_INT  ("Release", 10.0f, 1000.0f, 120.0f, 10.0f, "ms"),
    PTFX_PARAM_INT  ("LowCut",  0.0f, 300.0f, 0.0f, 10.0f, "Hz"),
    PTFX_PARAM_INT  ("Dry",     0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Squash",  0.0f, 100.0f, 40.0f, 1.0f, "%"),
    PTFX_PARAM_FLOAT("Out",   -24.0f, 12.0f, -2.0f, 0.5f, "dB")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[7][3] = { { 0.0f, 48.0f, 24.0f }, { 0.1f, 50.0f, 3.0f }, { 10.0f, 1000.0f, 120.0f }, { 0.0f, 300.0f, 0.0f }, { 0.0f, 100.0f, 100.0f }, { 0.0f, 100.0f, 40.0f }, { -24.0f, 12.0f, -2.0f } };

static const PtfxHostApi* s_host;
static float s_par[7], s_level, s_low[2];

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    s_level = s_low[0] = s_low[1] = 0.0f;
    for (int i = 0; i < 7; i++) s_par[i] = kRange[i][2];
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 7) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1;
    const float rate = (float)s_host->sample_rate, over = s_host->powf(10.0f, -s_par[0] * 0.05f); // where it starts to hold
    const float up = 1.0f - s_host->expf(-1000.0f / (s_par[1] * rate)), down = 1.0f - s_host->expf(-1000.0f / (s_par[2] * rate));
    const float cut = s_par[3] > 0.0f ? 1.0f - s_host->expf(-6.28318531f * s_par[3] / rate) : 0.0f;
    const float last = s_par[6] == 0.0f ? 1.0f : s_host->powf(10.0f, s_par[6] * 0.05f), dry = s_par[4] * 0.01f * last;
    const float wet = s_par[5] * 0.01f * last * s_host->powf(10.0f, s_par[0] * 0.03f); // most of what was taken comes back
    for (uint32_t i = 0; i < samples; i++) {
        float x[2], y[2], high = 0.0f;
        for (int c = 0; c < n; c++) {
            x[c] = (float)in[c][i] * (1.0f / 32767.0f);
            s_low[c] += cut * (x[c] - s_low[c]);
            y[c] = x[c] - s_low[c];
            high = s_host->fmaxf(high, s_host->fabsf(y[c]));
        }
        s_level += (high > s_level ? up : down) * (high - s_level);
        const float gain = s_level > over ? over / s_level : 1.0f; // all that is above is held at one level
        for (int c = 0; c < n; c++) out[c][i] = tw_out(x[c] * dry + (wet > 0.0f ? y[c] * gain * wet : 0.0f));
    }
    return (int32_t)samples;
}
