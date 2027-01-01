// PTFX_NAME: Break Enhancer
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-047): a sampled break, drum by drum instead of as a whole (that is Drum Bus). Kick and Snare lift the start of
// what happens in their own part of the sound, Ghosts the quiet hits only, Hats adds overtones above 6 kHz that a sampler at a
// low rate took away, Tighten pulls down what rings between the hits. The two sides share every detector, so the picture stays
// in place. Everything at zero, or Mix 0, is the original, bit for bit.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[7] = {
    PTFX_PARAM_FLOAT("Kick",   0.0f, 12.0f, 4.0f, 0.5f, "dB"),
    PTFX_PARAM_FLOAT("Snare",  0.0f, 12.0f, 3.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("Ghosts", 0.0f, 100.0f, 30.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Hats",   0.0f, 100.0f, 25.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Tighten", 0.0f, 100.0f, 0.0f, 1.0f, "%"),
    PTFX_PARAM_FLOAT("Out",   -24.0f, 12.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("Mix",    0.0f, 100.0f, 100.0f, 1.0f, "%")
};
// As in drum_bus.c: lowest, highest and first value of each
static const float kRange[7][3] = { { 0.0f, 12.0f, 4.0f }, { 0.0f, 12.0f, 3.0f }, { 0.0f, 100.0f, 30.0f }, { 0.0f, 100.0f, 25.0f }, { 0.0f, 100.0f, 0.0f }, { -24.0f, 12.0f, 0.0f }, { 0.0f, 100.0f, 100.0f } };

static const PtfxHostApi* s_host;
static float s_par[7], s_fast[2], s_slow[2], s_level, s_peak, s_gain[4], s_low[2][2], s_mid[2][2], s_air[2][2];

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    for (int i = 0; i < 7; i++) s_par[i] = kRange[i][2];
    s_level = s_peak = 0.0f;
    for (int i = 0; i < 4; i++) s_gain[i] = i < 2 ? 1.0f : 0.0f;
    for (int c = 0; c < 2; c++) {
        s_fast[c] = s_slow[c] = 0.0f;
        for (int k = 0; k < 2; k++) s_low[c][k] = s_mid[c][k] = s_air[c][k] = 0.0f;
    }
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 7) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

static float follow(float seconds) { return 1.0f - s_host->expf(-1.0f / (seconds * (float)s_host->sample_rate)); }
static float pole(float hz) { return follow(1.0f / (6.28318531f * hz)); }

// 0 to 1: how much of a hit's start this is
static float hit(int band, float a, float up, float down, float slow_up, float slow_down) {
    s_fast[band] += (a > s_fast[band] ? up : down) * (a - s_fast[band]);
    s_slow[band] += (a > s_slow[band] ? slow_up : slow_down) * (a - s_slow[band]);
    return tw_limit((s_fast[band] - s_slow[band]) / (s_fast[band] + 0.002f) * 1.4f, 0.0f, 1.0f);
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1;
    int neutral = 1;
    for (int i = 0; i < 6; i++) if (s_par[i] != 0.0f) neutral = 0;
    if (neutral || s_par[6] == 0.0f) {
        for (int c = 0; c < n; c++) for (uint32_t i = 0; i < samples; i++) out[c][i] = in[c][i];
        return (int32_t)samples;
    }
    const float up = follow(0.0015f), down = follow(0.06f), slow_up = follow(0.03f), slow_down = follow(0.12f);
    const float level_up = follow(0.001f), level_down = follow(0.03f), peak_down = follow(0.35f), smooth = follow(0.0015f), quick = follow(0.0003f), late = follow(0.006f);
    const float low_to = pole(150.0f), mid_to = pole(5000.0f), air_to = pole(6000.0f);
    const float ghosts = s_par[2] * 0.12f, hats = s_par[3] * 0.01f, tight = s_par[4] * 0.24f, mix = s_par[6] * 0.01f; // dB at 100 %: 12 up, 24 down
    const float last = s_host->powf(10.0f, s_par[5] * 0.05f);
    for (uint32_t i = 0; i < samples; i++) {
        float dry[2] = { 0.0f, 0.0f }, low[2] = { 0.0f, 0.0f }, mid[2] = { 0.0f, 0.0f }, loud = 0.0f, a_low = 0.0f, a_mid = 0.0f;
        for (int c = 0; c < n; c++) {
            const float x = dry[c] = (float)in[c][i] * (1.0f / 32768.0f);
            s_low[c][0] += low_to * (x - s_low[c][0]);
            s_low[c][1] += low_to * (s_low[c][0] - s_low[c][1]);
            s_mid[c][0] += mid_to * (x - s_mid[c][0]);
            s_mid[c][1] += low_to * (s_mid[c][0] - s_mid[c][1]);
            low[c] = s_low[c][1];
            mid[c] = s_mid[c][0] - s_mid[c][1];
            const float a = x < 0.0f ? -x : x, l = low[c] < 0.0f ? -low[c] : low[c], m = mid[c] < 0.0f ? -mid[c] : mid[c];
            if (a > loud) loud = a;
            if (l > a_low) a_low = l;
            if (m > a_mid) a_mid = m;
        }
        const float kick = hit(0, a_low, up, down, slow_up, slow_down), snare = hit(1, a_mid, up, down, slow_up, slow_down);
        s_level += (loud > s_level ? level_up : level_down) * (loud - s_level);
        s_peak += (s_level > s_peak ? 1.0f : peak_down) * (s_level - s_peak);
        // quiet hits: full from -24 dB down to -42, nothing above -12 and below -54 (the noise of the record)
        const float db = 20.0f * s_host->log10f(s_level + 0.00001f);
        const float more = ghosts * tw_limit((-12.0f - db) * (1.0f / 12.0f), 0.0f, 1.0f) * tw_limit((db + 54.0f) * (1.0f / 12.0f), 0.0f, 1.0f);
        const float less = -tight * tw_limit(1.0f - 2.5f * s_level / (s_peak + 0.0001f), 0.0f, 1.0f); // below -8 dB from the last hit
        const float want[4] = { s_host->powf(10.0f, more * 0.05f), s_host->powf(10.0f, less * 0.05f), s_host->powf(10.0f, s_par[0] * kick * 0.05f) - 1.0f, s_host->powf(10.0f, s_par[1] * snare * 0.05f) - 1.0f };
        // a loud hit begins quietly too: Ghosts comes in late and lets go at once, Tighten the other way round
        s_gain[0] += (want[0] > s_gain[0] ? late : quick) * (want[0] - s_gain[0]);
        s_gain[1] += (want[1] > s_gain[1] ? quick : late) * (want[1] - s_gain[1]);
        for (int k = 2; k < 4; k++) s_gain[k] += smooth * (want[k] - s_gain[k]);
        for (int c = 0; c < n; c++) {
            float y = dry[c] + low[c] * s_gain[2] + mid[c] * s_gain[3];
            if (hats > 0.0f) {
                const float top = dry[c] - s_mid[c][0], bent = s_host->tanhf(top * 6.0f + 0.3f) - 0.29131261f; // odd and even overtones
                s_air[c][0] += air_to * (bent - s_air[c][0]);
                s_air[c][1] += air_to * (bent - s_air[c][0] - s_air[c][1]);
                y += hats * 0.5f * (bent - s_air[c][0] - s_air[c][1]);
            }
            y *= s_gain[0] * s_gain[1];
            out[c][i] = tw_out((dry[c] + (y - dry[c]) * mix) * last);
        }
    }
    return (int32_t)samples;
}
