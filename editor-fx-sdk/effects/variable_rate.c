// PTFX_NAME: Variable Rate
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-040): sampled again at a rate that moves while the sound goes on, as turning a sampler's rate knob during the
// recording. Pitch and length stay. The filters follow the rate: Input before the converter (without it the top folds back),
// Both also after it, which takes the steps away.
#include "../twisted_osc.h"
#include "../twisted_hold.h"

const PluginParam PLUGIN_PARAMS[6] = {
    PTFX_PARAM_FLOAT("From",   1.0f, 44.1f, 30.0f, 0.1f, "kHz"),
    PTFX_PARAM_FLOAT("To",     1.0f, 44.1f, 6.0f, 0.1f, "kHz"),
    PTFX_PARAM_INT  ("Time",   20.0f, 10000.0f, 1000.0f, 10.0f, "ms"),
    PTFX_PARAM_LIST ("Move",   0, "Once|To and Fro|Random"),
    PTFX_PARAM_LIST ("Filter", 1, "Off|Input|Both"),
    PTFX_PARAM_INT  ("Mix",    0.0f, 100.0f, 100.0f, 1.0f, "%")
};
// As in the other effects: lowest, highest and first value of each (test_effects.py checks that the two agree)
static const float kRange[6][3] = { { 1.0f, 44.1f, 30.0f }, { 1.0f, 44.1f, 6.0f }, { 20.0f, 10000.0f, 1000.0f }, { 0.0f, 2.0f, 0.0f }, { 0.0f, 2.0f, 1.0f }, { 0.0f, 100.0f, 100.0f } };

static inline float quantise(float x) { return x; }

static const PtfxHostApi* s_host;
static float s_par[6], s_period, s_g, s_was, s_next;
static TwSvf s_before[2][2], s_after[2][2];
static TwHold s_hold[2];
static uint32_t s_at, s_part;

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    host->memset(s_before, 0, sizeof(s_before));
    host->memset(s_after, 0, sizeof(s_after));
    host->memset(s_hold, 0, sizeof(s_hold));
    s_at = s_part = 0;
    s_was = s_next = 0.0f;
    s_period = s_g = 1.0f;
    for (int i = 0; i < 6; i++) s_par[i] = kRange[i][2];
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 6) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

static void rate_now(void) { // every 32 samples
    const uint32_t length = (uint32_t)(s_par[2] * (float)s_host->sample_rate * 0.001f), part = s_at / length;
    float along = (float)(s_at - part * length) / (float)length; // 0: From, 1: To
    const int move = (int)(s_par[3] + 0.5f);
    if (move == 0) along = part > 0 ? 1.0f : along;
    else if (move == 1) along = part & 1u ? 1.0f - along : along;
    else {
        while (s_at == 0 || s_part < part) { // a new place to go to in each Time
            s_was = s_next;
            s_next = (float)(s_host->rand() & 0x7FFF) * (1.0f / 32767.0f);
            if (s_at == 0) break;
            s_part++;
        }
        along = s_was + (s_next - s_was) * along;
    }
    const float rate = 1000.0f * s_par[0] * s_host->powf(s_par[1] / s_par[0], along);
    s_period = (float)s_host->sample_rate / rate;
    if (s_period < 1.0f) s_period = 1.0f;
    s_g = s_host->tanf(3.14159265f * tw_limit(0.42f * rate / (float)s_host->sample_rate, 0.001f, 0.4f));
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1, filter = (int)(s_par[4] + 0.5f);
    const float mix = s_par[5] * 0.01f;
    for (uint32_t i = 0; i < samples; i++, s_at++) {
        if ((s_at & 31u) == 0) rate_now();
        for (int c = 0; c < n; c++) {
            const float dry = (float)in[c][i] * (1.0f / 32767.0f);
            float x = dry;
            // four poles: two filters with the quality of a Butterworth pair
            if (filter > 0) x = tw_svf_low(&s_before[c][1], tw_svf_low(&s_before[c][0], x, s_g, 1.8478f), s_g, 0.7654f);
            x = tw_hold(&s_hold[c], x, s_period);
            if (filter > 1) x = tw_svf_low(&s_after[c][1], tw_svf_low(&s_after[c][0], x, s_g, 1.8478f), s_g, 0.7654f);
            out[c][i] = tw_out(dry + (x - dry) * mix);
        }
    }
    return (int32_t)samples;
}
