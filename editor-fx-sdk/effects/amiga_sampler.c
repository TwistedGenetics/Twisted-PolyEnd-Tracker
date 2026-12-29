// PTFX_NAME: Amiga Sampler
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// TG-037. 8-bit samples held at a rate the Amiga's Paula chip can play (PAL clock / period), then the computer's own
// output filters. "Period" is the number trackers show: 428 = C-2, 214 = C-3 (16574 Hz), 124 = the fastest.

#include "../twisted_hold.h"

const PluginParam PLUGIN_PARAMS[5] = {
    PTFX_PARAM_INT("Period", 124.0f, 856.0f, 214.0f, 1.0f, ""),
    PTFX_PARAM_LIST("Input", 0, "Raw|Filtered"),
    PTFX_PARAM_LIST("Output", 0, "A500|A1200|Off"),
    PTFX_PARAM_LIST("LED", 0, "Off|On"),
    PTFX_PARAM_FLOAT("Gain", 0.0f, 18.0f, 0.0f, 0.5f, "dB")
};

static const PtfxHostApi* s_host;
static float s_period, s_gain;
static uint8_t s_filtered, s_output, s_led;
static TwBiquad s_in[2][2], s_ledf[2];
static TwHold s_hold[2];
static float s_rc[2];
static float s_rc_coeff;

static inline float quantise(float x) { return tw_clip(tw_round(x * 127.0f), 127.0f) * (1.0f / 127.0f); }

static void setup(void) {
    if (!s_host) return;
    float rate = 3546895.0f / s_period;
    if (rate > 28604.0f) rate = 28604.0f;
    for (int c = 0; c < 2; c++) {
        tw_lowpass(&s_in[c][0], s_host, rate * 0.45f, 0.5412f);
        tw_lowpass(&s_in[c][1], s_host, rate * 0.45f, 1.3066f);
        tw_lowpass(&s_ledf[c], s_host, 3275.0f, 0.7071f);
    }
    // the A500's fixed RC filter, about 4.4 kHz; the A1200's is above 20 kHz and is left out
    s_rc_coeff = 1.0f - s_host->expf(-6.28318531f * 4421.0f / (float)s_host->sample_rate);
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    host->memset(s_in, 0, sizeof(s_in));
    host->memset(s_ledf, 0, sizeof(s_ledf));
    host->memset(s_hold, 0, sizeof(s_hold));
    s_rc[0] = s_rc[1] = 0.0f;
    s_period = 214.0f; s_gain = 1.0f; s_filtered = 0; s_output = 0; s_led = 0;
    setup();
}

void plugin_set_param(uint8_t index, float value) {
    if (index == 0) s_period = value < 124.0f ? 124.0f : (value > 856.0f ? 856.0f : value);
    else if (index == 1) s_filtered = value >= 0.5f;
    else if (index == 2) s_output = (uint8_t)(value + 0.5f);
    else if (index == 3) s_led = value >= 0.5f;
    else if (index == 4) s_gain = s_host->powf(10.0f, value * 0.05f);
    if (index == 0) setup();
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0]) return 0;
    float hold = (float)s_host->sample_rate * s_period / 3546895.0f;
    for (uint8_t c = 0; c < channels && c < 2; c++) {
        if (!in[c] || !out[c]) continue;
        for (uint32_t i = 0; i < samples; i++) {
            float x = (float)in[c][i] * (1.0f / 32768.0f) * s_gain;
            if (s_filtered) x = tw_biquad(&s_in[c][1], tw_biquad(&s_in[c][0], x));
            x = tw_hold(&s_hold[c], x, hold);
            if (s_output == 0) { s_rc[c] += s_rc_coeff * (x - s_rc[c]); x = s_rc[c]; }
            if (s_led) x = tw_biquad(&s_ledf[c], x);
            out[c][i] = tw_pcm(x);
        }
    }
    return (int32_t)samples;
}
