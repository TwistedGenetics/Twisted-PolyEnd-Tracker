#pragma once
// Twisted (TG-013): the check by which an instrument file knows its slices behind the first 48 (MoreSlices.h)
#include <cstdint>

namespace MoreSlices
{
// count: of all slices, more than 48. others: those from 49
inline uint16_t checkOf(int count, const uint16_t* others)
{
    uint32_t h = 2166136261u ^ static_cast<uint32_t>(count);
    for (int k = 0; k < count - 48; k++)
    {
        h = (h ^ (others[k] & 255u)) * 16777619u;
        h = (h ^ static_cast<uint32_t>(others[k] >> 8)) * 16777619u;
    }
    return static_cast<uint16_t>(h ^ h >> 16);
}
} // namespace MoreSlices
