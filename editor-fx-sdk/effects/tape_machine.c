// PTFX_NAME: Tape Machine
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 16384

// Twisted (TG-041, 045): a bounce to tape: wow and flutter, saturation that is stronger in the treble, lost treble, a bump in
// the bass and hiss. Generations sends it round again, each time a little worse.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[8] = {
    PTFX_PARAM_INT  ("Drive",  0.0f, 24.0f, 6.0f, 1.0f, "dB"),
    PTFX_PARAM_INT  ("Wow",    0.0f, 100.0f, 15.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Flutter", 0.0f, 100.0f, 10.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Treble", 2000.0f, 18000.0f, 12000.0f, 250.0f, "Hz"),
    PTFX_PARAM_FLOAT("Bump",   0.0f, 6.0f, 2.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("Hiss",   0.0f, 100.0f, 10.0f, 1.0f, "%"),
    PTFX_PARAM_INT  ("Copies", 1.0f, 4.0f, 1.0f, 1.0f, ""),
    PTFX_PARAM_INT  ("Mix",    0.0f, 100.0f, 100.0f, 1.0f, "%")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[8][3] = { { 0.0f, 24.0f, 6.0f }, { 0.0f, 100.0f, 15.0f }, { 0.0f, 100.0f, 10.0f }, { 2000.0f, 18000.0f, 12000.0f }, { 0.0f, 6.0f, 2.0f }, { 0.0f, 100.0f, 10.0f }, { 1.0f, 4.0f, 1.0f }, { 0.0f, 100.0f, 100.0f } };

#define KEPT 1024u // samples a side; the copies share one transport

static const PtfxHostApi* s_host;
static float s_par[8], *s_kept, s_pre[2][4], s_de[2][4], s_top[2][4];
static TwSvf s_bump[2][4];
static uint32_t s_at, s_dice;

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    s_host = host;
    s_kept = scratch_size >= KEPT * 8u ? (float*)scratch_mem : 0;
    if (s_kept) for (uint32_t i = 0; i < KEPT * 2u; i++) s_kept[i] = 0.0f;
    for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) s_pre[c][k] = s_de[c][k] = s_top[c][k] = s_bump[c][k].a = s_bump[c][k].b = 0.0f;
    for (int i = 0; i < 8; i++) s_par[i] = kRange[i][2];
    s_at = 0;
    s_dice = 1;
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 8) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

static float turn(float hz) { // a sine at so many Hz, from the sample's place: the same whatever the block size
    const uint32_t step = (uint32_t)(hz / (float)s_host->sample_rate * 4294967296.0f);
    return s_host->sinf(tw_unit(step * s_at) * 6.28318531f);
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1, copies = (int)(s_par[6] + 0.5f);
    const float rate = (float)s_host->sample_rate, mix = s_par[7] * 0.01f;
    if (mix == 0.0f || !s_kept) {
        for (int c = 0; c < n; c++) for (uint32_t i = 0; i < samples; i++) out[c][i] = in[c][i];
        return (int32_t)samples;
    }
    const float drive = s_host->powf(10.0f, s_par[0] * 0.05f) - 1.0f, back = s_par[0] > 0.0f ? 1.0f / s_host->tanhf(drive) : 1.0f; // peaks keep their level
    const float pre = 1.0f - s_host->expf(-6.28318531f * 3000.0f / rate), top = 1.0f - s_host->expf(-6.28318531f * s_par[3] / rate);
    const float g = s_host->tanf(3.14159265f * 80.0f / rate), bump = (s_host->powf(10.0f, s_par[4] * 0.05f) - 1.0f) * 0.7f;
    const float wow = s_par[1] * 0.01f * 220.0f, flutter = s_par[2] * 0.01f * 9.0f, hiss = s_par[5] * 0.01f * 0.004f;
    const uint32_t middle = (uint32_t)(wow + flutter) + 2u; // no later than it must be: 0.9 ms as delivered, 5 ms at the most
    for (uint32_t i = 0; i < samples; i++, s_at++) {
        // Not one steady sine: a reel and a capstan that are never quite round
        const float late = (float)middle + wow * (0.6f * turn(0.55f) + 0.4f * turn(0.83f)) + flutter * (0.6f * turn(6.3f) + 0.4f * turn(9.7f));
        const uint32_t whole = (uint32_t)late;
        const float part = late - (float)whole;
        for (int c = 0; c < n; c++) {
            const float x = (float)in[c][i] * (1.0f / 32768.0f);
            float* kept = s_kept + (uint32_t)c * KEPT;
            kept[s_at & (KEPT - 1u)] = x;
            #define OLD(d) kept[(s_at - (d)) & (KEPT - 1u)]
            const float a = OLD(whole), b = OLD(whole + 1u), z = OLD(whole - 1u), d = OLD(whole + 2u);
            const float c1 = 0.5f * (b - z), c2 = z - 2.5f * a + 2.0f * b - 0.5f * d, c3 = 0.5f * (d - z) + 1.5f * (a - b);
            float y = ((c3 * part + c2) * part + c1) * part + a;
            for (int k = 0; k < copies; k++) {
                if (s_par[0] > 0.0f) { // treble goes in louder and comes out softer: it is the first to saturate
                    s_pre[c][k] += pre * (y - s_pre[c][k]);
                    y = s_host->tanhf((y + 0.8f * (y - s_pre[c][k])) * drive) * back;
                    // the exact opposite of the boost
                    const float l = (s_de[c][k] * (1.0f - pre) * 1.8f + pre * y) / (1.8f - 0.8f * pre);
                    y = (y + 0.8f * l) / 1.8f;
                    s_de[c][k] = l;
                }
                y += bump * tw_svf_low(&s_bump[c][k], y, g, 0.9f);
                s_top[c][k] += top * (y - s_top[c][k]);
                y = s_top[c][k];
                s_dice = s_dice * 1664525u + 1013904223u;
                y += hiss * ((float)(int32_t)s_dice * (1.0f / 2147483648.0f));
            }
            const float old = OLD(middle); // the original, as late as the tape on average
            #undef OLD
            out[c][i] = tw_out(old + (y - old) * mix);
        }
    }
    return (int32_t)samples;
}
