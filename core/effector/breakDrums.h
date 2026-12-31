#ifndef EFFECTOR_BREAKDRUMS_H_
#define EFFECTOR_BREAKDRUMS_H_

// Twisted: which drum a slice is (TG-014) and patterns that are played with a break's own drums (TG-030). No Tracker code in
// here: tools/fx/test_break_drums.cpp runs the same source on a computer.

#include "breakCore.h"

namespace breaklab
{
enum class Drum : uint8_t
{
    other,
    kick,
    snare,
    hat,
};

// What is heard of one slice: how strong four bands are in its first 80 ms, and how strong they were just before it. The
// tail of the kick before is no part of a hat
struct DrumSound
{
    Drum kind = Drum::other;
    float level = 0.0f; // of its beginning, 0 to 1
    Drum alone = Drum::other; // what it would be without the others
    float now[4] = {}, before[4] = {}; // the mean power below 130 Hz, to 600 Hz, to 3 kHz, above
    float attack = 0.0f;               // the first 20 ms against the whole, as power
};

// One drum by itself, from its first 80 ms: a kick is mostly bass, a hat has neither bass nor body, a snare has body and noise
inline DrumSound listenToDrum(const int16_t* x, uint32_t length, float rate)
{
    const uint32_t most = (uint32_t)(rate * 0.08f), n = length < most ? length : most;
    const float bass = 1.0f - expf(-6.2831853f * 130.0f / rate), body = 1.0f - expf(-6.2831853f * 1100.0f / rate);
    float a = 0.0f, b = 0.0f, c = 0.0f, d = 0.0f, low = 0.0f, body2 = 0.0f, high = 0.0f, all = 0.0f;
    for (uint32_t i = 0; i < n; i++)
    {
        const float v = (float)x[i] * (1.0f / 32768.0f);
        a += bass * (v - a);
        b += bass * (a - b);
        c += body * (v - c);
        d += body * (c - d);
        low += b * b;
        body2 += d * d; // with the bass
        high += (v - d) * (v - d);
        all += v * v;
    }
    DrumSound r;
    r.level = n > 0 ? sqrtf(all / (float)n) : 0.0f;
    if (n < 200 || r.level < 0.0008f)
        return r;
    if (low > 0.27f * body2 && low > 0.06f * all)
        r.kind = Drum::kick;
    else if (body2 < 0.16f * (body2 + high))
        r.kind = Drum::hat;
    else
        r.kind = Drum::snare;
    return r;
}

constexpr int kDrumFeatures = 14, kDrumUnits = 8; // a very small network
#ifndef TW_DRUM_WEIGHTS
// Fitted to 8,000 made-up breaks (tools/fx/fit_break_drums.py): hats over the drums, tails, rooms, noise, dull, thin, overdriven, dry, half the rate
constexpr float kDrumIn[kDrumUnits][kDrumFeatures] = {
    { -0.26f, 1.14f, 0.70f, -1.47f, 1.06f, 0.58f, 0.51f, -0.85f, -0.38f, 0.16f, 0.68f, -0.06f, 0.23f, 0.23f },
    { -0.17f, -0.20f, -1.10f, 0.27f, 0.32f, -0.07f, -0.10f, -0.57f, 1.01f, 0.48f, -0.20f, -1.07f, -0.42f, 0.31f },
    { 1.15f, -0.56f, 1.91f, -1.22f, -0.21f, -0.57f, 0.70f, 0.48f, -0.59f, -0.47f, 0.66f, 0.40f, -0.79f, -1.20f },
    { -0.33f, -1.11f, 1.48f, 1.18f, 0.79f, -0.71f, 0.66f, 0.44f, 0.03f, -0.32f, 1.14f, 0.31f, -0.12f, -0.25f },
    { -0.99f, -0.33f, -0.51f, -0.45f, 0.02f, 0.06f, -0.84f, -1.08f, -0.48f, -0.92f, 1.16f, 0.20f, -0.51f, -0.64f },
    { 0.11f, -0.80f, 1.78f, -0.59f, 0.04f, -0.57f, 2.12f, 0.25f, -0.01f, 0.31f, 0.81f, -0.27f, -0.16f, 1.56f },
    { -0.45f, -0.52f, 1.27f, -0.48f, -0.29f, -0.25f, 0.03f, -0.07f, 0.16f, -0.25f, -0.09f, -3.00f, 0.20f, -1.72f },
    { -0.30f, 0.70f, 0.49f, 0.76f, -0.77f, 0.67f, 0.38f, 0.45f, -0.52f, 0.19f, 0.40f, 0.15f, -0.61f, 0.83f },
};
constexpr float kDrumOut[3][kDrumUnits + 1] = {
    { 1.59f, 0.52f, 0.48f, -2.57f, -0.96f, 2.97f, -2.12f, 2.09f, -0.73f },
    { -2.26f, -1.58f, 2.19f, 2.81f, -1.86f, -2.37f, -1.41f, -1.77f, -1.10f },
    { 0.64f, 1.06f, -2.68f, -0.27f, 2.83f, -0.58f, 3.54f, -0.34f, 1.87f },
};
#endif

// The drums of a break are told apart by each other: its kicks are what has the most bass in *this* break, however dull or
// thin it was recorded. One slice alone goes by the balance of its own bands
inline void drumFeatures(const DrumSound& d, const float* most, float* f)
{
    const auto db = [](float a, float b) // tenths of a decade, held within what matters
    {
        const float v = 10.0f * log10f((a + 1e-9f) / (b + 1e-9f));
        return v < -30.0f ? -3.0f : v > 30.0f ? 3.0f : v * 0.1f;
    };
    float all = 0.0f;
    for (float p : d.now)
        all += p;
    f[0] = 1.0f;
    for (int b = 0; b < 4; b++)
    {
        f[1 + b] = db(d.now[b], all);
        f[5 + b] = db(d.now[b], most[b]);
        const float onset = db(d.now[b], d.before[b]);
        f[9 + b] = onset > 1.5f ? 1.5f : onset;
    }
    f[13] = db(d.attack, all);
}

inline void nameDrums(DrumSound* d, int count)
{
    float most[4] = {};
    for (int i = 0; i < count; i++)
        for (int b = 0; b < 4; b++)
            most[b] = d[i].now[b] > most[b] ? d[i].now[b] : most[b];
    for (int i = 0; i < count; i++)
    {
        d[i].kind = Drum::other;
        if (d[i].level < 0.0008f)
            continue;
        if (count < 4) // nothing to compare with
        {
            d[i].kind = d[i].alone;
            continue;
        }
        float f[kDrumFeatures], best = 0.0f;
        drumFeatures(d[i], most, f);
        float unit[kDrumUnits] = {};
        for (int u = 0; u < kDrumUnits; u++)
        {
            for (int j = 0; j < kDrumFeatures; j++)
                unit[u] += kDrumIn[u][j] * f[j];
            unit[u] = tanhf(unit[u]);
        }
        for (int k = 0; k < 3; k++)
        {
            float sum = kDrumOut[k][kDrumUnits];
            for (int j = 0; j < kDrumUnits; j++)
                sum += kDrumOut[k][j] * unit[j];
            if (k == 0 || sum > best)
            {
                best = sum;
                d[i].kind = (Drum)(k + 1);
            }
        }
    }
}

// history: how many samples before x may be read. The kind comes from nameDrums()
inline DrumSound hearDrum(const int16_t* x, uint32_t length, uint32_t history, float rate)
{
    const uint32_t most = (uint32_t)(rate * 0.08f), n = length < most ? length : most, first = (uint32_t)(rate * 0.02f);
    const uint32_t early = history < first ? history : first;
    float hold[3], a[3] = {}, b[3] = {};
    const float edge[3] = { 130.0f, 600.0f, 3000.0f };
    for (int k = 0; k < 3; k++)
        hold[k] = 1.0f - expf(-6.2831853f * edge[k] / rate);
    DrumSound r;
    float all = 0.0f;
    for (int64_t i = -(int64_t)early; i < (int64_t)n; i++)
    {
        const float v = (float)x[i] * (1.0f / 32768.0f);
        float under = 0.0f, power[4];
        for (int k = 0; k < 3; k++)
        {
            a[k] += hold[k] * (v - a[k]);
            b[k] += hold[k] * (a[k] - b[k]);
            power[k] = (b[k] - under) * (b[k] - under);
            under = b[k];
        }
        power[3] = (v - under) * (v - under);
        for (int k = 0; k < 4; k++)
            (i < 0 ? r.before : r.now)[k] += power[k];
        if (i >= 0)
            all += v * v;
        if (i >= 0 && i < (int64_t)first)
            r.attack += power[0] + power[1] + power[2] + power[3];
    }
    if (n < 200)
        return DrumSound();
    for (int k = 0; k < 4; k++)
    {
        r.now[k] /= (float)n;
        r.before[k] = early > 0 ? r.before[k] / (float)early : 0.0f;
    }
    r.attack /= (float)first;
    r.level = sqrtf(all / (float)n);
    r.alone = listenToDrum(x, length, rate).kind;
    return r;
}

//------------------------------------------------------------------------------ TG-030
// Two bars of 1/16. K kick, S snare, H hat, g quiet snare
constexpr int kTemplateSteps = 32;
constexpr int kTemplateCount = 8;
struct Template
{
    const char* name;
    const char* steps;
};
constexpr Template kTemplates[kTemplateCount] = {
    { "Two-Step", "K.H.S.H.H.K.S.H.K.H.S.HgH.K.S.gH" },
    { "Jungle", "K.HKS.gHK.gKSgH.K.HgSgKH.gK.SgSg" },
    { "Rollers", "K.HgS.HKHgK.SgHgK.HgS.HgKgK.SgHK" },
    { "Steppers", "K.H.S.H.K.H.S.H.K.H.S.HgK.HKS.Hg" },
    { "Half-Time", "K.H.H.H.S.H.HgK.K.HKH.H.S.HgH.gg" },
    { "Techstep", "K.H.S.HK..H.S.H.K.H.S.HK.KH.S.HS" },
    { "Garage", "K..HS.gH.HK.S.HgK.gHS..HK.KgS.Hg" },
    { "Edits", "K.KKSgSgHHK.S.SSKgK.SSH.gKKgSSSS" },
};

// The drums of a break, ready to be dealt out
struct Kit
{
    uint8_t slice[4][kMaxSlices], count[4] = {}; // kicks, loud snares, hats, quiet snares

