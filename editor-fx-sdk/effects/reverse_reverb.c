// PTFX_NAME: Reverse Reverb
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 294912

// Twisted (TG-063): a reverb that swells up to each hit instead of dying away after it. The sound itself comes later by the
// time of the swell, so nothing is cut off; the sample gets longer by as much.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[5] = {
    PTFX_PARAM_INT  ("Time",   100.0f, 1400.0f, 700.0f, 10.0f, "ms"),
    PTFX_PARAM_INT  ("Tone",   500.0f, 16000.0f, 6000.0f, 100.0f, "Hz"),
    PTFX_PARAM_INT  ("Width",  0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Dry",    0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_FLOAT("Wet",   -24.0f, 12.0f, 0.0f, 0.5f, "dB")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[5][3] = { { 100.0f, 1400.0f, 700.0f }, { 500.0f, 16000.0f, 6000.0f }, { 0.0f, 100.0f, 100.0f }, { 0.0f, 100.0f, 100.0f }, { -24.0f, 12.0f, 0.0f } };

#define KEPT 65536u // frames; the longest swell is 61,740
#define TAPS 2048
#define CHUNK 128u  // each echo is added to a short run of samples at a time: the memory likes that much better

typedef struct { uint32_t back; float left, right; } Tap;

static const PtfxHostApi* s_host;
static float s_par[5], s_low[2][2];
static int16_t* s_kept;
static Tap* s_tap;
static uint32_t s_at, s_time;
static int s_ready;

static void configure(void) {
    s_time = (uint32_t)(s_par[0] * 0.001f * (float)s_host->sample_rate);
    if (s_time > KEPT - 2u * CHUNK) s_time = KEPT - 2u * CHUNK;
    s_host->set_extra_samples(0, s_time);
    s_ready = 0;
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    s_host = host;
    s_kept = scratch_size >= KEPT * 4u + TAPS * sizeof(Tap) ? (int16_t*)scratch_mem : 0;
    s_tap = s_kept ? (Tap*)(void*)(s_kept + KEPT * 2u) : 0;
    if (s_kept) for (uint32_t i = 0; i < KEPT * 2u; i++) s_kept[i] = 0;
    for (int c = 0; c < 2; c++) for (int k = 0; k < 2; k++) s_low[c][k] = 0.0f;
    for (int i = 0; i < 5; i++) s_par[i] = kRange[i][2];
    s_at = 0;
    configure();
}

void plugin_set_param(uint8_t index, float value) {
    if (index > 4) return;
    s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
    configure();
}

// One echo in each of TAPS equal parts of the time, at a random place in it and with random signs; the nearer the hit, the louder
static void prepare(void) {
    uint32_t seed = 0x2545F491u;
    float sum = 0.0f;
    const float part = (float)s_time / (float)TAPS, side = s_par[2] * 0.01f;
    for (int i = 0; i < TAPS; i++) {
        seed = seed * 1664525u + 1013904223u;
        const float ahead = ((float)i + tw_unit(seed)) * part, level = s_host->powf(10.0f, -2.5f * ahead / (float)s_time) * tw_limit(ahead * 0.005f, 0.0f, 1.0f);
        seed = seed * 1664525u + 1013904223u;
        const float a = seed & 0x80000000u ? level : -level, b = seed & 0x40000000u ? level : -level;
        s_tap[i].back = s_time - (uint32_t)ahead;
        if (s_tap[i].back > s_time) s_tap[i].back = 0;
        s_tap[i].left = a;
        s_tap[i].right = a * (1.0f - side) + b * side;
        sum += level * level;
    }
    const float scale = s_host->powf(10.0f, s_par[4] * 0.05f) / s_host->sqrtf(sum + 1e-9f), even = 1.0f / s_host->sqrtf((1.0f - side) * (1.0f - side) + side * side);
    for (int i = 0; i < TAPS; i++) { s_tap[i].left *= scale; s_tap[i].right *= scale * even; }
    s_ready = 1;
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!out || !out[0] || channels == 0 || !s_kept) return 0;
    if (!s_ready) prepare();
    const int n = channels > 1 && out[1] ? 2 : 1;
    const float soft = 1.0f - s_host->expf(-6.28318531f * s_par[1] / (float)s_host->sample_rate), dry = s_par[3] * 0.01f;
    float sum[2][CHUNK];
    for (uint32_t done = 0; done < samples;) {
        uint32_t run = samples - done;
        if (run > CHUNK) run = CHUNK;
        if (run > KEPT - (s_at & (KEPT - 1u))) run = KEPT - (s_at & (KEPT - 1u));
        for (uint32_t i = 0; i < run; i++) {
            const uint32_t to = ((s_at + i) & (KEPT - 1u)) * 2u;
            s_kept[to] = in && in[0] ? in[0][done + i] : 0;
            s_kept[to + 1u] = in && in[0] ? (n > 1 && in[1] ? in[1][done + i] : in[0][done + i]) : 0;
            sum[0][i] = sum[1][i] = 0.0f;
        }
        for (int k = 0; k < TAPS; k++) {
            uint32_t from = s_at - s_tap[k].back;
            const float a = s_tap[k].left, b = s_tap[k].right;
            for (uint32_t i = 0; i < run; i++, from++) {
                const int16_t* x = s_kept + (from & (KEPT - 1u)) * 2u;
                sum[0][i] += (float)x[0] * a;
                sum[1][i] += (float)x[1] * b;
            }
        }
        for (int c = 0; c < n; c++) {
            for (uint32_t i = 0; i < run; i++) {
                s_low[c][0] += soft * (sum[c][i] * (1.0f / 32767.0f) - s_low[c][0]);
                s_low[c][1] += soft * (s_low[c][0] - s_low[c][1]);
                out[c][done + i] = tw_out((float)s_kept[((s_at + i - s_time) & (KEPT - 1u)) * 2u + (uint32_t)c] * (1.0f / 32767.0f) * dry + s_low[c][1]);
            }
        }
        s_at += run;
        done += run;
    }
    return (int32_t)samples;
}
