#ifndef EFFECTOR_BREAKCORE_H_
#define EFFECTOR_BREAKCORE_H_

// Twisted: Break Lab's arithmetic (TG-011 to 013, 016, 017, 019, 021, 028, 044). No Tracker code in here, so
// tools/fx/test_break_core.cpp runs the same source on a computer. Nothing here allocates memory.

#include "sampleTools.h"

namespace breaklab
{
constexpr int kMaxSlices = 48; // what an instrument file can hold
constexpr int kMaxHits = 192;

struct Hit
{
    uint32_t position;
    uint8_t strength; // 1 to 100
};

//------------------------------------------------------------------------------ TG-012 finding the hits
// Listens once to the whole sample and keeps every rise in level with its strength. The sensitivity is applied
// afterwards, so turning it is immediate.
class HitFinder
{
  public:
    static constexpr int kHop = 128;       // 2.9 ms
    static constexpr float kFall = 0.6f;   // dB a hop: how fast the remembered level falls. A snare falls by 0.3; the
                                           // swing of a bass note within one cycle stays under it
    static constexpr uint32_t kGap = 1323; // 30 ms: a 1/32 note is 44 ms long at 170 BPM

    // The samples from..from + count, valid until the next call: for a sample that is not in memory as a whole
    using Reader = const int16_t* (*)(uint32_t from, uint32_t count);

    void start(const int16_t* samples, uint32_t sampleCount, Reader samplesInPieces = nullptr)
    {
        x = samples;
        reader = samplesInPieces;
        length = sampleCount;
        position = 0;
        count = 0;
        loudest = 0.0f;
        remembered = 0.0f;
        last = 0;
        placed = 0;
    }
    bool done() const { return position >= length && placed >= count; }
    int progress() const { return length > 0 ? (int)((uint64_t)position * 100 / length) : 100; }

    void step(int hops)
    {
        while (hops > 0 && position < length)
        {
            hops--;
            const uint32_t end = position + kHop < length ? position + kHop : length;
            const uint32_t from = position > 0 ? position - 1 : 0;
            const int16_t* const w = at(from, end - from);
            float sum = 0.0f;
            for (uint32_t i = position; i < end; i++)
            {
                const int16_t v = w[i - from];
                const float d = (float)(v - (i > 0 ? w[i - from - 1] : 0));
                sum += d * d + 0.02f * (float)v * (float)v; // mostly the top end; enough bass to hear a kick
            }
            const float level = 10.0f * log10f(sum / kHop + 1.0f);
            if (level > remembered + 1.5f && level > 18.0f)
                add(level - remembered, level);
            remembered = level > remembered - kFall ? level : remembered - kFall;
            loudest = level > loudest ? level : loudest;
            position = end;
        }
        if (position < length)
            return;
        finish();
        for (; hops > 0 && placed < count; hops--)
            place(placed++);
    }

    int hits() const { return count; }
    const Hit& hit(int i) const { return found[i]; }

  private:
    void add(float rise, float level)
    {
        if (count > 0 && position < raw[count - 1].position + kGap)
        {
            Raw& r = raw[count - 1]; // still the same hit getting louder
            if (level > r.level)
            {
                if (rise > r.rise) // the real hit, after something small just before it
                    r.position = position;
                r.rise = rise > r.rise ? rise : r.rise + 0.5f * (level - r.level);
                r.level = level;
            }
            return;
        }
        if (count == kMaxHits)
        {
            int weakest = 0;
            for (int i = 1; i < count; i++)
                if (raw[i].rise + raw[i].level < raw[weakest].rise + raw[weakest].level)
                    weakest = i;
            if (raw[weakest].rise + raw[weakest].level >= rise + level)
                return;
            for (int i = weakest; i < count - 1; i++)
                raw[i] = raw[i + 1];
            count--;
        }
        raw[count++] = { position, rise, level };
    }

    void finish()
    {
        if (last)
            return;
        last = 1;
        int kept = 0;
        for (int i = 0; i < count; i++)
            if (raw[i].rise >= 3.0f) // less is only unevenness in a steady sound
                raw[kept++] = raw[i];
        count = kept;
    }

    void place(int i)
    {
        float a = raw[i].rise / 24.0f, b = (raw[i].level - loudest + 36.0f) / 36.0f;
        a = a > 1.0f ? 1.0f : a;
        b = b < 0.0f ? 0.0f : b;
        const int s = (int)(100.0f * (0.6f * a + 0.4f * b));
        found[i].position = attack(raw[i].position);
        found[i].strength = (uint8_t)(s < 1 ? 1 : (s > 100 ? 100 : s));
    }

