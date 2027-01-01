#pragma once
// Twisted (TG-115): the shape of an envelope from its knobs, for the synth screens. Every synth names them the same way:
// "Attack", "Filter Attack", "Amp Env Sustain", "Decay/Release". It shows the knobs, not milliseconds
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <strings.h>

namespace twisted_envelope
{
enum Knob : int8_t { kNone = -1, kAttack, kDecay, kSustain, kRelease, kKnobs };
inline constexpr const char* kWords[kKnobs] = { "Attack", "Decay", "Sustain", "Release" };

// Which knob a name is, and how long the part before its word is: "Filter Attack" is kAttack, 7
inline Knob knobOf(const char* name, size_t& before)
{
    const size_t n = strlen(name);
    if (n >= 13 && strcasecmp(name + n - 13, "Decay/Release") == 0)
    {
        before = n - 13;
        return kDecay;
    }
    for (int k = 0; k < kKnobs; k++)
    {
        const size_t w = strlen(kWords[k]);
        if (n >= w && strcasecmp(name + n - w, kWords[k]) == 0 && (n == w || name[n - w - 1] == ' '))
        {
            before = n - w;
            return static_cast<Knob>(k);
        }
    }
    return kNone;
}

struct Shape
{
    float knob[kKnobs] = { 0, 0, 0, 0 }; // 0 to 1
    bool there[kKnobs] = {};
    int count() const { return there[0] + there[1] + there[2] + there[3]; }

    // Without Sustain it falls to nothing with its decay; without Decay it stays at the top until the release
    void points(int8_t* to, int n) const // 0 to 127
    {
        const float level = there[kSustain] ? knob[kSustain] : there[kDecay] ? 0.0f : 1.0f;
        const int top = static_cast<int>(std::lround(0.3f * knob[kAttack] * static_cast<float>(n - 1))); // one of the points
        const float a = static_cast<float>(top) / static_cast<float>(n - 1);
        const float d = there[kDecay] ? 0.05f + 0.25f * knob[kDecay] : 0.0f, r = 0.02f + 0.23f * (there[kRelease] ? knob[kRelease] : 0.0f);
        for (int i = 0; i < n; i++)
        {
            const float x = static_cast<float>(i) / static_cast<float>(n - 1);
            float y = level;
            if (i == top)
                y = 1.0f;
            else if (i < top)
                y = x / a;
            else if (x < a + d)
                y = 1.0f - (1.0f - level) * (x - a) / d;
            else if (x > 1.0f - r)
                y = level * (1.0f - x) / r;
            to[i] = static_cast<int8_t>(std::lround(std::clamp(y, 0.0f, 1.0f) * 127.0f));
        }
    }
    uint8_t middle(Knob k) const // where the part that this knob makes is, 0 to 127
    {
        const float a = 0.3f * knob[kAttack], d = there[kDecay] ? 0.05f + 0.25f * knob[kDecay] : 0.0f, r = 0.02f + 0.23f * (there[kRelease] ? knob[kRelease] : 0.0f);
        const float x = k == kAttack ? a / 2 : k == kDecay ? a + d / 2 : k == kSustain ? (a + d + 1.0f - r) / 2 : 1.0f - r / 2;
        return static_cast<uint8_t>(std::lround(x * 127.0f));
    }
};
} // namespace twisted_envelope
