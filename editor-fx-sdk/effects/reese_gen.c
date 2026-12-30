// PTFX_NAME: Reese Builder
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: GENERATOR, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-050): detuned sawtooths through a moving filter, with a clean sub below. Every voice and the movement go round a
// whole number of times in the length, so the sample loops without a click: set the loop to the whole sample.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[12] = {
    PTFX_PARAM_INT  ("Note",   24.0f, 60.0f, 33.0f, 1.0f, "midi"),
    PTFX_PARAM_INT  ("Voices", 1.0f, 7.0f, 3.0f, 1.0f, ""),
    PTFX_PARAM_INT  ("Detune", 0.0f, 100.0f, 25.0f, 1.0f, "ct"),
    PTFX_PARAM_INT  ("Length", 1.0f, 8.0f, 4.0f, 1.0f, "s"),
    PTFX_PARAM_INT  ("Cutoff", 100.0f, 8000.0f, 900.0f, 50.0f, "Hz"),
    PTFX_PARAM_INT  ("Reso",   0.0f, 100.0f, 20.0f, 1.0f, "%"),
    PTFX_PARAM_FLOAT("Move",   0.0f, 3.0f, 1.0f, 0.1f, "oct"),
    PTFX_PARAM_INT  ("Turns",  1.0f, 32.0f, 2.0f, 1.0f, ""),
    PTFX_PARAM_INT  ("Drive",  0.0f, 24.0f, 6.0f, 1.0f, "dB"),
    PTFX_PARAM_INT  ("Sub",    0.0f, 100.0f, 50.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Width",  0.0f, 100.0f, 0.0f, 1.0f, "%"),
    PTFX_PARAM_LIST ("Wave",   0, "Saw|Square")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[12][3] = { { 24.0f, 60.0f, 33.0f }, { 1.0f, 7.0f, 3.0f }, { 0.0f, 100.0f, 25.0f }, { 1.0f, 8.0f, 4.0f }, { 100.0f, 8000.0f, 900.0f }, { 0.0f, 100.0f, 20.0f }, { 0.0f, 3.0f, 1.0f }, { 1.0f, 32.0f, 2.0f }, { 0.0f, 24.0f, 6.0f }, { 0.0f, 100.0f, 50.0f }, { 0.0f, 100.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } };

#define LEAD_IN 8192u // the filter settles on the end of the loop before the start is written

static const PtfxHostApi* s_host;
static float s_par[12];
static uint32_t s_done, s_length, s_phase[7], s_step[7], s_sub, s_sub_step, s_lfo, s_lfo_step;
static TwSvf s_filter[2][2];

static void configure(void) {
    s_length = (uint32_t)s_par[3] * s_host->sample_rate;
    s_host->set_extra_samples(0, s_length);
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    s_done = 0;
    for (int i = 0; i < 12; i++) s_par[i] = kRange[i][2];
    configure();
}

void plugin_set_param(uint8_t index, float value) {
    if (index > 11) return;
    s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
    if (index == 3) configure();
}

static void start(void) {
    const int voices = (int)s_par[1];
    const float hz = tw_hz(s_host, s_par[0]), seconds = s_par[3];
    for (int v = 0; v < voices; v++) {
        const float place = voices > 1 ? (float)v / (float)(voices - 1) * 2.0f - 1.0f : 0.0f; // -1 to 1
        const float cycles = hz * s_host->powf(2.0f, place * s_par[2] * (0.5f / 1200.0f)) * seconds;
        s_step[v] = tw_step((uint32_t)(cycles + 0.5f), s_length);
        s_phase[v] = (uint32_t)v * 0x5A827999u - s_step[v] * LEAD_IN; // spread, always the same
    }
    s_sub_step = tw_step((uint32_t)(hz * seconds + 0.5f), s_length);
    s_sub = 0u - s_sub_step * LEAD_IN;
    s_lfo_step = tw_step((uint32_t)s_par[7], s_length);
    s_lfo = 0u - s_lfo_step * LEAD_IN;
    for (int c = 0; c < 2; c++) for (int k = 0; k < 2; k++) s_filter[c][k].a = s_filter[c][k].b = 0.0f;
}

static void one(float* left, float* right) {
    const int voices = (int)s_par[1], square = s_par[11] > 0.5f;
    const float hz = s_par[4] * s_host->powf(2.0f, s_par[6] * s_host->sinf(tw_unit(s_lfo) * 6.28318531f));
    const float g = s_host->tanf(3.14159265f * tw_limit(hz, 30.0f, 16000.0f) / (float)s_host->sample_rate);
    float x[2] = { 0.0f, 0.0f };
    for (int v = 0; v < voices; v++) {
        const float y = square ? tw_square(s_phase[v], s_step[v]) : tw_saw(s_phase[v], s_step[v]);
        const float place = voices > 1 ? ((float)v / (float)(voices - 1) * 2.0f - 1.0f) * s_par[10] * 0.01f : 0.0f;
        x[0] += y * (1.0f - place);
        x[1] += y * (1.0f + place);
        s_phase[v] += s_step[v];
    }
    const float k = 2.0f - 1.85f * s_par[5] * 0.01f, level = s_host->sqrtf(1.0f / (float)voices);
    const float drive = s_host->powf(10.0f, s_par[8] * 0.05f), sub = s_host->sinf(tw_unit(s_sub) * 6.28318531f) * s_par[9] * 0.01f;
    const float room = 0.89f / (1.0f + s_par[9] * 0.01f);
    float y[2];
    for (int c = 0; c < 2; c++) {
        float z = tw_svf_low(&s_filter[c][0], x[c] * level * 0.5f, g, k);
        z = tw_svf_low(&s_filter[c][1], z, g, 1.4f);
        y[c] = (s_host->tanhf(z * drive) + sub) * room;
    }
    s_sub += s_sub_step;
    s_lfo += s_lfo_step;
    *left = y[0];
    *right = y[1];
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    (void)in;
    if (!out || !out[0]) return 0;
    float l, r;
    if (s_done == 0) {
        start();
        for (uint32_t i = 0; i < LEAD_IN; i++) one(&l, &r);
    }
    uint32_t n = s_length - s_done;
    if (n > samples) n = samples;
    for (uint32_t i = 0; i < n; i++) {
        one(&l, &r);
        if (channels > 1 && out[1]) { out[0][i] = tw_out(l); out[1][i] = tw_out(r); }
        else out[0][i] = tw_out((l + r) * 0.5f);
    }
    s_done += n;
    return (int32_t)n;
}
