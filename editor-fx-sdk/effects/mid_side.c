// PTFX_NAME: Mid Side
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-061): level of the middle and the sides, and a mono bass. A mono sample stays as it is but for Middle.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[3] = {
    PTFX_PARAM_FLOAT("Middle", -24.0f, 12.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_FLOAT("Sides",  -48.0f, 12.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_INT  ("MonoLo", 0.0f, 500.0f, 0.0f, 10.0f, "Hz")
};
// Lowest, highest and first value of each: PLUGIN_PARAMS itself holds pointers, which a plugin without a fixed address can't
// follow. test_effects.py checks that the two agree.
static const float kRange[3][3] = { { -24.0f, 12.0f, 0.0f }, { -48.0f, 12.0f, 0.0f }, { 0.0f, 500.0f, 0.0f } };

static const PtfxHostApi* s_host;
static float s_par[3];
static TwSvf s_low;

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    s_low.a = s_low.b = 0.0f;
    for (int i = 0; i < 3; i++) s_par[i] = kRange[i][2];
}

void plugin_set_param(uint8_t index, float value) {
    if (index < 3) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int stereo = channels > 1 && in[1] && out[1];
    if (s_par[0] == 0.0f && s_par[1] == 0.0f && s_par[2] == 0.0f) {
        for (uint32_t i = 0; i < samples; i++) { out[0][i] = in[0][i]; if (stereo) out[1][i] = in[1][i]; }
        return (int32_t)samples;
    }
    const float middle = s_host->powf(10.0f, s_par[0] * 0.05f), sides = s_par[1] <= -48.0f ? 0.0f : s_host->powf(10.0f, s_par[1] * 0.05f);
    const float g = s_host->tanf(3.14159265f * tw_limit(s_par[2], 10.0f, 500.0f) / (float)s_host->sample_rate);
    for (uint32_t i = 0; i < samples; i++) {
        const float l = (float)in[0][i] * (1.0f / 32767.0f), r = stereo ? (float)in[1][i] * (1.0f / 32767.0f) : l;
        const float m = (l + r) * 0.5f * middle;
        float s = (l - r) * 0.5f;
        if (s_par[2] > 0.0f) { // the sides lose their bass
            const float a1 = 1.0f / (1.0f + g * (g + 1.414f)), v3 = s - s_low.b, v1 = a1 * s_low.a + g * a1 * v3, v2 = s_low.b + g * v1;
            s_low.a = 2.0f * v1 - s_low.a; s_low.b = 2.0f * v2 - s_low.b;
            s = s - 1.414f * v1 - v2;
        }
        s *= sides;
        out[0][i] = tw_out(m + s);
        if (stereo) out[1][i] = tw_out(m - s);
    }
    return (int32_t)samples;
}
