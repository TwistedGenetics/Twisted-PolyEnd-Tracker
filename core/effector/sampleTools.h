#ifndef EFFECTOR_SAMPLETOOLS_H_
#define EFFECTOR_SAMPLETOOLS_H_

// Twisted: the arithmetic of the sample clean-up tools (TG-064, 066, 067, 068). No Tracker code in here, so
// tools/fx/test_sample_tools.cpp runs the same source on a computer. Nothing here allocates memory.

#include <math.h>
#include <stdint.h>

namespace sampletools
{
inline int16_t toPcm(float x)
{
    if (x >= 32767.0f)
        return 32767;
    if (x <= -32768.0f)
        return -32768;
    return (int16_t)(x < 0.0f ? x - 0.5f : x + 0.5f);
}

inline int absolute(int x)
{
    return x < 0 ? -x : x;
}

//------------------------------------------------------------------------------ TG-067 DC offset
inline float mean(const int16_t* x, uint32_t length)
{
    int64_t sum = 0;
    for (uint32_t i = 0; i < length; i++)
        sum += x[i];
    return length > 0 ? (float)((double)sum / (double)length) : 0.0f;
}

// Takes the mean away, and with cutHz above 0 also any slower drift (one pole, started on the mean of the first
// part so that it adds no thump of its own). Runs in blocks.
struct DcRemover
{
    float offset = 0.0f, drift = 0.0f, coeff = 0.0f;

    void start(const int16_t* x, uint32_t length, float cutHz, float sampleRate)
    {
        offset = mean(x, length);
        coeff = cutHz > 0.0f ? 1.0f - expf(-6.2831853f * cutHz / sampleRate) : 0.0f;
        const uint32_t first = (uint32_t)(sampleRate / 20.0f);
        drift = coeff > 0.0f ? mean(x, length < first ? length : first) - offset : 0.0f;
    }
    void process(const int16_t* in, int16_t* out, uint32_t count)
    {
        for (uint32_t i = 0; i < count; i++)
        {
            const float x = in[i] - offset;
            drift += coeff * (x - drift);
            out[i] = toPcm(x - drift);
        }
    }
};

//------------------------------------------------------------------------------ TG-068 tail trimmer
// The length to keep: up to the last sample above the threshold on any channel, and keep more samples.
inline uint32_t tailLength(const int16_t* const* x, int channels, uint32_t length, int threshold, uint32_t keep)
{
    uint32_t last = 0;
    for (int c = 0; c < channels; c++)
    {
        uint32_t i = length;
        while (i > last && absolute(x[c][i - 1]) <= threshold)
            i--;
        if (i > last)
            last = i;
    }
    if (last == 0) // nothing above the threshold: not a tail, leave it alone
        return length;
    return length - last > keep ? last + keep : length;
}

// The gain of the last fade samples of a sound: 1 down to 0 on the very last sample.
inline float fadeOutGain(uint32_t index, uint32_t length, uint32_t fade)
{
    const uint32_t left = length - 1 - index;
    return left >= fade ? 1.0f : (float)left / (float)fade;
}

//------------------------------------------------------------------------------ TG-064 loop crossfade
// The selection is the loop. If there is sound in front of it, the end of the loop is blended into that sound, so the
// jump back to the start continues it, and the length stays. With nothing in front, the end is blended over the start
// and the loop gets shorter by the crossfade.
struct LoopCrossfade
{
    const int16_t* loop = nullptr;
    uint32_t length = 0, fade = 0;
    bool usesLeadIn = false, equalPower = false;

    // before: samples of the same sound in front of the loop. Returns the new length.
    uint32_t start(const int16_t* x, uint32_t loopLength, uint32_t before, uint32_t wantedFade, bool power)
    {
        loop = x;
        length = loopLength;
        equalPower = power;
        usesLeadIn = before > 0;
        fade = wantedFade;
        if (fade > length / 2)
            fade = length / 2;
        if (usesLeadIn && fade > before)
            fade = before;
        return usesLeadIn ? length : length - fade;
    }
    int16_t at(uint32_t i) const
    {
        const uint32_t end = length - fade;
        if (usesLeadIn)
        {
            if (i < end)
                return loop[i];
            return blend(loop[i], loop[(int32_t)i - (int32_t)length], i - end + 1);
        }
        return i < fade ? blend(loop[end + i], loop[i], i) : loop[i];
    }

