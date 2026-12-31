// PTFX_NAME: Resonator Bank
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 131072

// Twisted (TG-060): tuned strings that ring when the sound hits them: chords out of breaks, noise and voices. The sample keeps
// its length; add silence first to hear them die away.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[7] = {
    PTFX_PARAM_INT  ("Note",   24.0f, 84.0f, 48.0f, 1.0f, "midi"),
    PTFX_PARAM_LIST ("Chord",  1, "Note|Minor|Major|Fifths|Min 7|Sus 4|Octaves"),
    PTFX_PARAM_FLOAT("Ring",   0.05f, 10.0f, 1.0f, 0.05f, "s"),
    PTFX_PARAM_INT  ("Bright", 0.0f, 100.0f, 60.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Spread", 0.0f, 100.0f, 50.0f, 1.0f, "%"),
    PTFX_PARAM_FLOAT("Out",   -24.0f, 24.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("Mix",    0.0f, 100.0f, 50.0f, 1.0f, "%")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[7][3] = { { 24.0f, 84.0f, 48.0f }, { 0.0f, 6.0f, 1.0f }, { 0.05f, 10.0f, 1.0f }, { 0.0f, 100.0f, 60.0f }, { 0.0f, 100.0f, 50.0f }, { -24.0f, 24.0f, 0.0f }, { 0.0f, 100.0f, 50.0f } };

#define STRINGS 5
#define KEPT 2048u // the lowest note is 1,349 samples long
static const int8_t kChord[7][STRINGS] = { { 0, 0, 0, 0, 0 }, { 0, 3, 7, 12, 15 }, { 0, 4, 7, 12, 16 }, { 0, 7, 12, 19, 24 }, { 0, 3, 7, 10, 15 }, { 0, 5, 7, 12, 17 }, { 0, 12, 24, 12, 0 } };

static const PtfxHostApi* s_host;
static float s_par[7], *s_kept, s_low[2][STRINGS];
static uint32_t s_at;

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    s_host = host;
    s_kept = scratch_size >= KEPT * STRINGS * 8u ? (float*)scratch_mem : 0;
    if (s_kept) for (uint32_t i = 0; i < KEPT * STRINGS * 2u; i++) s_kept[i] = 0.0f;
    for (int c = 0; c < 2; c++) for (int k = 0; k < STRINGS; k++) s_low[c][k] = 0.0f;
    for (int i = 0; i < 7; i++) s_par[i] = kRange[i][2];
    s_at = 0;
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 7) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1, chord = (int)(s_par[1] + 0.5f), used = chord == 0 ? 1 : STRINGS;
    const float mix = s_par[6] * 0.01f, rate = (float)s_host->sample_rate, last = s_host->powf(10.0f, s_par[5] * 0.05f);
    if (mix == 0.0f || !s_kept) {
        for (int c = 0; c < n; c++) for (uint32_t i = 0; i < samples; i++) out[c][i] = in[c][i];
        return (int32_t)samples;
    }
    const float soft = 0.02f + 0.98f * (s_par[3] * 0.01f) * (s_par[3] * 0.01f); // of the one-pole in the loop
    float length[STRINGS], stay[STRINGS], give[STRINGS];
    for (int k = 0; k < used; k++) {
        const float hz = tw_hz(s_host, s_par[0] + (float)kChord[chord][k]), w = 6.28318531f * hz / rate;
        // What the filter in the loop does at the string's own pitch is taken into account: it stays in tune and rings as long as set
        const float re = 1.0f - (1.0f - soft) * s_host->cosf(w), im = (1.0f - soft) * s_host->sinf(w);
        const float weaker = soft / s_host->sqrtf(re * re + im * im), later = (im / re - im * im * im / (re * re * re) * (1.0f / 3.0f)) / w;
        length[k] = tw_limit(rate / hz - tw_limit(later, 0.0f, 0.5f * rate / hz), 2.0f, (float)KEPT - 4.0f);
        stay[k] = tw_limit(s_host->powf(0.001f, 1.0f / (hz * s_par[2])) / weaker, 0.0f, 0.9999f);
        give[k] = s_host->sqrtf(1.0f - stay[k] * stay[k]) * (used == 1 ? 1.0f : 0.6f);
    }
    for (uint32_t i = 0; i < samples; i++, s_at++) {
        for (int c = 0; c < n; c++) {
            const float dry = (float)in[c][i] * (1.0f / 32768.0f);
            float sum = 0.0f;
            for (int k = 0; k < used; k++) {
                float* kept = s_kept + (uint32_t)(c * STRINGS + k) * KEPT;
                const uint32_t whole = (uint32_t)length[k];
                const float part = length[k] - (float)whole;
                #define OLD(d) kept[(s_at - (d)) & (KEPT - 1u)]
                const float a = OLD(whole), b = OLD(whole + 1u), z = OLD(whole - 1u), d = OLD(whole + 2u);
                #undef OLD
                const float c1 = 0.5f * (b - z), c2 = z - 2.5f * a + 2.0f * b - 0.5f * d, c3 = 0.5f * (d - z) + 1.5f * (a - b);
                s_low[c][k] += soft * (((c3 * part + c2) * part + c1) * part + a - s_low[c][k]);
                const float y = tw_limit(dry * give[k] + s_low[c][k] * stay[k], -4.0f, 4.0f);
                kept[s_at & (KEPT - 1u)] = y;
                const float side = n > 1 && used > 1 ? ((k & 1) == c ? 1.0f : 1.0f - s_par[4] * 0.01f) : 1.0f;
                sum += y * side;
            }
            out[c][i] = tw_out(dry + (sum * last - dry) * mix);
        }
    }
    return (int32_t)samples;
}
