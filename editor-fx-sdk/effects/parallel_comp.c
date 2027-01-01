// PTFX_NAME: Parallel Compressor
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-048): a hard squeezed copy under the untouched sound: weight and room without losing the hits. Both sides share
// one gain, so the picture stands still. v1.25.0, after Jamie's "doesn't beef up the break that much": the copy gets all of the
// level back that the squeeze takes, so that Squash 100 % is as loud as the sound itself; its attack lets the stick through;
// it lets go faster after a short hit than after a long one; Drive thickens the copy only; and what is above 0 dB is rounded
// instead of cut.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[8] = {
    PTFX_PARAM_FLOAT("Squeeze", 0.0f, 48.0f, 30.0f, 1.0f, "dB"),
    PTFX_PARAM_FLOAT("Attack",  0.1f, 50.0f, 6.0f, 0.1f, "ms"),
    PTFX_PARAM_INT  ("Release", 10.0f, 1000.0f, 80.0f, 10.0f, "ms"),
    PTFX_PARAM_INT  ("LowCut",  0.0f, 300.0f, 0.0f, 10.0f, "Hz"),
    PTFX_PARAM_INT  ("Dry",     0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Squash",  0.0f, 100.0f, 60.0f, 1.0f, "%"),
    PTFX_PARAM_FLOAT("Out",   -24.0f, 12.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("Drive",   0.0f, 24.0f, 6.0f, 1.0f, "dB")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[8][3] = { { 0.0f, 48.0f, 30.0f }, { 0.1f, 50.0f, 6.0f }, { 10.0f, 1000.0f, 80.0f }, { 0.0f, 300.0f, 0.0f }, { 0.0f, 100.0f, 100.0f }, { 0.0f, 100.0f, 60.0f }, { -24.0f, 12.0f, 0.0f }, { 0.0f, 24.0f, 6.0f } };

static const PtfxHostApi* s_host;
static float s_par[8], s_level, s_body, s_front, s_low[2];

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    s_level = s_body = s_front = s_low[0] = s_low[1] = 0.0f;
    for (int i = 0; i < 8; i++) s_par[i] = kRange[i][2];
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 8) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

static float follow(float ms) { return 1.0f - s_host->expf(-1000.0f / (ms * (float)s_host->sample_rate)); }

static float rounded(float x) { // straight up to -3 dB, never above 0 dB
    const float a = x < 0.0f ? -x : x;
    if (a <= 0.7f) return x;
    const float y = 0.7f + 0.3f * s_host->tanhf((a - 0.7f) * (1.0f / 0.3f));
    return x < 0.0f ? -y : y;
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1;
    if (s_par[5] == 0.0f && s_par[4] == 100.0f && s_par[6] == 0.0f) { // nothing added: the original, bit for bit
        for (int c = 0; c < n; c++) for (uint32_t i = 0; i < samples; i++) out[c][i] = in[c][i];
        return (int32_t)samples;
    }
    const float over = s_host->powf(10.0f, -s_par[0] * 0.05f); // where it starts to hold
    const float up = follow(s_par[1]), quick = follow(s_par[2] * 0.5f), slow = follow(s_par[2] * 2.0f), settle = follow(s_par[2] + 20.0f);
    const float cut = s_par[3] > 0.0f ? 1.0f - s_host->expf(-6.28318531f * s_par[3] / (float)s_host->sample_rate) : 0.0f;
    const float last = s_host->powf(10.0f, s_par[6] * 0.05f), dry = s_par[4] * 0.01f, wet = s_par[5] * 0.01f;
    const float push = s_host->powf(10.0f, s_par[7] * 0.05f), at_once = follow(0.3f), after = follow(12.0f), back = 0.5f / over; // the held level comes back at -6 dB
    for (uint32_t i = 0; i < samples; i++) {
        float x[2], y[2], high = 0.0f;
        for (int c = 0; c < n; c++) {
            x[c] = (float)in[c][i] * (1.0f / 32768.0f);
            s_low[c] += cut * (x[c] - s_low[c]);
            y[c] = x[c] - s_low[c];
            high = s_host->fmaxf(high, s_host->fabsf(y[c]));
        }
        s_body += settle * (high - s_body);
        s_level += (high > s_level ? up : s_level > 3.0f * s_body ? quick : slow) * (high - s_level);
        // the copy steps back while a hit begins: the stick is the sound's own, and isn't rounded off with the copy on top of it
        s_front += (high > s_front ? at_once : after) * (high - s_front);
        const float begins = s_front > 2.0f * s_body ? tw_limit((s_front - 2.0f * s_body) / (s_front + 0.001f) * 2.0f, 0.0f, 1.0f) : 0.0f;
        const float gain = s_level > over ? over / s_level : 1.0f;
        for (int c = 0; c < n; c++) {
            float z = y[c] * gain * back;
            if (s_par[7] > 0.0f) z = s_host->tanhf(z * push) * 0.5f / s_host->tanhf(0.5f * push);
            else z = rounded(z);
            out[c][i] = tw_out(rounded((x[c] * dry + z * wet * (1.0f - 0.8f * begins)) * last));
        }
    }
    return (int32_t)samples;
}
