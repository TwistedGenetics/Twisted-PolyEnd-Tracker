// PTFX_NAME: Wavetable Morph
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO
// PTFX_SCRATCH: 0

// Twisted (TG-056): from this wavetable to another one on the card. Every wave is mixed with the wave at the same place of the
// other table, which may have more or fewer waves. The mix goes from First to Last over the table: 0 to 100 turns one into the
// other, 50 and 50 is half of each all the way. Turn moves the other's waves so that the two lowest harmonics lie together;
// without it they can cancel each other. Waves: how many this table has, where it is not as many as the other. Level makes them equally loud first. First and Last 0, or no file: the original.
#include "twisted_osc.h"

const PluginParam PLUGIN_PARAMS[7] = {
    PTFX_PARAM_FILE("Table",  ".wav"),
    PTFX_PARAM_INT ("First",  0.0f, 100.0f, 0.0f, 1.0f, "%"),
    PTFX_PARAM_INT ("Last",   0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_LIST("Wave",   3, "256|512|1024|2048"),
    PTFX_PARAM_LIST("Turn",   1, "Off|On"),
    PTFX_PARAM_LIST("Level",  1, "As it is|Same"),
    PTFX_PARAM_LIST("Waves",  0, "As Table|8|16|32|64|128|256")
};
// As in drum_bus.c: lowest, highest and first value of each
static const float kRange[7][3] = { { 0.0f, 1.0f, 0.0f }, { 0.0f, 100.0f, 0.0f }, { 0.0f, 100.0f, 100.0f }, { 0.0f, 3.0f, 3.0f }, { 0.0f, 1.0f, 1.0f }, { 0.0f, 1.0f, 1.0f }, { 0.0f, 6.0f, 0.0f } };

static const PtfxHostApi* s_host;
static float s_par[7], s_gain;
static const int16_t* s_other;
static uint32_t s_frames, s_done, s_turn;
static uint8_t s_channels;

static void refresh(void) {
    s_other = 0; s_frames = 0; s_channels = 0;
    if (s_host->get_secondary_sample) s_other = s_host->get_secondary_sample(&s_frames, &s_channels);
    if (!s_other || s_channels == 0) s_frames = 0;
}

void plugin_init(void* scratch_mem, uint32_t scratch_size, const PtfxHostApi* host) {
    (void)scratch_mem; (void)scratch_size;
    s_host = host;
    for (int i = 0; i < 7; i++) s_par[i] = kRange[i][2];
    s_done = s_turn = 0; s_gain = 1.0f;
    refresh();
}

void plugin_set_param(uint8_t index, float value) {
    if (index == 0) refresh();
    else if (index < 7) s_par[index] = tw_limit(value, kRange[index][0], kRange[index][1]);
}

// The other table at a place between two of its waves, one side of it or the middle
static float other(uint32_t wave, uint32_t size, uint32_t i, uint32_t side) {
    i = (i + s_turn) & (size - 1u);
    return (float)s_other[(wave * size + i) * s_channels + (side < s_channels ? side : 0u)] * (1.0f / 32768.0f);
}

typedef struct { float sine, cosine, power; } Lowest; // the lowest harmonic of a wave, and how loud the wave is

static void look(Lowest* r, float x, uint32_t i, uint32_t size) {
    const float a = 6.28318531f * (float)i / (float)size;
    r->sine += x * s_host->sinf(a); r->cosine += x * s_host->cosf(a); r->power += x * x;
}

static float angle(const Lowest* l) { // in turns, 0 to 1
    const float s = l->sine, c = l->cosine, as = s < 0.0f ? -s : s, ac = c < 0.0f ? -c : c;
    if (as + ac < 1e-6f) return 0.0f;
    const float r = as < ac ? as / ac : ac / as, r2 = r * r; // arc tangent, within 0.0001 of a turn
    float t = r * (0.9998660f + r2 * (-0.3302995f + r2 * (0.1801410f + r2 * (-0.0851330f + r2 * 0.0208351f)))) * 0.15915494f;
    if (as > ac) t = 0.25f - t;
    if (c < 0.0f) t = 0.5f - t;
    if (s < 0.0f) t = -t;
    return t < 0.0f ? t + 1.0f : t;
}

int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
    if (!in || !out || !in[0] || !out[0] || channels == 0) return 0;
    const int n = channels > 1 && in[1] && out[1] ? 2 : 1;
    const uint32_t size = 256u << (uint32_t)(s_par[3] + 0.5f), theirs = s_frames / size;
    const uint32_t waves = s_par[6] < 0.5f ? theirs : 4u << (uint32_t)(s_par[6] + 0.5f); // of this table: an effect is not told its length
    if (theirs == 0 || (s_par[1] == 0.0f && s_par[2] == 0.0f)) {
        for (int c = 0; c < n; c++) for (uint32_t i = 0; i < samples; i++) out[c][i] = in[c][i];
        s_done += samples;
        return (int32_t)samples;
    }
    uint32_t from = 0, to = 0;
    float part = 0.0f, mix = 0.0f;
    for (uint32_t i = 0; i < samples; i++, s_done++) {
        const uint32_t at = s_done & (size - 1u);
        if (at == 0 || i == 0) {
            uint32_t wave = s_done / size;
            if (wave >= waves) wave = waves - 1u;
            const float place = waves > 1u ? (float)wave / (float)(waves - 1u) : 0.0f, where = place * (float)(theirs - 1u);
            from = (uint32_t)where;
            if (from >= theirs) from = theirs - 1u;
            to = from + 1u < theirs ? from + 1u : from;
            part = where - (float)from;
            mix = (s_par[1] + (s_par[2] - s_par[1]) * place) * 0.01f;
            if (at == 0 && i + size <= samples) { // the whole wave is here (blocks are whole waves, except the last one)
                Lowest a = { 0.0f, 0.0f, 0.0f }, b = { 0.0f, 0.0f, 0.0f };
                s_turn = 0;
                for (uint32_t k = 0; k < size; k++) {
                    look(&a, (float)in[0][i + k] * (1.0f / 32768.0f), k, size);
                    const float x = other(from, size, k, 0);
                    look(&b, x + (other(to, size, k, 0) - x) * part, k, size);
                }
                float turn = angle(&b) - angle(&a); // the cosine's part first: so an angle falls as a wave begins later
                if (turn < 0.0f) turn += 1.0f;
                s_turn = s_par[4] > 0.5f ? (uint32_t)(turn * (float)size + 0.5f) : 0u;
                // both as loud as the one that is to be heard: a silent wave stays silent
                s_gain = s_par[5] > 0.5f && a.power > 1e-6f * (float)size && b.power > 1e-6f * (float)size ? s_host->sqrtf(a.power / b.power) : 1.0f;
            }
        }
        for (int c = 0; c < n; c++) {
            const float x = other(from, size, at, (uint32_t)c), y = (x + (other(to, size, at, (uint32_t)c) - x) * part) * s_gain, dry = (float)in[c][i] * (1.0f / 32768.0f);
            out[c][i] = mix == 0.0f ? in[c][i] : tw_out(dry + (y - dry) * mix);
        }
    }
    return (int32_t)samples;
}
