// PTFX_NAME: Tape Stop
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 532480

// Twisted (TG-062): the turntable is switched off (or on) in the middle of the sound. The sample keeps its length: after a
// stop there is silence. On a start, what the slow beginning missed is cut off at the end.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[4] = {
    PTFX_PARAM_LIST ("Mode",   0, "Stop|Start"),
    PTFX_PARAM_INT  ("After",  0.0f, 5000.0f, 0.0f, 10.0f, "ms"),
    PTFX_PARAM_INT  ("Time",   20.0f, 2900.0f, 500.0f, 10.0f, "ms"),
    PTFX_PARAM_FLOAT("Curve",  0.3f, 3.0f, 1.0f, 0.1f, "")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[4][3] = { { 0.0f, 1.0f, 0.0f }, { 0.0f, 5000.0f, 0.0f }, { 20.0f, 2900.0f, 500.0f }, { 0.3f, 3.0f, 1.0f } };

#define KEPT 131072u // samples a side; Time at its longest is 127,890

static const PtfxHostApi* s_host;
static float s_par[4], s_behind;
static int16_t* s_kept;
static uint32_t s_at;

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    s_host = host;
    s_kept = scratch_size >= KEPT * 4u ? (int16_t*)scratch_mem : 0;
    s_at = 0;
    s_behind = 0.0f;
    for (int i = 0; i < 4; i++) s_par[i] = kRange[i][2];
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 4) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1, starts = s_par[0] > 0.5f;
    const float rate = (float)s_host->sample_rate;
    const uint32_t from = (uint32_t)(s_par[1] * rate * 0.001f), length = (uint32_t)(s_par[2] * rate * 0.001f);
    for (uint32_t i = 0; i < samples; i++, s_at++) {
        if (s_kept) for (int c = 0; c < n; c++) s_kept[(s_at & (KEPT - 1u)) * 2u + (uint32_t)c] = in[c][i];
        float speed = 1.0f, level = 1.0f;
        if (s_at >= from && s_kept) {
            const uint32_t gone = s_at - from;
            if (gone < length) {
                const float along = (float)gone / (float)length;
                speed = starts ? s_host->powf(along, s_par[3]) : s_host->powf(1.0f - along, s_par[3]);
                if (speed < 0.05f) level = speed * 20.0f; // no hum when it stands still
            } else if (!starts) speed = level = 0.0f;
        } else if (starts && s_at < from) level = 0.0f; // it has not been switched on yet
        if (s_at == from && starts) s_behind = 0.0f;
        // Behind the present by so many samples; never more than is kept
        for (int c = 0; c < n; c++) {
            float y = 0.0f;
            if (level > 0.0f) {
                if (s_behind <= 0.0f || !s_kept) { out[c][i] = level == 1.0f ? in[c][i] : tw_out((float)in[c][i] * (1.0f / 32767.0f) * level); continue; }
                const uint32_t whole = (uint32_t)s_behind;
                const float part = s_behind - (float)whole;
                #define OLD(d) ((float)(s_at >= (d) ? s_kept[((s_at - (d)) & (KEPT - 1u)) * 2u + (uint32_t)c] : 0))
                const float a = OLD(whole), b = OLD(whole + 1u), z = whole > 0 ? OLD(whole - 1u) : a, d = OLD(whole + 2u);
                #undef OLD
                const float c1 = 0.5f * (b - z), c2 = z - 2.5f * a + 2.0f * b - 0.5f * d, c3 = 0.5f * (d - z) + 1.5f * (a - b);
                y = ((c3 * part + c2) * part + c1) * part + a; // four-point curve through the neighbours
                y = y * (1.0f / 32767.0f) * level;
            }
            out[c][i] = tw_out(y);
        }
        s_behind += 1.0f - speed;
        if (s_behind > (float)(KEPT - 4u)) s_behind = (float)(KEPT - 4u);
    }
    return (int32_t)samples;
}
