#ifndef EFFECTOR_SLICESHAPE_H_
#define EFFECTOR_SLICESHAPE_H_

// Twisted (TG-155, TG-018, TG-020): what Break Lab does to one hit: the Akaizer's stretch (akaizerCore.h, the released one),
// pitch, filter, bit depth, attack and decay. The original is only read. No Tracker code in here: test_slice_shape.cpp runs
// the same source on a computer. Nothing here allocates memory.

#include "akaizerCore.h"
#include "breakCore.h"

#include <string.h>

namespace breaklab
{
// The lengths a hit can be given, in 1/16 notes
struct NoteLength
{
    float steps;
    const char* name;
};
constexpr NoteLength kNoteLengths[] = {
    { 0.0f, "Off" },         { 0.5f, "1/32" }, { 2.0f / 3.0f, "1/16 T" }, { 1.0f, "1/16" }, { 4.0f / 3.0f, "1/8 T" }, { 1.5f, "1/16 dot" },
    { 2.0f, "1/8" },         { 8.0f / 3.0f, "1/4 T" }, { 3.0f, "1/8 dot" }, { 4.0f, "1/4" },  { 6.0f, "1/4 dot" },      { 8.0f, "1/2" },
    { 12.0f, "1/2 dot" },    { 16.0f, "1 bar" }, { 32.0f, "2 bars" },
};
constexpr int kNoteLengthCount = sizeof(kNoteLengths) / sizeof(kNoteLengths[0]);

constexpr int kStretchMin = 25, kStretchMax = 2000; // %, as the Akaizer effect
constexpr int kCycleMin = 20, kCycleMax = 2000, kCycleDefault = 800; // samples, as the Akaizer effect

struct SliceTime
{
    uint32_t frames = 0;    // how long the hit is
    double percent = 100.0; // of the original; what the stretch is set to
    bool grains = false;    // stretched by the Akaizer. False: played as it is, or faster and slower like a sampler
};

// pitch alone changes the length, as on a sampler. With Stretch or Length the length is the one that was asked for
inline SliceTime sliceTime(const Shape& shape, uint32_t length, float bpm, float sampleRate)
{
    SliceTime t;
    t.frames = length;
    if (length == 0)
        return t;
    if (shape.length > 0 && shape.length < kNoteLengthCount && bpm > 0.0f)
        t.percent = 100.0 * (double)kNoteLengths[shape.length].steps * 15.0 * (double)sampleRate / ((double)bpm * length);
    else
        t.percent = shape.stretch;
    t.percent = t.percent < kStretchMin ? kStretchMin : t.percent > kStretchMax ? kStretchMax : t.percent;
    t.grains = shape.length > 0 ? bpm > 0.0f : shape.stretch != 100;
    if (t.grains)
        t.frames = (uint32_t)akaizer::roundHalfEven(length * t.percent / 100.0);
    else if (shape.pitch != 0)
        t.frames = (uint32_t)llround(length / pow(2.0, shape.pitch / 12.0));
    t.frames = t.frames < 1 ? 1 : t.frames;
    return t;
}

// Makes the new break, or one hit of it, in steps. An unprocessed hit is exactly what Renderer makes of it.
class ShapedBreak
{
  public:
    static constexpr int kWindow = 2 * kCycleMax; // doubles: the grain's shape, worked out once for each cycle length

    struct Source
    {
        const int16_t* x[2];
        int channels;
        uint32_t length;
        float bpm, sampleRate;
        uint32_t fade;
        int cycle;
        bool keepTime; // every hit stays where it is: longer ones are cut, shorter ones leave a gap
        int tune = 0;  // tuneResample: -12 for a sample at half the rate (sampleRate is its own)
    };