    const int16_t* at(uint32_t from, uint32_t samples) const { return reader ? reader(from, samples) : x + from; }

    // The sample where the hit begins: where it first passes a tenth of its peak, then back to the zero crossing.
    uint32_t attack(uint32_t hop) const
    {
        const uint32_t from = hop > 2 * kHop ? hop - 2 * kHop : 0;
        const uint32_t to = hop + 3 * kHop < length ? hop + 3 * kHop : length;
        const int16_t* const near = at(from, to - from);
        const auto w = [near, from](uint32_t i) { return near[i - from]; };
        int peak = 0, before = 0;
        for (uint32_t i = from + 1; i < to; i++)
        {
            const int d = sampletools::absolute(w(i) - w(i - 1));
            peak = d > peak ? d : peak;
            if (i < from + kHop / 2)
                before = d > before ? d : before;
        }
        const int limit = before + (peak - before) / 8;
        uint32_t i = from + 1;
        while (i < to && sampletools::absolute(w(i) - w(i - 1)) <= limit)
            i++;
        if (i >= to)
            return hop;
        const uint32_t back = i > from + 48 ? i - 48 : from;
        while (i > back && i > 0 && (w(i) > 0) == (w(i - 1) > 0))
            i--;
        return i;
    }

    struct Raw
    {
        uint32_t position;
        float rise, level;
    };
    const int16_t* x = nullptr;
    Reader reader = nullptr;
    uint32_t length = 0, position = 0;
    union
    {
        Raw raw[kMaxHits];
        Hit found[kMaxHits]; // written over raw, front to back: a Hit is smaller, so nothing is lost
    };
    int count = 0, last = 0, placed = 0;
    float remembered = 0.0f, loudest = 0.0f;
};

//------------------------------------------------------------------------------ the slices
// TG-155, 018, 020: what is done to the sound of one hit (sliceShape.h)
struct Shape
{
    uint16_t stretch = 100; // %, 25 to 2000
    uint8_t length = 0;     // kNoteLengths; 0: by the percentage
    int8_t pitch = 0;       // semitones, -24 to 24
    int8_t filter = 0;      // below 0: low-pass, above: high-pass, to 100
    uint8_t bits = 16;      // 16 to 4
    uint8_t attack = 0;     // ms, 0 to 100
    uint8_t decay = 0;      // 0 to 100: how fast it dies away
    bool plain() const
    {
        return stretch == 100 && length == 0 && pitch == 0 && filter == 0 && bits == 16 && attack == 0 && decay == 0;
    }
    bool valid() const
    {
        return stretch >= 25 && stretch <= 2000 && length < 15 && pitch >= -24 && pitch <= 24 && filter >= -100 && filter <= 100 &&
               bits >= 4 && bits <= 16 && attack <= 100 && decay <= 100;
    }
};

struct Slices
{
    uint8_t count = 0;
    uint32_t position[kMaxSlices] = {};
    int8_t gain[kMaxSlices] = {};      // dB, -24 to 12
    uint8_t flags[kMaxSlices] = {};
    Shape shape[kMaxSlices] = {};
    enum Flags : uint8_t
    {
        kLocked = 1,
        kReversed = 2,
        kDrumBits = 12, // TG-014: a drum chosen by hand (breakDrums.h); 0: as it sounds
    };
    int drum(int i) const { return (flags[i] & kDrumBits) >> 2; }
    void setDrum(int i, int drum) { flags[i] = (uint8_t)((flags[i] & ~kDrumBits) | drum << 2); }
    bool locked(int i) const { return flags[i] & kLocked; }
    bool reversed(int i) const { return flags[i] & kReversed; }
    bool edited() const
    {
        for (int i = 0; i < count; i++)
            if (gain[i] != 0 || reversed(i) || !shape[i].plain())
                return true;
        return false;
    }
    bool shaped() const
    {
        for (int i = 0; i < count; i++)
            if (!shape[i].plain())
                return true;
        return false;
    }
    void remove(int i)
    {
        for (int k = i; k < count - 1; k++)
            copy(k, k + 1);
        count--;
    }
    void copy(int to, int from)
    {
        position[to] = position[from];
        gain[to] = gain[from];
        flags[to] = flags[from];
        shape[to] = shape[from];
    }
    // Keeps the order. A slice nearer than gap to one that is there already is not added.
    bool insert(uint32_t p, uint32_t gap)
    {
        int i = 0;
        while (i < count && position[i] < p)
            i++;
        if (count == kMaxSlices || (i < count && position[i] - p < gap) || (i > 0 && p - position[i - 1] < gap))
            return false;
        for (int k = count; k > i; k--)
            copy(k, k - 1);
        position[i] = p;
        gain[i] = 0;
        flags[i] = 0;
        shape[i] = Shape();
        count++;
        return true;
    }
    void keepLocked() // TG-016
    {
        for (int i = count - 1; i >= 0; i--)
            if (!locked(i))
                remove(i);
    }
};

// TG-012: the hits at or above the sensitivity (0 to 100), the strongest first when there are too many. Locked slices
// stay exactly where they are.
inline void sliceHits(Slices& s, const HitFinder& f, int sensitivity)
{
    s.keepLocked();
    s.insert(0, HitFinder::kGap / 2);
    for (int strength = 100; strength > 0 && strength >= 100 - sensitivity; strength--)
        for (int i = 0; i < f.hits(); i++)
            if (f.hit(i).strength == strength)
                s.insert(f.hit(i).position, HitFinder::kGap / 2);
}

// TG-012 for Slice Auto. As above, but silence in front of the first hit is no slice.
inline void sliceAuto(Slices& s, const HitFinder& f, int sensitivity)
{
    s = Slices();
    sliceHits(s, f, sensitivity);
    if (s.count > 1 && f.hit(0).position >= HitFinder::kGap / 2 && s.position[1] == f.hit(0).position)
        s.remove(0);
}

// TG-013: equal parts. An instrument holds 48 slices, so of 64 parts it gets those that a hit falls in.
inline void sliceGrid(Slices& s, const HitFinder& f, uint32_t length, int parts)
{
    const uint32_t gap = length / parts / 2;
    s.keepLocked();
    if (parts <= kMaxSlices)
    {
        for (int i = 0; i < parts; i++)
            s.insert((uint32_t)((uint64_t)length * i / parts), gap);
        return;
    }
    s.insert(0, gap);
    for (int strength = 100; strength > 0; strength--)
        for (int i = 0; i < f.hits(); i++)
            if (f.hit(i).strength == strength)
            {
                const uint64_t part = ((uint64_t)f.hit(i).position * parts + length / 2) / length;
                if (part < (uint64_t)parts)
                    s.insert((uint32_t)((uint64_t)length * part / parts), gap);
            }
}

//------------------------------------------------------------------------------ TG-017, 019, 021 writing the new break
// Where neither neighbour of a join was changed, the result is the original, sample for sample. Elsewhere the slice in
// front is blended into the sound that leads up to the next one: the attack of the hit itself is never touched.
struct Renderer
{
    const int16_t* x = nullptr;
    uint32_t length = 0, fade = 0;
    const Slices* s = nullptr;
    int current = -1;

