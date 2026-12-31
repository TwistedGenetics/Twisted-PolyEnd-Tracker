// PTFX_NAME: Wavetable Maker
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: GENERATOR, STEREO, WAVETABLE
// PTFX_SCRATCH: 16384

// Twisted (TG-055, TG-056): a wavetable that turns from one wave into another, 2,048 samples a wave, for the Wavetable play
// mode. Every wave is built from its harmonics, so nothing is aliased and no wave has DC.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[9] = {
    PTFX_PARAM_LIST ("From",    0, "Saw|Square|Triangle|Sine|Pulse|Organ|Vowel A|Vowel O|Reese|Bell"),
    PTFX_PARAM_LIST ("To",      1, "Saw|Square|Triangle|Sine|Pulse|Organ|Vowel A|Vowel O|Reese|Bell"),
    PTFX_PARAM_LIST ("Waves",   2, "16|32|64"),
    PTFX_PARAM_FLOAT("Curve",   0.3f, 3.0f, 1.0f, 0.1f, ""),
    PTFX_PARAM_INT  ("BrtFrom", 0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("BrtTo",   0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Drive",   0.0f, 24.0f, 0.0f, 1.0f, "dB"),
    PTFX_PARAM_INT  ("Scatter", 0.0f, 100.0f, 0.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Take",    1.0f, 99.0f, 1.0f, 1.0f, "")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[9][3] = { { 0.0f, 9.0f, 0.0f }, { 0.0f, 9.0f, 1.0f }, { 0.0f, 2.0f, 2.0f }, { 0.3f, 3.0f, 1.0f }, { 0.0f, 100.0f, 100.0f }, { 0.0f, 100.0f, 100.0f }, { 0.0f, 24.0f, 0.0f }, { 0.0f, 100.0f, 0.0f }, { 1.0f, 99.0f, 1.0f } };

#define WAVE 2048u
#define TOP 256

static const PtfxHostApi* s_host;
static float s_par[9], *s_wave, *s_sine;
static uint32_t s_done;

static uint32_t waves(void) { return 16u << (uint32_t)(s_par[2] + 0.5f); }

static void configure(void) { s_host->set_extra_samples(0, waves() * WAVE); }

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    s_host = host;
    s_wave = scratch_size >= WAVE * 8u ? (float*)scratch_mem : 0;
    s_sine = s_wave ? s_wave + WAVE : 0;
    if (s_wave) for (uint32_t i = 0; i < WAVE; i++) s_sine[i] = host->sinf(6.28318531f * (float)i / (float)WAVE);
    for (int i = 0; i < 9; i++) s_par[i] = kRange[i][2];
    s_done = 0;
    configure();
}

void plugin_set_param(uint8_t index, float value) {
    if (index > 8) return;
    s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
    if (index == 2) configure();
}

static float hill(float at, float middle, float width) {
    const float d = (at - middle) / width;
    return 1.0f / (1.0f + d * d * d * d);
}

// Harmonic h of a wave: its strength as a sine, with a sign
static float harmonic(int wave, int h) {
    const float x = (float)h, odd = h & 1 ? 1.0f : 0.0f;
    switch (wave) {
    case 0: return 1.0f / x;
    case 1: return odd / x;
    case 2: return odd * ((h >> 1) & 1 ? -1.0f : 1.0f) / (x * x);
    case 3: return h == 1 ? 1.0f : 0.0f;
    case 4: return 0.4f * s_host->sinf(x * 0.35f) / (x * 0.35f);
    case 5: return h == 1 || h == 2 ? 0.6f : (h == 3 || h == 4 || h == 8 ? 0.35f : (h == 6 || h == 12 || h == 16 ? 0.15f : 0.0f));
    case 6: return (0.15f + hill(x, 7.0f, 2.0f) + 0.8f * hill(x, 11.0f, 2.0f) + 0.3f * hill(x, 24.0f, 4.0f)) / (2.0f + 0.05f * x * x);
    case 7: return (0.4f + hill(x, 4.0f, 1.5f) + 0.6f * hill(x, 8.0f, 1.5f) + 0.1f * hill(x, 24.0f, 4.0f)) / (2.0f + 0.08f * x * x);
    case 8: return (0.35f + 0.65f * s_host->cosf(x * x * 0.11f)) / x;
    default: return h == 1 ? 0.5f : (h == 3 ? 0.4f : (h == 7 ? 0.3f : (h == 11 ? 0.25f : (h == 18 ? 0.2f : (h == 27 ? 0.12f : 0.0f)))));
    }
}

static void build(uint32_t number) {
    const float place = s_host->powf((float)number / (float)(waves() - 1u), s_par[3]);
    const int from = (int)(s_par[0] + 0.5f), to = (int)(s_par[1] + 0.5f);
    const float bright = (s_par[4] + (s_par[5] - s_par[4]) * place) * 0.01f, reach = 1.0f + 255.0f * bright * bright * bright;
    uint32_t seed = (uint32_t)s_par[8] * 0x9E3779B1u;
    for (uint32_t i = 0; i < WAVE; i++) s_wave[i] = 0.0f;
    for (int h = 1; h <= TOP; h++) {
        seed = seed * 1664525u + 1013904223u;
        const float far = (float)(h - 1) / reach;
        const float level = (harmonic(from, h) * (1.0f - place) + harmonic(to, h) * place) * (bright >= 1.0f ? 1.0f : 1.0f / (1.0f + far * far * far * far));
        if (level < 0.00002f && level > -0.00002f) continue;
        uint32_t phase = (uint32_t)(tw_unit(seed) * s_par[7] * 0.01f * (float)WAVE) & (WAVE - 1u);
        for (uint32_t i = 0; i < WAVE; i++) { s_wave[i] += s_sine[phase] * level; phase = (phase + (uint32_t)h) & (WAVE - 1u); }
    }
    // Every wave as loud as the others, then as high as fits
    float power = 0.0f, high = 0.0f, middle = 0.0f;
    for (uint32_t i = 0; i < WAVE; i++) power += s_wave[i] * s_wave[i];
    const float scale = s_host->powf(10.0f, s_par[6] * 0.05f) * 0.3f / s_host->sqrtf(power / (float)WAVE + 1e-12f);
    for (uint32_t i = 0; i < WAVE; i++) { s_wave[i] = s_par[6] > 0.0f ? s_host->tanhf(s_wave[i] * scale) : s_wave[i] * scale; middle += s_wave[i]; }
    middle /= (float)WAVE;
    for (uint32_t i = 0; i < WAVE; i++) { s_wave[i] -= middle; const float a = s_host->fabsf(s_wave[i]); if (a > high) high = a; }
    if (high > 0.95f) for (uint32_t i = 0; i < WAVE; i++) s_wave[i] *= 0.95f / high;
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    (void)in;
    if (!out || !out[0] || !s_wave) return 0;
    const uint32_t length = waves() * WAVE;
    uint32_t n = length > s_done ? length - s_done : 0u;
    if (n > samples) n = samples;
    for (uint32_t i = 0; i < n; i++, s_done++) {
        if (i == 0 || (s_done & (WAVE - 1u)) == 0) build(s_done / WAVE); // the same again when a block starts inside a wave
        const int16_t y = tw_out(s_wave[s_done & (WAVE - 1u)]);
        out[0][i] = y;
        if (channels > 1 && out[1]) out[1][i] = y;
    }
    return (int32_t)n;
}
