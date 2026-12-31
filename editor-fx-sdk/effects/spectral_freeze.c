// PTFX_NAME: Spectral Freeze
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 229632

// Twisted (TG-057): holds one moment of the sound for as long as you like: a pad out of a stab, a drone out of a break. The
// moment's tones are kept, their phases are new every time, so nothing repeats or stutters.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[5] = {
    PTFX_PARAM_LIST ("Freeze",  0, "The end|At a time"),
    PTFX_PARAM_INT  ("At",      50.0f, 5000.0f, 200.0f, 10.0f, "ms"),
    PTFX_PARAM_INT  ("Length",  500.0f, 10000.0f, 4000.0f, 100.0f, "ms"),
    PTFX_PARAM_INT  ("Fade",    0.0f, 100.0f, 25.0f, 1.0f, "%"),
    PTFX_PARAM_FLOAT("Level",  -24.0f, 12.0f, 0.0f, 0.5f, "dB")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[5][3] = { { 0.0f, 1.0f, 0.0f }, { 50.0f, 5000.0f, 200.0f }, { 500.0f, 10000.0f, 4000.0f }, { 0.0f, 100.0f, 25.0f }, { -24.0f, 12.0f, 0.0f } };

#define SIZE 8192u
#define HOP 2048u
#define OVER 2048u // the change from the sound to the held moment
#define BINS (SIZE / 2u + 1u)

typedef struct {
    int16_t kept[2][SIZE];
    float size[2][BINS], sum[2][SIZE], re[SIZE], im[SIZE], turn[SIZE]; // turn: cosine and sine for the transform
} Work;

static const PtfxHostApi* s_host;
static float s_par[5];
static Work* s_work;
static uint32_t s_at, s_frozen, s_seed; // s_frozen: frames since the moment was taken, 0: not yet
static uint32_t s_total, s_past; // s_past: frames since the end of the sample

static void configure(void) {
    s_total = (uint32_t)(s_par[2] * 0.001f * (float)s_host->sample_rate);
    s_host->set_extra_samples(0, s_total);
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    s_host = host;
    s_work = scratch_size >= sizeof(Work) ? (Work*)scratch_mem : 0;
    if (s_work) {
        for (int c = 0; c < 2; c++) for (uint32_t i = 0; i < SIZE; i++) { s_work->kept[c][i] = 0; s_work->sum[c][i] = 0.0f; }
        for (uint32_t i = 0; i < SIZE / 2u; i++) {
            const float a = 6.28318531f * (float)i / (float)SIZE;
            s_work->turn[i * 2u] = host->cosf(a);
            s_work->turn[i * 2u + 1u] = -host->sinf(a);
        }
    }
    for (int i = 0; i < 5; i++) s_par[i] = kRange[i][2];
    s_at = s_frozen = s_past = 0;
    s_seed = 0x1D872B41u;
    configure();
}

void plugin_set_param(uint8_t index, float value) {
    if (index > 4) return;
    s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
    configure();
}

static void transform(void) { // of re and im, in place
    float *re = s_work->re, *im = s_work->im;
    for (uint32_t i = 1, j = 0; i < SIZE; i++) {
        uint32_t bit = SIZE >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { const float a = re[i], b = im[i]; re[i] = re[j]; im[i] = im[j]; re[j] = a; im[j] = b; }
    }
    for (uint32_t half = 1; half < SIZE; half <<= 1) {
        const uint32_t jump = SIZE / (half * 2u);
        for (uint32_t k = 0; k < half; k++) {
            const float c = s_work->turn[k * jump * 2u], s = s_work->turn[k * jump * 2u + 1u];
            for (uint32_t i = k; i < SIZE; i += half * 2u) {
                const float x = re[i + half] * c - im[i + half] * s, y = re[i + half] * s + im[i + half] * c;
                re[i + half] = re[i] - x; im[i + half] = im[i] - y;
                re[i] += x; im[i] += y;
            }
        }
    }
}

static inline float window(uint32_t i) { return i < SIZE / 2u ? 0.5f - 0.5f * s_work->turn[i * 2u] : 0.5f + 0.5f * s_work->turn[(i - SIZE / 2u) * 2u]; }