    // only: one slice, written to the start of out (-1: the whole break). False: it would be longer than limit
    bool start(const Source& source, const Slices& slices, int only, int16_t* const* out, uint32_t limit, double* window)
    {
        from = source;
        s = &slices;
        single = only;
        grain = window;
        grainOf = 0;
        for (int c = 0; c < 2; c++)
            to[c] = out[c];
        uint64_t at = single < 0 && s->count > 0 ? s->position[0] : single < 0 ? from.length : 0;
        for (int i = 0; i < s->count; i++)
        {
            if (single >= 0 && i != single)
                continue;
            place[i] = (uint32_t)at;
            at += room(i);
            if (at > limit)
                return false;
        }
        total = (uint32_t)at;
        slice = single >= 0 ? single : -1;
        stage = Stage::kBegin;
        written = 0;
        return true;
    }
    uint32_t length() const { return total; }
    uint32_t position(int i) const { return place[i]; } // of slice i in the new break
    bool done() const { return slice >= s->count || (single >= 0 && slice != single); }
    uint32_t progress() const { return written; }

    // how long slice i sounds, and how much room it has
    SliceTime time(int i) const { return sliceTime(s->shape[i], sliceLength(i), from.bpm, from.sampleRate); }
    uint32_t room(int i) const { return from.keepTime ? sliceLength(i) : time(i).frames; }

    void step(int frames)
    {
        while (frames > 0 && !done())
            frames -= work(frames);
    }

  private:
    enum class Stage : uint8_t
    {
        kBegin,
        kGrains,
        kSpeed,
        kFinish,
    };
    uint32_t sliceLength(int i) const { return (i + 1 < s->count ? s->position[i + 1] : from.length) - s->position[i]; }
    bool plain(int i) const { return i < 0 || i >= s->count || s->shape[i].plain(); }

    int work(int frames)
    {
        if (slice < 0) // what is in front of the first slice
        {
            const uint32_t n = s->count > 0 ? s->position[0] : from.length;
            for (int c = 0; c < from.channels; c++)
                memcpy(to[c], from.x[c], n * sizeof(int16_t));
            next(n);
            return (int)n / 8 + 1;
        }
        const uint32_t n = sliceLength(slice), space = room(slice);
        if (stage == Stage::kBegin)
        {
            // Unprocessed, and so is the next one: as ever, blended into the sound that leads up to it. (On its own: the same.)
            if (plain(slice))
            {
                Renderer r;
                const bool blend = plain(slice + 1);
                for (int c = 0; c < from.channels; c++)
                {
                    r.start(from.x[c], from.length, *s, blend ? from.fade : 0);
                    r.process(to[c] + place[slice], s->position[slice], n);
                    if (!blend)
                        fadeOut(c, n);
                }
                next(n);
                return (int)n + 1;
            }
            const SliceTime t = time(slice);
            sounding = t.frames < space ? t.frames : space;
            for (int c = 0; c < from.channels; c++)
                memset(to[c] + place[slice], 0, space * sizeof(int16_t));
            channel = 0;
            at = 0;
            begin(t);
            return 64;
        }
        if (stage == Stage::kGrains)
        {
            const uint32_t made = core.step(frames);
            if (core.isDone())
                stage = Stage::kFinish;
            return (int)made + 1;
        }
        int16_t* out = to[channel] + place[slice];
        if (stage == Stage::kSpeed) // like a sampler: 4-point, 3rd-order Hermite, as the Akaizer's own repitch
        {
            const int16_t* x = from.x[channel] + s->position[slice];
            uint32_t end = at + (uint32_t)frames < sounding ? at + (uint32_t)frames : sounding;
            const uint32_t did = end - at;
            for (; at < end; at++)
            {
                const double p = at * ratio;
                const int64_t i = (int64_t)p;
                const float f = (float)(p - (double)i);
                auto y = [&](int64_t k) { return (float)x[k < 0 ? 0 : k >= (int64_t)n ? n - 1 : k]; };
                const float a = y(i - 1), b = y(i), c = y(i + 1), d = y(i + 2);
                const float c1 = 0.5f * (c - a), c2 = a - 2.5f * b + 2.0f * c - 0.5f * d, c3 = 0.5f * (d - a) + 1.5f * (b - c);
                out[at] = sampletools::toPcm(((c3 * f + c2) * f + c1) * f + b);
            }
            if (at >= sounding)
            {
                at = 0;
                stage = Stage::kFinish;
            }
            return (int)did + 1;
        }
        // finish: backwards, then filter, bits, level, attack and decay
        const Shape& h = s->shape[slice];
        if (at == 0)
        {
            if (s->reversed(slice))
                for (uint32_t a = 0, b = sounding - 1; a < b; a++, b--)
                {
                    const int16_t t = out[a];
                    out[a] = out[b];
                    out[b] = t;
                }
            low = band = 0.0f;
            fall = 1.0f;
        }
        const float level = s->gain[slice] == 0 ? 1.0f : powf(10.0f, s->gain[slice] * 0.05f);
        const float fc = h.filter < 0 ? 18000.0f * powf(80.0f / 18000.0f, -h.filter * 0.01f) : 30.0f * powf(8000.0f / 30.0f, h.filter * 0.01f);
        const float g = tanf(3.14159265f * fc / from.sampleRate), k = 1.2f, a1 = 1.0f / (1.0f + g * (g + k));
        const float grid = (float)(1 << (16 - h.bits)), attack = h.attack * 0.001f * from.sampleRate;
        const float falling = h.decay == 0 ? 1.0f : expf(-0.09f * h.decay / (float)sounding);
        const uint32_t end = at + (uint32_t)frames < sounding ? at + (uint32_t)frames : sounding;
        const uint32_t did = end - at;
        for (; at < end; at++)
        {
            float v = out[at];
            if (h.filter != 0) // state variable, 12 dB an octave
            {
                const float v1 = a1 * (band + g * (v - low)), v2 = low + g * v1;
                band = 2.0f * v1 - band;
                low = 2.0f * v2 - low;
                v = h.filter < 0 ? v2 : v - k * v1 - v2;
            }
            if (h.bits < 16)
                v = floorf(v / grid + 0.5f) * grid;
            v *= level * fall;
            fall *= falling;
            if ((float)at < attack)
                v *= ((float)at + 1.0f) / attack;
            out[at] = sampletools::toPcm(v);
        }
        if (at < sounding)
            return (int)did;
        fadeOut(channel, sounding);
        at = 0;
        if (++channel < from.channels)
            begin(time(slice));
        else
            next(space);
        return (int)did + 1;
    }