    void start(const int16_t* samples, uint32_t sampleCount, const Slices& slices, uint32_t fadeSamples)
    {
        x = samples;
        length = sampleCount;
        s = &slices;
        fade = fadeSamples;
        current = -1;
    }
    // Calls must go through the sample in order.
    void process(int16_t* out, uint32_t from, uint32_t count)
    {
        for (uint32_t i = from; i < from + count; i++)
        {
            while (current + 1 < s->count && s->position[current + 1] <= i)
                current++;
            const float now = slice(current, i);
            uint32_t next = current + 1 < s->count ? s->position[current + 1] : length;
            uint32_t n = fade;
            const uint32_t begin = current >= 0 ? s->position[current] : 0;
            if (n > (next - begin) / 2)
                n = (next - begin) / 2;
            if (next == length || i + n < next || n == 0)
            {
                out[i - from] = sampletools::toPcm(now);
                continue;
            }
            const float w = (float)(i - (next - n) + 1) / (float)(n + 1);
            out[i - from] = sampletools::toPcm(now + (slice(current + 1, i) - now) * w);
        }
    }

  private:
    // What slice k plays at position i, also a little outside its own part
    float slice(int k, int64_t i) const
    {
        if (k < 0)
            return x[i];
        int64_t at = i;
        if (s->reversed(k))
        {
            const int64_t a = s->position[k], b = k + 1 < s->count ? s->position[k + 1] : length;
            at = a + b - 1 - i;
        }
        if (at < 0 || at >= (int64_t)length)
            return 0.0f;
        return s->gain[k] == 0 ? (float)x[at] : x[at] * powf(10.0f, s->gain[k] * 0.05f);
    }
};

//------------------------------------------------------------------------------ TG-044 tempo
struct Tempo
{
    float bpm = 0.0f;   // 0: no steady beat found
    int confidence = 0; // 0 to 100
};

// How well the hits sit on a grid of 1/16 notes at this tempo, and on its beats
inline float gridFit(const HitFinder& f, float bpm, float sampleRate)
{
    const float sixteenth = 15.0f * sampleRate / bpm;
    float sum16 = 0.0f, sum8 = 0.0f, sum4 = 0.0f, all = 0.0f;
    const uint32_t zero = f.hit(0).position;
    for (int i = 0; i < f.hits(); i++)
    {
        const float w = f.hit(i).strength * f.hit(i).strength * 1e-4f;
        const float phase = 6.2831853f * (float)(f.hit(i).position - zero) / sixteenth;
        sum16 += w * cosf(phase);
        sum8 += w * cosf(phase * 0.5f);
        sum4 += w * cosf(phase * 0.25f);
        all += w;
    }
    return all > 0.0f ? (0.6f * sum16 + 0.25f * sum8 + 0.15f * sum4) / all : 0.0f;
}

// A break is nearly always cut to whole beats, so those tempos are tried first and preferred. Of a tempo and its half
// or double, the one from 100 to 200 BPM is given.
inline Tempo findTempo(const HitFinder& f, uint32_t length, float sampleRate)
{
    Tempo best;
    if (f.hits() < 4 || length < sampleRate / 2)
        return best;
    float bestScore = 0.0f, bestFit = 0.0f;
    const uint32_t zero = f.hit(0).position;
    auto consider = [&](float bpm, float bonus) {
        if (bpm < 99.5f || bpm > 200.5f)
            return;
        const float fit = gridFit(f, bpm, sampleRate);
        if (fit + bonus > bestScore)
        {
            bestScore = fit + bonus;
            bestFit = fit;
            best.bpm = bpm;
        }
    };
    for (int beats = 1; beats <= 128; beats++)
    {
        const float bonus = beats % 16 == 0 ? 0.22f : beats % 8 == 0 ? 0.20f : beats % 4 == 0 ? 0.18f : beats % 2 == 0 ? 0.08f : 0.0f;
        consider(60.0f * sampleRate * beats / length, bonus);
        consider(60.0f * sampleRate * beats / (length - zero), bonus * 0.9f);
    }
    for (float bpm = 100.0f; bpm <= 200.0f; bpm += 0.1f)
        consider(bpm, 0.0f);
    best.confidence = bestFit < 0.0f ? 0 : (int)(bestFit * 100.0f + 0.5f);
    if (best.confidence < 35)
        best.bpm = 0.0f;
    return best;
}

//------------------------------------------------------------------------------ TG-028 break to pattern
struct Placed
{
    uint16_t step;
    uint8_t micro; // 0 to 99 % of a step later
};

// Where a slice goes in a pattern of 1/16 steps when the break plays at its own tempo.
inline Placed place(uint32_t position, uint32_t firstPosition, float bpm, float sampleRate, bool quantise)
{
    const float steps = (float)(position - firstPosition) * bpm / (15.0f * sampleRate);
    Placed p;
    if (quantise)
    {
        p.step = (uint16_t)(steps + 0.5f);
        p.micro = 0;
        return p;
    }
    const uint32_t clocks = (uint32_t)(steps * 48.0f + 0.5f); // the sequencer's own resolution
    p.step = (uint16_t)((clocks + 1) / 48);
    // One clock (2 ms at 160 BPM) either side of a step is on the step: a marker always sits a little before its hit
    const uint32_t late = clocks % 48;
    p.micro = late <= 1 || late == 47 ? 0 : (uint8_t)((late * 100 + 24) / 48);
    return p;
}

// The micro-move value whose delay (Sequencer: 48 clocks a step, 1 + (value + 1) * 47 / 100) is nearest to this
// part of a step. -1: none.
inline int microMove(int hundredths)
{
    const int clocks = (hundredths * 48 + 50) / 100;
    if (clocks <= 0)
        return -1;
    const int value = ((clocks > 48 ? 48 : clocks) - 1) * 100;
    const int v = (value + 46) / 47 - 1;
    return v < 0 ? 0 : v;
}

// An instrument holds a slice as a 65535th of the length. Rounded down when stored, so that no attack is cut.
inline uint16_t toInstrument(uint32_t position, uint32_t length)
{
    return length > 0 ? (uint16_t)((uint64_t)position * 65535 / length) : 0;
}
inline uint32_t fromInstrument(uint16_t slice, uint32_t length)
{
    return (uint32_t)((uint64_t)slice * length / 65535);
}

// Which slice plays on which step. Of two on one step, the louder one is kept: at the start of a break the first
// slice is often only the silence in front of the first hit.
struct Plan
{
    int8_t slice[256];
    uint8_t micro[256];
    int placed = 0, beyond = 0, crowded = 0;

