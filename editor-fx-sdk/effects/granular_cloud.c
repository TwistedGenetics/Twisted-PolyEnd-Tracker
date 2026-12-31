// PTFX_NAME: Granular Cloud
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 262144

// Twisted (TG-058): many short pieces of what has just been heard, strewn over time, pitch and the two sides. Tail lets the
// cloud go on after the end of the sample.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[10] = {
    PTFX_PARAM_INT  ("Size",    10.0f, 400.0f, 120.0f, 5.0f, "ms"),
    PTFX_PARAM_INT  ("Grains",  2.0f, 100.0f, 40.0f, 1.0f, "/s"),
    PTFX_PARAM_INT  ("Spray",   0.0f, 1000.0f, 300.0f, 10.0f, "ms"),
    PTFX_PARAM_INT  ("Pitch",  -12.0f, 12.0f, 0.0f, 1.0f, "st"),
    PTFX_PARAM_INT  ("Octaves", 0.0f, 100.0f, 0.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Reverse", 0.0f, 100.0f, 20.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Width",   0.0f, 100.0f, 80.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Take",    1.0f, 99.0f, 1.0f, 1.0f, ""),
    PTFX_PARAM_INT  ("Tail",    0.0f, 4000.0f, 0.0f, 50.0f, "ms"),
    PTFX_PARAM_INT  ("Mix",     0.0f, 100.0f, 50.0f, 1.0f, "%")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[10][3] = { { 10.0f, 400.0f, 120.0f }, { 2.0f, 100.0f, 40.0f }, { 0.0f, 1000.0f, 300.0f }, { -12.0f, 12.0f, 0.0f }, { 0.0f, 100.0f, 0.0f }, { 0.0f, 100.0f, 20.0f }, { 0.0f, 100.0f, 80.0f }, { 1.0f, 99.0f, 1.0f }, { 0.0f, 4000.0f, 0.0f }, { 0.0f, 100.0f, 50.0f } };

#define KEPT 65536u // frames
#define FARTHEST 65000.0f
#define GRAINS 48

typedef struct { float behind, drift, age, step, left, right; } Grain; // behind: frames before the newest; step 0: free

static const PtfxHostApi* s_host;
static float s_par[10], s_wait;
static int16_t* s_kept;
static uint32_t s_at, s_seed, s_end; // s_end: frames of silence after the sample, over which the newest sound is held
static Grain s_grain[GRAINS];

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    s_host = host;
    s_kept = scratch_size >= KEPT * 4u ? (int16_t*)scratch_mem : 0;
    if (s_kept) for (uint32_t i = 0; i < KEPT * 2u; i++) s_kept[i] = 0;
    for (int i = 0; i < GRAINS; i++) s_grain[i].step = 0.0f;
    for (int i = 0; i < 10; i++) s_par[i] = kRange[i][2];
    s_at = s_end = 0;
    s_wait = 0.0f;
    s_seed = 0;
    s_host->set_extra_samples(0, 0);
}

void plugin_set_param(uint8_t index, float value) {
    if (index > 9) return;
    s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
    if (index == 8) s_host->set_extra_samples(0, (uint32_t)(s_par[8] * 0.001f * (float)s_host->sample_rate));
}

static float chance(void) { // 0 to 1
    s_seed = s_seed * 1664525u + 1013904223u;
    return tw_unit(s_seed);
}

static void begin(void) {
    const float a = chance(), b = chance(), c = chance(), d = chance(), e = chance(); // always five, so one setting does not change the others' luck
    Grain* g = 0;
    for (int i = 0; i < GRAINS && !g; i++) if (s_grain[i].step == 0.0f) g = &s_grain[i];
    if (!g) return;
    const float frames = s_par[0] * 0.001f * (float)s_host->sample_rate;
    float note = s_par[3];
    if (b * 100.0f < s_par[4]) note += c < 0.5f && note >= 0.0f ? -12.0f : (note <= 0.0f ? 12.0f : -12.0f);
    float rate = s_host->powf(2.0f, note * (1.0f / 12.0f));
    if (d * 100.0f < s_par[5]) rate = -rate;
    g->drift = 1.0f - rate; // how much farther behind it falls with each frame
    if (s_end > 0) g->drift = -rate; // the newest frame no longer moves
    g->behind = a * s_par[2] * 0.001f * (float)s_host->sample_rate + 2.0f;
    if (g->drift < 0.0f) g->behind += -g->drift * frames;
    else if (g->behind + g->drift * frames > FARTHEST) g->behind = FARTHEST - g->drift * frames;
    g->age = 0.0f;
    g->step = 1.0f / frames;
    const float side = (e * 2.0f - 1.0f) * s_par[6] * 0.01f;
    g->left = s_host->sqrtf(1.0f - side);
    g->right = s_host->sqrtf(1.0f + side);
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!out || !out[0] || channels == 0 || !s_kept) return 0;
    const int n = channels > 1 && out[1] ? 2 : 1;
    const float rate = (float)s_host->sample_rate, mix = s_par[9] * 0.01f, gap = rate / s_par[1];
    const float together = s_par[1] * s_par[0] * 0.001f * 0.406f, level = together > 1.0f ? 1.0f / s_host->sqrtf(together) : 1.0f;
    if (s_at == 0 && s_end == 0) s_seed = (uint32_t)s_par[7] * 0x9E3779B1u;
    for (uint32_t i = 0; i < samples; i++) {
        float dry[2] = { 0.0f, 0.0f }, wet[2] = { 0.0f, 0.0f };
        if (in && in[0]) {
            int16_t* to = s_kept + (s_at & (KEPT - 1u)) * 2u;
            to[0] = in[0][i];
            to[1] = n > 1 && in[1] ? in[1][i] : in[0][i];
            dry[0] = (float)to[0] * (1.0f / 32767.0f);
            dry[1] = (float)to[1] * (1.0f / 32767.0f);
            s_at++;
        } else {
            if (s_end++ == 0) for (int k = 0; k < GRAINS; k++) if (s_grain[k].step != 0.0f) s_grain[k].drift -= 1.0f;
        }
        s_wait -= 1.0f;
        if (s_wait <= 0.0f) { begin(); s_wait += gap * (0.5f + chance()); }
        for (int k = 0; k < GRAINS; k++) {
            Grain* g = &s_grain[k];
            if (g->step == 0.0f) continue;
            const float behind = g->behind < 1.0f ? 1.0f : (g->behind > FARTHEST ? FARTHEST : g->behind);
            const uint32_t whole = (uint32_t)behind;
            const float part = behind - (float)whole, p = 4.0f * g->age * (1.0f - g->age), w = p * p;
            const int16_t *x = s_kept + ((s_at - 1u - whole) & (KEPT - 1u)) * 2u, *y = s_kept + ((s_at - 2u - whole) & (KEPT - 1u)) * 2u;
            wet[0] += ((float)x[0] + (float)(y[0] - x[0]) * part) * w * g->left;
            wet[1] += ((float)x[1] + (float)(y[1] - x[1]) * part) * w * g->right;
            g->behind += g->drift;
            g->age += g->step;
            if (g->age >= 1.0f) g->step = 0.0f;
        }
        const float fade = s_end > 0 ? 1.0f - (float)s_end / (s_par[8] * 0.001f * rate + 1.0f) : 1.0f;
        for (int c = 0; c < n; c++) out[c][i] = tw_out(dry[c] * (1.0f - mix) + (n > 1 ? wet[c] : (wet[0] + wet[1]) * 0.5f) * (1.0f / 32767.0f) * level * mix * (fade > 0.0f ? fade : 0.0f));
    }
    return (int32_t)samples;
}
