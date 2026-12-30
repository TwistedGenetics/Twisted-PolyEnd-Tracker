// PTFX_NAME: Frequency Shifter
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-059): moves every partial by the same number of Hz, so harmonies come apart: metal, bells, moving Reeses. Two
// chains of all-pass filters a quarter turn apart, and a pair of oscillators.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[5] = {
    PTFX_PARAM_INT  ("Shift", -2000.0f, 2000.0f, 60.0f, 5.0f, "Hz"),
    PTFX_PARAM_FLOAT("Fine",  -5.0f, 5.0f, 0.0f, 0.1f, "Hz"),
    PTFX_PARAM_INT  ("Echo",   0.0f, 90.0f, 0.0f, 1.0f, "%"),
    PTFX_PARAM_LIST ("Sides",  0, "Same|Opposite"),
    PTFX_PARAM_INT  ("Mix",    0.0f, 100.0f, 100.0f, 1.0f, "%")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[5][3] = { { -2000.0f, 2000.0f, 60.0f }, { -5.0f, 5.0f, 0.0f }, { 0.0f, 90.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 100.0f, 100.0f } };

static const float kPass[2][4] = { { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f },
                                   { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f } };

static const PtfxHostApi* s_host;
static float s_par[5], s_in[2][2][4][2], s_out[2][2][4][2], s_late[2], s_fed[2];
static uint32_t s_at;

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    for (int c = 0; c < 2; c++) {
        s_late[c] = s_fed[c] = 0.0f;
        for (int p = 0; p < 2; p++) for (int k = 0; k < 4; k++) for (int d = 0; d < 2; d++) s_in[c][p][k][d] = s_out[c][p][k][d] = 0.0f;
    }
    for (int i = 0; i < 5; i++) s_par[i] = kRange[i][2];
    s_at = 0;
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 5) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

static float chain(int c, int p, float x) {
    for (int k = 0; k < 4; k++) {
        float *i = s_in[c][p][k], *o = s_out[c][p][k];
        const float a = kPass[p][k] * kPass[p][k], y = a * (x + o[1]) - i[1];
        i[1] = i[0]; i[0] = x;
        o[1] = o[0]; o[0] = y;
        x = y;
    }
    return x;
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1;
    const float mix = s_par[4] * 0.01f, hz = s_par[0] + s_par[1], up = hz < 0.0f ? -hz : hz;
    if (mix == 0.0f) {
        for (int c = 0; c < n; c++) for (uint32_t i = 0; i < samples; i++) out[c][i] = in[c][i];
        return (int32_t)samples;
    }
    const uint32_t step = (uint32_t)(up / (float)s_host->sample_rate * 4294967296.0f);
    for (uint32_t i = 0; i < samples; i++, s_at++) {
        const float turn = tw_unit(step * s_at) * 6.28318531f, co = s_host->cosf(turn), si = s_host->sinf(turn);
        for (int c = 0; c < n; c++) {
            const float dry = (float)in[c][i] * (1.0f / 32768.0f), x = dry + s_fed[c] * s_par[2] * 0.01f;
            const float a = s_late[c], b = chain(c, 1, x); // the first chain is one sample late
            s_late[c] = chain(c, 0, x);
            const float way = (hz < 0.0f) != (c == 1 && s_par[3] > 0.5f) ? -1.0f : 1.0f;
            const float y = a * co + way * b * si;
            s_fed[c] = tw_limit(y, -1.0f, 1.0f);
            out[c][i] = tw_out(dry + (y - dry) * mix);
        }
    }
    return (int32_t)samples;
}
