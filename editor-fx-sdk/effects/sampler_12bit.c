// PTFX_NAME: 12-Bit Sampler
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// TG-039. A 12-bit sampler with a choice of classic rates. "Speed" is the old memory trick: the record is played faster
// while sampling and slowed down again on playback, so fewer samples carry the sound. Pitch and length stay as they were.

#include "../twisted_hold.h"

const PluginParam PLUGIN_PARAMS[6] = {
    PTFX_PARAM_LIST("Rate", 0, "26.04k|32k|40k|15k|10k"),
    PTFX_PARAM_INT("Speed", 0.0f, 12.0f, 0.0f, 1.0f, "st"),
    PTFX_PARAM_FLOAT("Drive", 0.0f, 18.0f, 0.0f, 0.5f, "dB"),
    PTFX_PARAM_LIST("Input", 0, "Filtered|Raw"),
    PTFX_PARAM_INT("Cutoff", 1000.0f, 20000.0f, 20000.0f, 250.0f, "Hz"),
    PTFX_PARAM_INT("Bits", 10.0f, 13.0f, 12.0f, 1.0f, "")
};

static const PtfxHostApi* s_host;
static float s_rate, s_speed, s_drive, s_cutoff;
static uint8_t s_raw;
static TwBiquad s_in[2][2], s_out[2][2];
static TwHold s_hold[2];
static float s_steps;

static inline float quantise(float x) { return tw_clip(tw_round(x * s_steps), s_steps) / s_steps; }

static float effective_rate(void) { return s_rate * s_host->powf(2.0f, -s_speed / 12.0f); }

static void setup(void) {
    if (!s_host) return;
    float hz = effective_rate() * 0.45f;
    for (int c = 0; c < 2; c++) {
        tw_lowpass(&s_in[c][0], s_host, hz, 0.5412f);
        tw_lowpass(&s_in[c][1], s_host, hz, 1.3066f);
        tw_lowpass(&s_out[c][0], s_host, s_cutoff, 0.5412f);
        tw_lowpass(&s_out[c][1], s_host, s_cutoff, 1.3066f);
    }
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    host->memset(s_in, 0, sizeof(s_in));
    host->memset(s_out, 0, sizeof(s_out));
    host->memset(s_hold, 0, sizeof(s_hold));
    s_rate = 26040.0f; s_speed = 0.0f; s_drive = 1.0f; s_raw = 0; s_cutoff = 20000.0f; s_steps = 2047.0f;
    setup();
}

void plugin_set_param(uint8_t index, float value) {
    int n = (int)(value + 0.5f);
    if (index == 0) s_rate = n == 1 ? 32000.0f : n == 2 ? 40000.0f : n == 3 ? 15000.0f : n == 4 ? 10000.0f : 26040.0f;
    else if (index == 1) s_speed = value;
    else if (index == 2) s_drive = s_host->powf(10.0f, value * 0.05f);
    else if (index == 3) s_raw = value >= 0.5f;
    else if (index == 4) s_cutoff = value < 1000.0f ? 1000.0f : (value > 20000.0f ? 20000.0f : value);
    else if (index == 5) s_steps = (float)((1 << ((n < 10 ? 10 : (n > 13 ? 13 : n)) - 1)) - 1);
    setup();
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0]) return 0;
    float hold = (float)s_host->sample_rate / effective_rate();
    for (uint8_t c = 0; c < channels && c < 2; c++) {
        if (!in[c] || !out[c]) continue;
        for (uint32_t i = 0; i < samples; i++) {
            float x = (float)in[c][i] * (1.0f / 32768.0f);
            // the input stage bends before it clips; at 0 dB it is a straight wire
            if (s_drive > 1.0f) x = s_host->tanhf(x * s_drive);
            if (!s_raw) x = tw_biquad(&s_in[c][1], tw_biquad(&s_in[c][0], x));
            x = tw_hold(&s_hold[c], x, hold);
            if (s_cutoff < 20000.0f) x = tw_biquad(&s_out[c][1], tw_biquad(&s_out[c][0], x));
            out[c][i] = tw_pcm(x);
        }
    }
    return (int32_t)samples;
}