    void make(const Slices& s, const int16_t* x, uint32_t length, float bpm, float sampleRate, bool quantise, int steps)
    {
        placed = beyond = crowded = 0;
        for (int i = 0; i < 256; i++)
            slice[i] = -1;
        for (int i = 0; i < s.count; i++)
        {
            const Placed p = place(s.position[i], s.position[0], bpm, sampleRate, quantise);
            if (p.step >= steps || p.step >= 256)
            {
                beyond++;
                continue;
            }
            const int old = slice[p.step];
            if (old >= 0)
            {
                crowded++;
                if (peak(s, old, x, length) >= peak(s, i, x, length))
                    continue;
                placed--;
            }
            slice[p.step] = (int8_t)i;
            micro[p.step] = p.micro;
            placed++;
        }
    }
    static int peak(const Slices& s, int i, const int16_t* x, uint32_t length)
    {
        const uint32_t end = i + 1 < s.count ? s.position[i + 1] : length;
        int top = 0;
        for (uint32_t k = s.position[i]; k < end && k < s.position[i] + 4096; k++)
        {
            const int a = sampletools::absolute(x[k]);
            top = a > top ? a : top;
        }
        return top;
    }
};

//------------------------------------------------------------------------------ TG-026, 027 the groove of a break
// How much later than the grid each 1/16 of a bar is played, as a mean over all bars. A pattern can only play notes
// later, so the whole groove is moved until its earliest 1/16 is on the grid: the feel is in the differences.
struct Groove
{
    uint8_t late[16]; // 0 to 99 % of a step
    uint16_t heard;   // bit per 1/16: a hit was there. The others follow the 1/16s of their kind (on or off the 1/8)
    uint8_t hits;