    void begin(const SliceTime& t)
    {
        const Shape& h = s->shape[slice];
        const int16_t* x = from.x[channel] + s->position[slice];
        int16_t* out = to[channel] + place[slice];
        if (t.grains)
        {
            akaizer::Settings set;
            set.stretchPercent = t.percent;
            set.cycleLength = from.cycle;
            set.semitones = h.pitch;
            set = akaizer::SampleRate(1.0, from.tune).cycles(set);
            // Each side by itself, as the approved live play mode, CHOPPAGE and the Sample Editor (TWP-085)
            core.setup(&x, 1, sliceLength(slice), from.sampleRate, set);
            core.setOutput(&out);
            core.limitOutput(sounding);
            if (grain != nullptr && grainOf != from.cycle)
            {
                core.makeWindow(grain);
                grainOf = from.cycle;
            }
            core.setWindow(grain);
            stage = Stage::kGrains;
            return;
        }
        ratio = pow(2.0, h.pitch / 12.0);
        if (h.pitch != 0)
        {
            stage = Stage::kSpeed;
            return;
        }
        memcpy(out, x, sounding * sizeof(int16_t));
        stage = Stage::kFinish;
    }
    void fadeOut(int c, uint32_t n)
    {
        int16_t* out = to[c] + place[slice];
        const uint32_t f = from.fade < n / 2 ? from.fade : n / 2;
        for (uint32_t i = 0; i < f; i++)
            out[n - f + i] = sampletools::toPcm(out[n - f + i] * (float)(f - i) / (float)(f + 1));
    }
    void next(uint32_t n)
    {
        written += n;
        slice++;
        stage = Stage::kBegin;
    }

    Source from{};
    const Slices* s = nullptr;
    int16_t* to[2] = {};
    double* grain = nullptr;
    int grainOf = 0;
    uint32_t place[kMaxSlices] = {};
    uint32_t total = 0, written = 0, at = 0, sounding = 0;
    int single = -1, slice = 0, channel = 0;
    Stage stage = Stage::kBegin;
    double ratio = 1.0;
    float low = 0.0f, band = 0.0f, fall = 1.0f;
    akaizer::Core core;
};
} // namespace breaklab

#endif // EFFECTOR_SLICESHAPE_H_
