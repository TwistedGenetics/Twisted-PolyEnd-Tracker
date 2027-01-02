#ifndef EFFECTOR_BREAKLAYER_H_
#define EFFECTOR_BREAKLAYER_H_

// Twisted (TG-025): the hits of a second break, or one drum sample, laid under the hits of the first: kick under kick, snare
// under snare. No Tracker code in here: test_break_layer.cpp runs the same source on a computer. Nothing here allocates memory.

#include "breakCore.h"
#include "breakDrums.h"

namespace breaklab
{
// The hits of the second sample. One without markers is one drum, for any hit
struct LayerHits
{
    int count = 0;
    bool any = false;
    uint32_t from[kMaxSlices], to[kMaxSlices];
    uint8_t kind[kMaxSlices];

    int of(Drum d) const
    {
        int n = 0;
        for (int i = 0; i < count; i++)
            n += any || kind[i] == (uint8_t)d;
        return n;
    }
    // for the nth hit of this kind in the first break: they are used in turn, so repeated hits don't sound the same. -1: none
    int pick(Drum d, int nth) const
    {
        const int n = of(d);
        if (n == 0)
            return -1;
        nth %= n;
        for (int i = 0; i < count; i++)
            if ((any || kind[i] == (uint8_t)d) && nth-- == 0)
                return i;
        return -1;
    }
};

// Drum replacement (TG-025): the sound of this slice goes, for the hit that comes instead. The ends are blended, so that the
// slice before doesn't stop with a click and the next one goes on from where it was.
inline void takeOut(int16_t* x, uint32_t room)
{
    const uint32_t out = room / 4 < 44 ? room / 4 : 44, in = room / 4 < 132 ? room / 4 : 132; // 1 and 3 ms
    for (uint32_t i = 0; i < room; i++)
    {
        const uint32_t left = room - i;
        if (i < out)
            x[i] = (int16_t)((int32_t)x[i] * (int32_t)(out - i) / (int32_t)(out + 1));
        else if (left <= in)
            x[i] = (int16_t)((int32_t)x[i] * (int32_t)(in + 1 - left) / (int32_t)(in + 1));
        else
            x[i] = 0;
    }
}

// Adds one hit to a break that is ready, in blocks.
struct LayerMix
{
    static constexpr uint32_t kBlock = 256;                // of the break
    static constexpr uint32_t kOne = 65536;                // speed: samples of the hit to one of the break
    static constexpr uint32_t kRead = kBlock * 4 + 8;      // the most that a block needs
    static constexpr uint32_t kFadeIn = 8, kFadeOut = 132; // samples: 0.2 and 3 ms

    uint32_t from = 0, length = 0; // of the hit
    uint32_t frames = 0;           // of the break
    uint32_t at = 0;
    uint32_t speed = kOne;
    float gain = 1.0f;

    void start(uint32_t hitFrom, uint32_t hitTo, uint32_t room, double hitSpeed, float dB)
    {
        from = hitFrom;
        length = hitTo - hitFrom;
        speed = (uint32_t)((hitSpeed > 4.0 ? 4.0 : hitSpeed < 0.01 ? 0.01 : hitSpeed) * kOne + 0.5);
        const uint64_t full = ((uint64_t)length << 16) / speed;
        frames = full < room ? (uint32_t)full : room;
        at = 0;
        gain = powf(10.0f, dB * 0.05f);
    }
    bool done() const { return at >= frames; }

    // what the next block needs of the sample: these two, then mix() for each channel, then next()
    uint32_t block() const { return frames - at < kBlock ? frames - at : kBlock; }
    void needs(uint32_t& first, uint32_t& count) const
    {
        const uint32_t a = whole(at), b = whole(at + block() - 1) + 3;
        first = a > 0 ? a - 1 : 0;
        count = (b < length ? b : length) - first;
        first += from;
    }
    // x: what needs() asked for. Returns how many samples were cut off at full level
    uint32_t mix(int16_t* out, const int16_t* x, uint32_t first, uint32_t count) const
    {
        uint32_t clipped = 0;
        const int64_t start = (int64_t)first - from;
        auto sample = [&](int64_t i) -> float
        {
            i -= start;
            return i < 0 || i >= (int64_t)count ? 0.0f : (float)x[i];
        };
        for (uint32_t k = 0; k < block(); k++)
        {
            const uint32_t place = at + k;
            const int64_t i = whole(place);
            float v;
            if (speed == kOne)
                v = sample(i);
            else
            {
                const float t = (float)(uint32_t)(((uint64_t)place * speed) & 0xFFFFu) * (1.0f / kOne), a = sample(i - 1), b = sample(i), c = sample(i + 1), d = sample(i + 2);
                v = speed > kOne * 3 / 2 ? 0.125f * (a + 3.0f * b + 3.0f * c + d) // faster: what the break can't hold is taken out
                                : b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
            }
            float g = gain;
            if (place < kFadeIn)
                g *= (float)(place + 1) / (float)(kFadeIn + 1);
            const uint32_t left = frames - place, out3 = frames / 2 < kFadeOut ? frames / 2 : kFadeOut;
            if (left <= out3)
                g *= (float)left / (float)(out3 + 1);
            const float sum = (float)out[k] + v * g;
            clipped += sum > 32767.0f || sum < -32768.0f;
            out[k] = sampletools::toPcm(sum);
        }
        return clipped;
    }
    void next() { at += block(); }

  private:
    uint32_t whole(uint32_t place) const { return (uint32_t)(((uint64_t)place * speed) >> 16); }
};
} // namespace breaklab

#endif // EFFECTOR_BREAKLAYER_H_