    static constexpr float kFar = 0.4f; // of a step: further away it is a 1/32 or a triplet, not feel

    bool make(const HitFinder& f, int sensitivity, float bpm, float sampleRate)
    {
        float sum[16] = {}, weight[16] = {};
        heard = 0;
        hits = 0;
        for (uint8_t& l : late)
            l = 0;
        if (bpm <= 0.0f)
            return false;
        bool any = false;
        uint32_t first = 0;
        for (int i = 0; i < f.hits(); i++)
        {
            const Hit& h = f.hit(i);
            if (h.strength < 100 - sensitivity)
                continue;
            if (!any)
                first = h.position;
            any = true;
            const float steps = (float)(h.position - first) * bpm / (15.0f * sampleRate);
            const int at = (int)(steps + 0.5f);
            const float off = steps - (float)at;
            if (off > kFar || off < -kFar)
                continue;
            sum[at % 16] += off * h.strength;
            weight[at % 16] += h.strength;
            hits = (uint8_t)(hits < 255 ? hits + 1 : 255);
        }
        float kind[2] = {}, kinds[2] = {}, earliest = 1.0f;
        for (int k = 0; k < 16; k++)
        {
            if (weight[k] <= 0.0f)
                continue;
            heard |= (uint16_t)(1u << k);
            sum[k] /= weight[k];
            kind[k & 1] += sum[k];
            kinds[k & 1] += 1.0f;
            earliest = sum[k] < earliest ? sum[k] : earliest;
        }
        if (hits < 4)
        {
            heard = 0;
            return false;
        }
        for (int k = 0; k < 16; k++)
        {
            const float mean = kinds[k & 1] > 0.0f ? kind[k & 1] / kinds[k & 1] : earliest;
            const float v = ((heard >> k & 1) ? sum[k] : mean) - earliest;
            const int percent = (int)(v * 100.0f + 0.5f);
            late[k] = (uint8_t)(percent <= 2 ? 0 : percent > 99 ? 99 : percent); // 2 %: the hit finder's own step
        }
        return true;
    }
    int micro(int step, int amount) const { return microMove(late[step & 15] * amount / 100); }
    int most() const
    {
        int m = 0;
        for (const uint8_t l : late)
            m = l > m ? l : m;
        return m;
    }
};
} // namespace breaklab

#endif /* EFFECTOR_BREAKCORE_H_ */
