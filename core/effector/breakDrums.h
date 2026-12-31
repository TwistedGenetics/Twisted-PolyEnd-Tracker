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

struct DrumSound
{
    Drum kind = Drum::other;
    float level = 0.0f; // of its beginning, 0 to 1
};

// Listens to the first 80 ms: a kick is mostly bass, a hat has neither bass nor body, a snare has body and noise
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
    void make(const DrumSound* sound, int slices)
    {
        float loudest = 0.0f;
        for (int i = 0; i < slices; i++)
            if (sound[i].kind == Drum::snare && sound[i].level > loudest)
                loudest = sound[i].level;
        for (int i = 0; i < slices; i++)
            switch (sound[i].kind)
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

// What plays at this step. The first take begins with the first kick and snare of the break, each other one deals them anew
inline TemplateNote templateNote(const Kit& kit, int which, int step, uint32_t take)
{
    const char* const steps = kTemplates[which].steps;
    const int at = step % kTemplateSteps;
    const char c = steps[at];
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
        before += steps[i] == c;
    uint32_t pick = before;
    if (take > 0)
    {
        uint32_t h = (take * 32 + at) * 0x9E3779B1u;
        h ^= h >> 15;
        h *= 0x85EBCA77u;
        pick = h ^ (h >> 13);
    }
    note.slice = (int8_t)kit.slice[drum][pick % kit.count[drum]];
    return note;
}
} // namespace breaklab

#endif // EFFECTOR_BREAKDRUMS_H_