    void add(int which, int s) { slice[which][count[which]++] = (uint8_t)s; }
    // kinds: with those chosen by hand; else as they were heard
    void make(const DrumSound* sound, int slices, const uint8_t* kinds = nullptr)
    {
        const auto kind = [&](int i) { return kinds != nullptr ? (Drum)kinds[i] : sound[i].kind; };
        float loudest = 0.0f;
        for (int i = 0; i < slices; i++)
            if (kind(i) == Drum::snare && sound[i].level > loudest)
                loudest = sound[i].level;
        for (int i = 0; i < slices; i++)
            switch (kind(i))
            {
                case Drum::kick: add(0, i); break;
                case Drum::snare: add(sound[i].level > 0.5f * loudest ? 1 : 3, i); break;
                case Drum::hat: add(2, i); break;
                default: break;
            }
    }
};

struct TemplateNote
{
    int8_t slice = -1; // -1: nothing here
    int8_t volume = -1; // %; -1: as the instrument
};

// Every second take has a fill in the last half bar of every four: that of "Edits"
constexpr int kFillLength = 8;
inline char templateStep(int which, int step, uint32_t take)
{
    const bool fill = (take & 1) != 0 && step % 64 >= 64 - kFillLength;
    return kTemplates[fill ? kTemplateCount - 1 : which].steps[step % kTemplateSteps];
}

// What plays at this step. The first take begins with the first kick and snare of the break, each other one deals them anew
inline TemplateNote templateNote(const Kit& kit, int which, int step, uint32_t take)
{
    const int at = step % kTemplateSteps;
    const char c = templateStep(which, step, take);
    int drum = c == 'K' ? 0 : c == 'S' ? 1 : c == 'H' ? 2 : c == 'g' ? 3 : -1;
    TemplateNote note;
    if (drum < 0)
        return note;
    if (drum == 3 && kit.count[3] == 0) // no quiet snare in this break: a loud one, played quietly
    {
        drum = 1;
        note.volume = 30;
    }
    if (kit.count[drum] == 0)
        return TemplateNote();
    uint32_t before = 0; // how often this drum came before
    for (int i = 0; i < at; i++)
        before += kTemplates[which].steps[i] == c;
    uint32_t pick = before;
    if (take > 0)
    {
        uint32_t h = (take * 64 + step % 64) * 0x9E3779B1u;
        h ^= h >> 15;
        h *= 0x85EBCA77u;
        pick = h ^ (h >> 13);
    }
    note.slice = (int8_t)kit.slice[drum][pick % kit.count[drum]];
    return note;
}
} // namespace breaklab

#endif // EFFECTOR_BREAKDRUMS_H_
