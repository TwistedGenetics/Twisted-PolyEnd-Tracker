// PTFX_NAME: FM Percussion
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: GENERATOR
// PTFX_SCRATCH: 0

// Twisted (TG-053): two sines, one bending the other, with a falling pitch and a noise part: toms, zaps, bells, rims, hats
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[10] = {
    PTFX_PARAM_INT  ("Note",   24.0f, 96.0f, 48.0f, 1.0f, "midi"),
    PTFX_PARAM_FLOAT("Ratio",  0.25f, 12.0f, 1.4f, 0.05f, "x"),
    PTFX_PARAM_FLOAT("FM",     0.0f, 12.0f, 3.0f, 0.1f, ""),
    PTFX_PARAM_INT  ("FMDecay", 5.0f, 1000.0f, 80.0f, 5.0f, "ms"),
    PTFX_PARAM_INT  ("Decay",  20.0f, 3000.0f, 300.0f, 10.0f, "ms"),
    PTFX_PARAM_INT  ("Drop",  -24.0f, 48.0f, 7.0f, 1.0f, "st"),
    PTFX_PARAM_INT  ("DropTm", 5.0f, 300.0f, 30.0f, 5.0f, "ms"),
    PTFX_PARAM_INT  ("Noise",  0.0f, 100.0f, 0.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Tone",   200.0f, 12000.0f, 5000.0f, 100.0f, "Hz"),
    PTFX_PARAM_INT  ("Drive",  0.0f, 24.0f, 0.0f, 1.0f, "dB")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[10][3] = { { 24.0f, 96.0f, 48.0f }, { 0.25f, 12.0f, 1.4f }, { 0.0f, 12.0f, 3.0f }, { 5.0f, 1000.0f, 80.0f }, { 20.0f, 3000.0f, 300.0f }, { -24.0f, 48.0f, 7.0f }, { 5.0f, 300.0f, 30.0f }, { 0.0f, 100.0f, 0.0f }, { 200.0f, 12000.0f, 5000.0f }, { 0.0f, 24.0f, 0.0f } };

static const PtfxHostApi* s_host;
static float s_par[10], s_main, s_bend, s_low, s_still;
static uint32_t s_done, s_length, s_dice;

static void configure(void) {
    s_length = (uint32_t)(s_par[4] * (float)s_host->sample_rate * 0.001f);
    s_host->set_extra_samples(0, s_length);
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    s_done = 0;
    s_main = s_bend = s_low = s_still = 0.0f;
    s_dice = 1;
    for (int i = 0; i < 10; i++) s_par[i] = kRange[i][2];
    configure();
}

void plugin_set_param(uint8_t index, float value) {
    if (index > 9) return;
    s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
    if (index == 4) configure();
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    (void)in;
    if (!out || !out[0]) return 0;
    const float rate = (float)s_host->sample_rate, note = tw_hz(s_host, s_par[0]), noise = s_par[7] * 0.01f;
    const float drive = s_host->powf(10.0f, s_par[9] * 0.05f) - 1.0f, back = s_par[9] > 0.0f ? 1.0f / s_host->tanhf(drive) : 1.0f;
    const float to = 1.0f - s_host->expf(-6.28318531f * s_par[8] / rate);
    const uint32_t fade = s_length / 8u < 221u ? s_length / 8u : 221u;
    uint32_t n = s_length - s_done;
    if (n > samples) n = samples;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t at = s_done + i;
        const float ms = (float)at * 1000.0f / rate;
        const float hz = tw_limit(note * s_host->powf(2.0f, s_par[5] * s_host->expf(-5.0f * ms / s_par[6]) * (1.0f / 12.0f)), 5.0f, 18000.0f);
        const float bend = s_par[2] * s_host->expf(-5.0f * ms / s_par[3]);
        const float turn = s_host->sinf(s_bend * 6.28318531f) * bend;
        s_dice = s_dice * 1664525u + 1013904223u;
        s_low += to * ((float)(int32_t)s_dice * (1.0f / 2147483648.0f) - s_low);
        float x = s_host->sinf(s_main * 6.28318531f + turn) * (1.0f - noise) + s_low * 1.4f * noise;
        x *= s_host->expf(-5.0f * ms / s_par[4]);
        s_still += 0.003f * (x - s_still); // FM at a whole ratio has a constant part: out with it, below 21 Hz
        x -= s_still;
        if (s_length - 1u - at < fade) x *= (float)(s_length - 1u - at) / (float)fade;
        if (s_par[9] > 0.0f) x = s_host->tanhf(x * drive) * back;
        out[0][i] = tw_out(x * 0.89f);
        if (channels > 1 && out[1]) out[1][i] = out[0][i];
        s_main += hz / rate;
        if (s_main >= 1.0f) s_main -= 1.0f;
        s_bend += hz * s_par[1] / rate;
        s_bend -= (float)(int32_t)s_bend;
    }
    s_done += n;
    return (int32_t)n;
}
