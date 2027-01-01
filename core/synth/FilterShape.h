#pragma once
// Twisted (TG-116): a picture of a filter from its knobs, for the synth screens: where it cuts, how high its peak is, and low,
// band or high pass. As the envelope's, it shows the knobs and not decibels: each synth has a filter of its own
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <strings.h>

namespace twisted_filter
{
enum Knob : int8_t { kNone = -1, kCutoff, kPeak, kMorph };

// "Cutoff", "Filter Cutoff", "RESO" ... not "LFO > Cutoff"
inline Knob knobOf(const char* name)
{
    if (strncasecmp(name, "Filter ", 7) == 0)
        name += 7;
    if (strcasecmp(name, "Cutoff") == 0)
        return kCutoff;
    if (strcasecmp(name, "Resonance") == 0 || strcasecmp(name, "Reso") == 0)
        return kPeak;
    return strcasecmp(name, "Morph") == 0 ? kMorph : kNone;
}

// cutoff, peak: 0 to 1. kind: 0 low pass, 0.5 band pass, 1 high pass, and between them. to: 0 to 127, 80 is unchanged
inline void points(float cutoff, float peak, float kind, int8_t* to, int n)
{
    const float q = 0.7071f * std::pow(20.0f, std::clamp(peak, 0.0f, 1.0f));
    for (int i = 0; i < n; i++)
    {
        const float w = std::exp2(10.0f * (static_cast<float>(i) / static_cast<float>(n - 1) - std::clamp(cutoff, 0.0f, 1.0f))); // ten octaves wide
        const float below = 1.0f / std::hypot(1.0f - w * w, w / q), low = below, band = below * w, high = below * w * w;
        const float k = std::clamp(kind, 0.0f, 1.0f) * 2.0f, level = k < 1.0f ? low + (band - low) * k : band + (high - band) * (k - 1.0f);
        to[i] = static_cast<int8_t>(std::lround(std::clamp(80.0f + 32.0f * std::log10(level + 1e-6f), 0.0f, 127.0f)));
    }
}
} // namespace twisted_filter