  private:
    int16_t blend(int16_t from, int16_t to, uint32_t step) const
    {
        const float w = (float)step / (float)fade;
        if (equalPower)
            return toPcm(from * cosf(w * 1.5707963f) + to * sinf(w * 1.5707963f));
        return toPcm(from + ((float)to - (float)from) * w);
    }
};

//------------------------------------------------------------------------------ TG-066 de-click
// A click is a few samples that don't fit a curve through their neighbours, in sound that is smooth before and after.
// A drum hit is rough for much longer than a click, so it is left alone.
constexpr int kDeclickContext = 48;  // samples looked at on each side
constexpr int kDeclickMaxWidth = 24; // the widest click that is repaired

struct Click
{
    uint32_t first, last;
};

// How far x[i] is from the curve through its neighbours
inline int bend(const int16_t* x, uint32_t length, int64_t i)
{
    if (i < 1 || i + 1 >= (int64_t)length)
        return 0;
    return absolute(x[i - 1] - 2 * x[i] + x[i + 1]);
}

inline int averageBend(const int16_t* x, uint32_t length, int64_t from, int count)
{
    int64_t sum = 0;
    int n = 0;
    for (int64_t i = from; i < from + count; i++)
        if (i >= 1 && i + 1 < (int64_t)length)
        {
            sum += bend(x, length, i);
            n++;
        }
    return n > 0 ? (int)(sum / n) : 0;
}

// The next click at or after position from. sensitivity 0 to 100.
inline bool findClick(const int16_t* x, uint32_t length, uint32_t from, uint32_t to, int sensitivity, int maxWidth, Click& click)
{
    const float ratio = 40.0f * powf(0.15f, sensitivity / 100.0f); // 40 times the usual roughness, down to 6
    const int floorLevel = 1500 - 13 * sensitivity;                // and never less than this
    if (maxWidth > kDeclickMaxWidth)
        maxWidth = kDeclickMaxWidth;
    for (uint32_t i = from < 1 ? 1 : from; i < to && i + 1 < length; i++)
    {
        const int here = bend(x, length, i);
        if (here < floorLevel)
            continue;
        const int before = averageBend(x, length, (int64_t)i - 1 - kDeclickContext, kDeclickContext);
        if (here < ratio * (before + 1))
            continue;
        // the end of it: the last rough sample within the widest click
        const int limit = (int)(ratio * 0.25f * (before + 1)) > floorLevel / 4 ? (int)(ratio * 0.25f * (before + 1)) : floorLevel / 4;
        uint32_t end = i;
        for (uint32_t k = i + 1; k <= i + (uint32_t)maxWidth + 1 && k + 1 < length; k++)
            if (bend(x, length, k) > limit)
                end = k;
        const int after = averageBend(x, length, (int64_t)end + 2, kDeclickContext);
        // cut off in the middle of a hit, there is too little left to tell the two apart: leave it
        if (end - i > (uint32_t)maxWidth || here < ratio * (after + 1) || end + kDeclickContext / 2 >= length)
        {
            i = end; // rough for longer: a hit, not a click
            continue;
        }
        click.first = i;
        click.last = end;
        return true;
    }
    return false;
}

// Draws a smooth curve over the click, from the slope before it to the slope after it.
inline void repairClick(const int16_t* x, int16_t* out, uint32_t length, const Click& click)
{
    const int64_t a = (int64_t)click.first - 1, b = (int64_t)click.last + 1;
    if (a < 1 || b + 1 >= (int64_t)length)
        return;
    const float span = (float)(b - a);
    const float ya = x[a], yb = x[b], sa = ((float)x[a] - x[a - 1]) * span, sb = ((float)x[b + 1] - x[b]) * span;
    for (int64_t i = a + 1; i < b; i++)
    {
        const float t = (float)(i - a) / span, t2 = t * t, t3 = t2 * t;
        out[i] = toPcm(ya * (2 * t3 - 3 * t2 + 1) + sa * (t3 - 2 * t2 + t) + yb * (3 * t2 - 2 * t3) + sb * (t3 - t2));
    }
}
} // namespace sampletools

#endif /* EFFECTOR_SAMPLETOOLS_H_ */
