#include "autoSample.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace auto_sample
{
namespace
{
constexpr uint32_t kBehind = 128;    // the Tracker moves a loop point by up to 64 samples to a zero: the same at both, if they look the same
constexpr uint32_t kWindow = 1024;
inline int mix(const Audio& a, uint32_t i) { return (a.left[i] + a.right[i]) / 2; }

// How much the windows before two places differ, 0 to 1 and more
float differs(const Audio& a, uint32_t x, uint32_t y, uint32_t step)
{
    float d = 0.0f, e = 1.0f;
    for (uint32_t i = 1; i <= kWindow; i += step)
    {
        const float p = (float)mix(a, x - i), q = (float)mix(a, y - i);
        d += (p - q) * (p - q);
        e += p * p + q * q;
    }
    return d / e;
}
} // namespace

int peak(const Audio& a, uint32_t from, uint32_t to)
{
    int most = 0;
    for (uint32_t i = from; i < to && i < a.length; i++)
        most = std::max({ most, std::abs((int)a.left[i]), std::abs((int)a.right[i]) });
    return most;
}

int humOf(const Audio& a, uint32_t quiet) { return std::max(peak(a, 0, quiet), 16); }

bool isOver(const Audio& a, int hum)
{
    constexpr uint32_t kFifth = kRate / 5;
    return a.length >= kFifth && peak(a, a.length - kFifth, a.length) <= hum + hum / 4 + 8;
}

Cut trim(const Audio& a, uint32_t quiet)
{
    Cut c;
    const int hum = humOf(a, quiet), gate = std::max(hum * 2, 64);
    uint32_t i = std::min(quiet, a.length);
    while (i < a.length && std::abs((int)a.left[i]) <= gate && std::abs((int)a.right[i]) <= gate)
        i++;
    if (i >= a.length)
        return c;
    c.heard = true;
    // back to where it came out of the hum, 5 ms at the most
    const uint32_t first = i > quiet + kRate / 200 ? i - kRate / 200 : std::min(quiet, i);
    const int small = std::max(hum + hum / 4, 16);
    while (i > first && (std::abs((int)a.left[i - 1]) > small || std::abs((int)a.right[i - 1]) > small))
        i--;
    c.from = i;
    uint32_t end = a.length;
    while (end > i + 1 && std::abs((int)a.left[end - 1]) <= gate && std::abs((int)a.right[end - 1]) <= gate)
        end--;
    c.to = std::min(a.length, end + kRate / 100);
    c.loudest = peak(a, c.from, c.to);
    return c;
}

void fadeOut(const Audio& a, uint32_t samples)
{
    samples = std::min(samples, a.length);
    for (uint32_t i = 0; i < samples; i++)
    {
        const uint32_t at = a.length - 1 - i;
        a.left[at] = (int16_t)((int64_t)a.left[at] * i / samples);
        if (a.right != a.left)
            a.right[at] = (int16_t)((int64_t)a.right[at] * i / samples);
    }
}

uint32_t place(uint16_t point, uint32_t length) { return (uint32_t)((float)point * ((float)length / 65535.0f)); }

Loop makeLoop(const Audio& a, uint32_t steadyFrom, uint32_t steadyTo)
{
    Loop loop;
    if (a.length < 4 * kWindow || a.length < kBehind + 1)
        return loop;
    steadyTo = std::min(steadyTo, a.length - kBehind);
    steadyFrom = std::max(steadyFrom, kWindow);
    if (steadyTo < steadyFrom + 4 * kWindow)
        return loop;
    const auto pointAt = [&](uint32_t at) { return (int)((uint64_t)at * 65535u / a.length); };
    const int end = std::min(pointAt(steadyTo), 65533);
    const uint32_t to = place((uint16_t)end, a.length);
    // Not shorter than a quarter of a second, or a third of what there is
    const uint32_t shortest = std::min<uint32_t>(kRate / 4, (to - steadyFrom) / 3);
    const uint32_t earliest = to - steadyFrom > 2u * kRate ? to - 2u * kRate : steadyFrom;
    struct Try
    {
        int point;
        float differs;
    } best[12];
    for (Try& t : best)
        t = { -1, 1e9f };
    for (int p = pointAt(earliest) + 1, last = pointAt(to - shortest); p <= last; p++)
    {
        const float d = differs(a, place((uint16_t)p, a.length), to, 13);
        Try* worst = std::max_element(best, best + 12, [](const Try& x, const Try& y) { return x.differs < y.differs; });
        if (d < worst->differs)
            *worst = { p, d };
    }
    float least = 1e9f;
    int from = -1;
    for (const Try& t : best)
    {
        if (t.point < 0)
            continue;
        if (const float d = differs(a, place((uint16_t)t.point, a.length), to, 1); d < least)
            least = d, from = t.point;
    }
    if (from < 2)
        return loop;
    const uint32_t start = place((uint16_t)from, a.length);
    // The blend: alike sounds add up plainly, others by power. The last samples are the beginning's own
    const uint32_t blend = std::min({ (uint32_t)kRate / 20, (to - start) / 2, start - kBehind });
    const bool alike = least < 0.5f;
    for (int16_t* side : { a.left, a.right })
    {
        for (uint32_t i = 0; i < blend + kBehind; i++)
        {
            const float x = i >= blend ? 1.0f : (float)i / (float)blend;
            const float in = alike ? x : sqrtf(x), out = alike ? 1.0f - x : sqrtf(1.0f - x);
            const uint32_t back = blend + kBehind - i;
            if (back > start)
                continue;
            const float v = (float)side[to - back] * out + (float)side[start - back] * in;
            side[to - back] = (int16_t)std::lround(std::clamp(v, -32768.0f, 32767.0f));
        }
        std::copy_n(side + start, std::min(kBehind, a.length - to), side + to);
        if (a.right == a.left)
            break;
    }
    loop.found = true;
    loop.differs = least;
    loop.from = (uint16_t)from;
    loop.to = (uint16_t)end;
    return loop;
}
} // namespace auto_sample