static void take(void) { // how strong every tone is at this moment
    for (int c = 0; c < 2; c++) {
        for (uint32_t i = 0; i < SIZE; i++) { s_work->re[i] = (float)s_work->kept[c][(s_at + i) & (SIZE - 1u)] * window(i); s_work->im[i] = 0.0f; }
        transform();
        for (uint32_t k = 0; k < BINS; k++) s_work->size[c][k] = k == 0 || k == SIZE / 2u ? 0.0f : s_host->sqrtf(s_work->re[k] * s_work->re[k] + s_work->im[k] * s_work->im[k]);
    }
}

static void next(void) { // one more window of it with new phases, both sides in one transform
    float *re = s_work->re, *im = s_work->im;
    for (uint32_t k = 0; k <= SIZE / 2u; k++) {
        s_seed = s_seed * 1664525u + 1013904223u;
        const uint32_t t = (s_seed >> 19) % (SIZE / 2u); // 0 to pi, and a sign
        const float sign = s_seed & 0x40000u ? -1.0f : 1.0f, c = s_work->turn[t * 2u] * sign, s = s_work->turn[t * 2u + 1u] * sign;
        const float a = s_work->size[0][k], b = s_work->size[1][k];
        const float ar = a * c, ai = a * s, br = b * c, bi = b * s; // the same phase on both sides keeps the picture
        re[k] = ar - bi; im[k] = ai + br;
        if (k > 0 && k < SIZE / 2u) { re[SIZE - k] = ar + bi; im[SIZE - k] = br - ai; }
    }
    transform();
    // squares of the window at four times overlap add up to 1.5
    const float scale = s_host->powf(10.0f, s_par[4] * 0.05f) / (32767.0f * (float)SIZE) * 1.3333333f;
    for (int c = 0; c < 2; c++) {
        float* sum = s_work->sum[c];
        for (uint32_t i = 0; i < SIZE - HOP; i++) sum[i] = sum[i + HOP];
        for (uint32_t i = SIZE - HOP; i < SIZE; i++) sum[i] = 0.0f;
    }
    // backwards: the forward transform runs time the other way round, which a sound without phases of its own does not notice
    for (uint32_t i = 0; i < SIZE; i++) { const float w = window(i) * scale; s_work->sum[0][i] += re[i] * w; s_work->sum[1][i] += im[i] * w; }
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!out || !out[0] || channels == 0 || !s_work) return 0;
    const int n = channels > 1 && out[1] ? 2 : 1;
    const uint32_t moment = s_par[0] > 0.5f ? (uint32_t)(s_par[1] * 0.001f * (float)s_host->sample_rate) : 0xFFFFFFFFu;
    const float fade = s_par[3] * 0.01f * (float)s_total;
    for (uint32_t i = 0; i < samples; i++) {
        const int sounds = in && in[0];
        if (s_frozen == 0 && (!sounds || s_at >= moment)) {
            take();
            for (int k = 0; k < 4; k++) next(); // the overlap is full from the first sample
            s_frozen = 1;
        } else if (s_frozen > 1 && (s_frozen - 1u) % HOP == 0) {
            next();
        }
        float dry[2] = { 0.0f, 0.0f };
        if (sounds) {
            dry[0] = (float)in[0][i];
            dry[1] = n > 1 && in[1] ? (float)in[1][i] : dry[0];
            if (s_frozen == 0) for (int c = 0; c < 2; c++) s_work->kept[c][s_at & (SIZE - 1u)] = (int16_t)dry[c];
            s_at++;
        } else {
            // after the end there is nothing left to fade from: the last samples run on backwards
            if (s_frozen <= OVER) for (int c = 0; c < 2; c++) dry[c] = (float)s_work->kept[c][(s_at - s_frozen) & (SIZE - 1u)];
            s_past++;
        }
        const float over = s_frozen < OVER ? (float)s_frozen * (1.0f / (float)OVER) : 1.0f;
        const float left = (float)s_total - (float)s_past, end = left < fade ? (left > 0.0f ? left / fade : 0.0f) : 1.0f;
        const float a = s_host->sqrtf(1.0f - over), b = s_host->sqrtf(over) * end;
        for (int c = 0; c < n; c++) out[c][i] = tw_out(dry[c] * (1.0f / 32767.0f) * a + (s_frozen > 0 ? s_work->sum[c][(s_frozen - 1u) % HOP] * b : 0.0f));
        if (s_frozen > 0) s_frozen++;
    }
    return (int32_t)samples;
}
