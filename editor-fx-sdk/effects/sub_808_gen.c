// PTFX_NAME: 808 and Sub
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: GENERATOR
// PTFX_SCRATCH: 0

// Twisted (TG-051, 052): a sine that falls to its note and dies away, clean for a sub or driven for an 808
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[8] = {
    PTFX_PARAM_INT  ("Note",   24.0f, 60.0f, 33.0f, 1.0f, "midi"),
    PTFX_PARAM_INT  ("Drop",   0.0f, 48.0f, 24.0f, 1.0f, "st"),
    PTFX_PARAM_INT  ("DropTm", 5.0f, 300.0f, 40.0f, 5.0f, "ms"),
    PTFX_PARAM_INT  ("Decay",  100.0f, 6000.0f, 1500.0f, 50.0f, "ms"),
    PTFX_PARAM_INT  ("Drive",  0.0f, 30.0f, 6.0f, 1.0f, "dB"),
    PTFX_PARAM_INT  ("Click",  0.0f, 100.0f, 20.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Slide", -12.0f, 12.0f, 0.0f, 1.0f, "st"),
    PTFX_PARAM_LIST ("Shape",  0, "Dies away|Holds")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[8][3] = { { 24.0f, 60.0f, 33.0f }, { 0.0f, 48.0f, 24.0f }, { 5.0f, 300.0f, 40.0f }, { 100.0f, 6000.0f, 1500.0f }, { 0.0f, 30.0f, 6.0f }, { 0.0f, 100.0f, 20.0f }, { -12.0f, 12.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } };

static const PtfxHostApi* s_host;
static float s_par[8], s_phase;
static uint32_t s_done, s_length;

static void configure(void) {
    s_length = (uint32_t)(s_par[3] * (float)s_host->sample_rate * 0.001f);
    s_host->set_extra_samples(0, s_length);
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    s_done = 0;
    s_phase = 0.0f;
    for (int i = 0; i < 8; i++) s_par[i] = kRange[i][2];
    configure();
}

void plugin_set_param(uint8_t index, float value) {
    if (index > 7) return;
    s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
    if (index == 3) configure();
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    (void)in;
    if (!out || !out[0]) return 0;
    const float rate = (float)s_host->sample_rate, note = tw_hz(s_host, s_par[0]);
    const float drive = s_host->powf(10.0f, s_par[4] * 0.05f), top = 0.89f / (s_par[4] > 0.0f ? s_host->tanhf(drive) : 1.0f);
    const uint32_t fade = s_length / 8 < 441u ? s_length / 8 : 441u; // 10 ms to zero at the end
    uint32_t n = s_length - s_done;
    if (n > samples) n = samples;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t at = s_done + i;
        const float t = (float)at / rate, along = (float)at / (float)s_length;
        const float semitones = s_par[1] * s_host->expf(-t * 5000.0f / s_par[2]) + s_par[6] * along;
        const float hz = note * s_host->powf(2.0f, semitones * (1.0f / 12.0f));
        float level = s_par[7] > 0.5f ? 1.0f : s_host->expf(-5.0f * along);
        if (s_length - 1 - at < fade) level *= (float)(s_length - 1 - at) / (float)fade;
        float x = s_host->sinf(s_phase * 6.28318531f);
        x = s_par[4] > 0.0f ? s_host->tanhf(x * drive * level) : x * level; // an 808 gets cleaner as it fades
        // The click: a burst of high sine, 4 ms
        x += s_par[5] * 0.004f * s_host->expf(-t * 900.0f) * s_host->sinf(t * 6.28318531f * 1900.0f);
        out[0][i] = tw_out(x * top);
        if (channels > 1 && out[1]) out[1][i] = out[0][i];
        s_phase += hz / rate;
        if (s_phase >= 1.0f) s_phase -= 1.0f;
    }
    s_done += n;
    return (int32_t)n;
}
