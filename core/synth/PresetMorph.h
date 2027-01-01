#pragma once
// Twisted (TG-109): a sound between two others, parameter by parameter
#include <cmath>

namespace twisted_morph
{
// t: 0 is a, 1 is b. choice: a list, where nothing lies between two entries. NaN: not set
inline float between(float a, float b, float t, bool choice, float low, float high)
{
    if (t <= 0.0f || a == b)
        return a;
    if (t >= 1.0f)
        return b;
    if (choice || std::isnan(a) || std::isnan(b))
        return t < 0.5f ? a : b;
    const float x = a + (b - a) * t;
    // a few steps, such as octaves: also without being called a list
    if (high - low <= 16.0f && high - low > 1.0f && a == std::floor(a) && b == std::floor(b) && low == std::floor(low) && high == std::floor(high))
        return std::round(x);
    return x;
}
} // namespace twisted_morph
