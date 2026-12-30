// PTFX_NAME: Rave Stab
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: GENERATOR, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-054): a chord of detuned waves behind a falling filter, sampled as one note, to be played up and down the keys
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[12] = {
    PTFX_PARAM_INT  ("Note",   36.0f, 72.0f, 48.0f, 1.0f, "midi"),
    PTFX_PARAM_LIST ("Chord",  1, "Major|Minor|Min 7|Min 9|Maj 7|Sus 4|Fifths|Octaves|Dim|Min 6"),
    PTFX_PARAM_LIST ("Wave",   0, "Saw|Square|Organ|Hoover"),
    PTFX_PARAM_INT  ("Detune", 0.0f, 50.0f, 12.0f, 1.0f, "ct"),
    PTFX_PARAM_INT  ("Decay",  50.0f, 3000.0f, 450.0f, 25.0f, "ms"),
    PTFX_PARAM_INT  ("Cutoff", 200.0f, 12000.0f, 1200.0f, 100.0f, "Hz"),
    PTFX_PARAM_FLOAT("Sweep",  0.0f, 5.0f, 2.5f, 0.1f, "oct"),
    PTFX_PARAM_INT  ("Reso",   0.0f, 100.0f, 25.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Width",  0.0f, 100.0f, 50.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Drive",  0.0f, 24.0f, 3.0f, 1.0f, "dB"),
    PTFX_PARAM_LIST ("Lowest", 0, "Chord|Root -12"),
    PTFX_PARAM_INT  ("Attack", 0.0f, 100.0f, 1.0f, 1.0f, "ms")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[12][3] = { { 36.0f, 72.0f, 48.0f }, { 0.0f, 9.0f, 1.0f }, { 0.0f, 3.0f, 0.0f }, { 0.0f, 50.0f, 12.0f }, { 50.0f, 3000.0f, 450.0f }, { 200.0f, 12000.0f, 1200.0f }, { 0.0f, 5.0f, 2.5f }, { 0.0f, 100.0f, 25.0f }, { 0.0f, 100.0f, 50.0f }, { 0.0f, 24.0f, 3.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 100.0f, 1.0f } };

static const int8_t kChords[10][4] = { { 0, 4, 7, 12 }, { 0, 3, 7, 12 }, { 0, 3, 7, 10 }, { 3, 7, 10, 14 }, { 0, 4, 7, 11 },
                                       { 0, 5, 7, 12 }, { 0, 7, 12, 19 }, { 0, 12, 24, 12 }, { 0, 3, 6, 9 }, { 0, 3, 7, 9 } };

static const PtfxHostApi* s_host;
static float s_par[12];
static uint32_t s_done, s_length, s_phase[10], s_low[10], s_step[10];
static TwSvf s_filter[2][2];

static void configure(void) {
    s_length = (uint32_t)((s_par[4] + s_par[11]) * (float)s_host->sample_rate * 0.001f);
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
    if (index == 4 || index == 11) configure();
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    (void)in;
    if (!out || !out[0]) return 0;
    const float rate = (float)s_host->sample_rate;
    const int wave = (int)(s_par[2] + 0.5f), chord = (int)(s_par[1] + 0.5f), voices = s_par[10] > 0.5f ? 10 : 8;
    if (s_done == 0) {
        for (int v = 0; v < 10; v++) {
            const float semitones = v < 8 ? (float)kChords[chord][v / 2] : -12.0f;
            const float hz = tw_hz(s_host, s_par[0] + semitones + (v & 1 ? 0.005f : -0.005f) * s_par[3]);
            s_step[v] = (uint32_t)(hz / rate * 16777216.0f) << 8;
            s_phase[v] = s_low[v] = (uint32_t)v * 0x3C6EF372u;
        }
        for (int c = 0; c < 2; c++) for (int k = 0; k < 2; k++) s_filter[c][k].a = s_filter[c][k].b = 0.0f;
    }
    const float k = 2.0f - 1.8f * s_par[7] * 0.01f, drive = s_host->powf(10.0f, s_par[9] * 0.05f);
    const float attack = s_par[11] * rate * 0.001f;
    uint32_t n = s_length - s_done;
    if (n > samples) n = samples;
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t at = s_done + i, left = s_length - 1 - at;
        const float along = (float)at / (float)s_length;
        const float hz = s_par[5] * s_host->powf(2.0f, s_par[6] * s_host->expf(-6.0f * along));
        const float g = s_host->tanf(3.14159265f * tw_limit(hz, 30.0f, 18000.0f) / rate);
        float x[2] = { 0.0f, 0.0f };
        for (int v = 0; v < voices; v++) {
            float y;
            if (wave == 0) y = tw_saw(s_phase[v], s_step[v]);
            else if (wave == 1) y = tw_square(s_phase[v], s_step[v]) * 0.8f;
            else if (wave == 2) y = s_host->sinf(tw_unit(s_phase[v]) * 6.28318531f) + 0.5f * s_host->sinf(tw_unit(s_phase[v] * 2u) * 6.28318531f) + 0.35f * s_host->sinf(tw_unit(s_phase[v] * 3u) * 6.28318531f);
            else y = (tw_saw(s_phase[v], s_step[v]) + tw_square(s_low[v], s_step[v] >> 1)) * 0.7f; // with a square an octave below
            const float place = (v & 1 ? 0.01f : -0.01f) * s_par[8];
            x[0] += y * (1.0f - place);
            x[1] += y * (1.0f + place);
            s_phase[v] += s_step[v];
            s_low[v] += s_step[v] >> 1;
        }
        float level = s_host->expf(-3.0f * along);
        if ((float)at < attack) level *= (float)at / attack;
        if (left < 441u) level *= (float)left * (1.0f / 441.0f);
        float y[2];
        for (int c = 0; c < 2; c++) {
            const float z = tw_svf_low(&s_filter[c][1], tw_svf_low(&s_filter[c][0], x[c] * 0.22f, g, k), g, 1.4f);
            y[c] = s_host->tanhf(z * drive) * level * 0.89f;
        }
        if (channels > 1 && out[1]) { out[0][i] = tw_out(y[0]); out[1][i] = tw_out(y[1]); }
        else out[0][i] = tw_out((y[0] + y[1]) * 0.5f);
    }
    s_done += n;
    return (int32_t)n;
}
