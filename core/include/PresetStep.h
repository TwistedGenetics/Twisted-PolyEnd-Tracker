#pragma once
// Twisted (TG-103, 107): the arithmetic of the preset buttons and of Mutate for every synth, without the instrument screen.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace twisted_preset
{
// The next one that way that may be chosen, among `count` that begin at 0; `at` itself when there is none
template <typename Usable>
int step(int at, int way, int count, Usable usable)
{
    for (int i = at + way; i >= 0 && i < count; i += way)
        if (usable(i))
            return i;
    return at;
}

// How far a knob goes, 0 to 1 over its range: four in ten move, each by at most an eighth of the range, small moves more often.
// chance and by are 0 to 1, by 1/2 is no move. It turns round at the ends, so that a knob at its end does not stay there
inline float knob(float value, float chance, float by)
{
    if (chance >= 0.4f)
        return value;
    const float r = by * 2.0f - 1.0f;
    const float move = 0.125f * r * std::fabs(r);
    const float to = value + move;
    return std::clamp(to < 0.0f || to > 1.0f ? value - move : to, 0.0f, 1.0f);
}

// A switch: one in twelve changes, to one of its places (0 to last)
inline int choice(int value, int last, float chance, float which)
{
    return chance < 1.0f / 12.0f ? std::clamp(static_cast<int>(which * static_cast<float>(last + 1)), 0, last) : value;
}
} // namespace twisted_preset
