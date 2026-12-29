// PTFX_NAME: 8-Bit
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// TG-038. Controlled quantisation at the full sample rate. "Mu-law" spends its steps on quiet sounds, as early digital
// drum machines did. Dither trades the crunch on fading tails for steady hiss.

#include "../twisted_hold.h"

const PluginParam PLUGIN_PARAMS[5] = {
    PTFX_PARAM_INT("Bits", 3.0f, 8.0f, 8.0f, 1.0f, ""),
    PTFX_PARAM_LIST("Curve", 0, "Linear|Mu-law"),
    PTFX_PARAM_LIST("Dither", 0, "Off|On"),
    PTFX_PARAM_FLOAT("Gain", 0.0f, 24.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_INT("Mix", 0.0f, 100.0f, 100.0f, 1.0f, "%")
};

static const PtfxHostApi* s_host;
static float s_top, s_gain, s_mix;
static uint8_t s_mulaw, s_dither;
static uint32_t s_seed;

static inline float quantise(float x) { return x; } // unused here

static float noise(void) { // 0 to 1, the same every time
    s_seed = s_seed * 1664525u + 1013904223u;
    return (float)(s_seed >> 8) * (1.0f / 16777216.0f);
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    s_top = 127.0f; s_gain = 1.0f; s_mix = 1.0f; s_mulaw = 0; s_dither = 0; s_seed = 1;
}

void plugin_set_param(uint8_t index, float value) {
    if (index == 0) {
        int bits = (int)(value + 0.5f);
        if (bits < 3) bits = 3;
        if (bits > 8) bits = 8;
        s_top = (float)((1 << (bits - 1)) - 1);
    }
    else if (index == 1) s_mulaw = value >= 0.5f;
    else if (index == 2) s_dither = value >= 0.5f;
    else if (index == 3) s_gain = s_host->powf(10.0f, value * 0.05f);
    else if (index == 4) s_mix = value * 0.01f;
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0]) return 0;
    const float ln256 = 5.54517744f;
    for (uint32_t i = 0; i < samples; i++) {
        float d = s_dither ? noise() - noise() : 0.0f; // the same for both sides, so a mono sample stays mono
        for (uint8_t c = 0; c < channels && c < 2; c++) {
            if (!in[c] || !out[c]) continue;
            float dry = (float)in[c][i] * (1.0f / 32768.0f);
            float x = tw_clip(dry * s_gain, 1.0f);
            if (s_mulaw) {
                float a = x < 0.0f ? -x : x;
                a = s_host->logf(1.0f + 255.0f * a) * (1.0f / ln256);
                x = x < 0.0f ? -a : a;
            }
            x = tw_clip(tw_round(x * s_top + d), s_top) / s_top;
            if (s_mulaw) {
                float a = x < 0.0f ? -x : x;
                a = (s_host->expf(a * ln256) - 1.0f) * (1.0f / 255.0f);
                x = x < 0.0f ? -a : a;
            }
            out[c][i] = s_mix <= 0.0f ? in[c][i] : tw_pcm(dry + (x - dry) * s_mix);
        }
    }
    return (int32_t)samples;
}
