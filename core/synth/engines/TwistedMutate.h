#pragma once
// Twisted (Phase 2, TWP-F03): patch mutation, reusable by any Twisted engine whose patch is a list of 0..127 values
// (CRAFTY now; REESE, JUNO and SUB later). The engine knows nothing of a synth: each synth gives a table of
// ParamDef (its groups, ranges, step sizes, weights, choices and which value switches another off) and a
// constraint function for its own safety rules.
//
// The amount a (0..100 %) sets how many values move and how far:
//   - about 1 + 25 a^1.2 continuous values move (5 %: ~2, 25 %: ~6, 50 %: ~12, 100 %: ~26), each chosen with a
//     probability in proportion to its weight among the values free to move, so a patch with few free values and one
//     with many change alike;
//   - a move is at least one raw step and at most maxStep * a^0.8, in either direction, inside the value's musical
//     range [lo, hi]; a value already outside its range is never pulled in or pushed further out;
//   - a stepped value (a list of choices) changes with probability weight * a^2: rare at small amounts;
//   - a value whose gate is off (its LFO has no destination, its effect is off) is left alone;
//   - any amount above 0 changes at least one value.
// 0 % returns the input unchanged. Values of locked groups are never touched. The raw values of the Twisted engines
// are already perceptual (times, rates and cutoff are exponential), so raw steps are perceptual steps.
// Plain functions, no allocation, deterministic for a seed: run it in the main loop, never in the audio interrupt.

#include <cstdint>
#include <cstring>

namespace twisted::mutate
{
namespace
{

enum Group : uint32_t
{
    kOscillators = 1u << 0, // oscillators and wavetables
    kFilter = 1u << 1,
    kAmpEnv = 1u << 2,
    kFilterEnv = 1u << 3,
    kLfoMod = 1u << 4,      // LFOs and the modulation envelope
    kMatrix = 1u << 5,      // the modulation matrix
    kDrive = 1u << 6,       // distortion and character
    kEffects = 1u << 7,     // chorus, phaser, delay, reverb
    kPitch = 1u << 8,       // pitch and tuning
    kArp = 1u << 9,
    kNever = 1u << 31,      // gain and the like: never mutated
};
constexpr uint32_t kAllGroups = kOscillators | kFilter | kAmpEnv | kFilterEnv | kLfoMod | kMatrix | kDrive | kEffects |
                                kPitch | kArp;
// TASK.md: pitch and tuning, the arpeggiator and the effects start locked
constexpr uint32_t kDefaultGroups = kAllGroups & ~(kPitch | kArp | kEffects);
constexpr int kDefaultAmount = 25;

enum class Kind : uint8_t
{
    kContinuous,
    kChoice,
};

struct ParamDef
{
    uint32_t group;
    Kind kind;
    uint8_t lo, hi;          // the musical range a move stays inside
    uint8_t maxStep;         // continuous: the largest move at 100 %, raw steps
    uint8_t weight;          // 0..100: how likely a change is at 100 %
    const uint8_t* choices;  // kChoice: the values it may take
    uint8_t nChoices;
    int8_t gate;             // another value that switches this one off (-1: none) ...
    uint8_t gateLo, gateHi;  // ... when it lies in [gateLo, gateHi]
};

struct Rng
{
    uint32_t s;
    explicit Rng(uint32_t seed) : s(seed ? seed : 0x9E3779B9u) {}
    uint32_t next()
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    float uni() { return static_cast<float>(next() >> 8) * (1.0f / 16777216.0f); } // [0, 1)
    float tri() { return uni() - uni(); }                                          // (-1, 1), triangular
};

// a^1.2 and a^0.8 for 0..1, from tables (no libm; plenty for a count and a step size)
inline float curve(const float* t, float a)
{
    const float x = (a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a)) * 10.0f;
    const int i = static_cast<int>(x);
    if (i >= 10)
        return t[10];
    return t[i] + (t[i + 1] - t[i]) * (x - static_cast<float>(i));
}
constexpr float kPow12[11] = { 0.0f, 0.0631f, 0.1450f, 0.2358f, 0.3330f, 0.4353f, 0.5417f, 0.6518f, 0.7651f, 0.8812f, 1.0f };
constexpr float kPow08[11] = { 0.0f, 0.1585f, 0.2759f, 0.3817f, 0.4804f, 0.5743f, 0.6645f, 0.7517f, 0.8365f, 0.9192f, 1.0f };

inline bool isOpen(const ParamDef& d, const uint8_t* src, uint32_t groups)
{
    if (!(d.group & groups) || (d.group & kNever) || d.weight == 0)
        return false;
    return !(d.gate >= 0 && src[d.gate] >= d.gateLo && src[d.gate] <= d.gateHi);
}

// one move of a continuous value: at least one step, at most `reach` of its largest step; false if it cannot move
inline bool move(const ParamDef& d, int v, float reach, float u, bool up, uint8_t& out)
{
    const int lo = v < d.lo ? v : d.lo; // never pulled in, never pushed further out
    const int hi = v > d.hi ? v : d.hi;
    int mag = static_cast<int>(static_cast<float>(d.maxStep) * reach * (0.35f + 0.65f * u) + 0.5f);
    if (mag < 1)
        mag = 1;
    if ((up && v >= hi) || (!up && v <= lo))
        up = !up; // at the edge: the other way
    int nv = up ? v + mag : v - mag;
    nv = nv < lo ? lo : (nv > hi ? hi : nv);
    out = static_cast<uint8_t>(nv);
    return nv != v;
}

// in -> out: out may be in. constrain(in, out) applies the synth's own rules last. Returns how many values changed.
template<class Constrain>
int mutate(const ParamDef* defs, int n, const uint8_t* in, uint8_t* out, uint32_t groups, int amount, uint32_t seed,
           Constrain constrain)
{
    uint8_t src[256];
    std::memcpy(src, in, static_cast<size_t>(n));
    if (out != in)
        std::memcpy(out, in, static_cast<size_t>(n));
    if (amount <= 0)
        return 0;
    if (amount > 100)
        amount = 100;
    const float a = static_cast<float>(amount) / 100.0f;
    float weights = 0.0f; // of the continuous values free to move
    for (int i = 0; i < n; i++)
        if (defs[i].kind == Kind::kContinuous && isOpen(defs[i], src, groups))
            weights += static_cast<float>(defs[i].weight) / 100.0f;
    const float wanted = 1.0f + 25.0f * curve(kPow12, a);
    const float scale = weights > 0.0f ? (wanted / weights > 1.0f ? 1.0f : wanted / weights) : 0.0f;
    const float pChoice = a * a;
    const float reach = curve(kPow08, a);
    Rng rng(seed);
    float score[256];
    for (int i = 0; i < n; i++)
    {
        const ParamDef& d = defs[i];
        const float roll = rng.uni(), u = rng.uni();
        const uint32_t r = rng.next();
        score[i] = -1.0f;
        if (!isOpen(d, src, groups))
            continue;
        const float w = static_cast<float>(d.weight) / 100.0f;
        if (d.kind == Kind::kChoice)
        {
            int others = 0; // the choices other than the current value
            for (int c = 0; c < d.nChoices; c++)
                others += d.choices[c] != src[i];
            if (others == 0 || roll >= w * pChoice)
                continue;
            int pick = static_cast<int>(r % static_cast<uint32_t>(others));
            int k = 0;
            for (int c = 0; c < d.nChoices; c++) // the pick-th choice that is not the current value
            {
                if (d.choices[c] == src[i])
                    continue;
                if (k++ == pick)
                {
                    out[i] = d.choices[c];
                    break;
                }
            }
            continue;
        }
        score[i] = w * u; // for the fallback below
        if (roll < w * scale)
            move(d, src[i], reach, u, (r & 1u) != 0, out[i]);
    }
    constrain(src, out);
    int changed = 0;
    for (int i = 0; i < n; i++)
        changed += out[i] != src[i];
    // any amount above 0 changes something: the likeliest free value that the synth's rules let move
    for (int tries = 0; changed == 0 && tries < n; tries++)
    {
        int best = -1;
        for (int i = 0; i < n; i++)
            if (score[i] >= 0.0f && (best < 0 || score[i] > score[best]))
                best = i;
        if (best < 0)
            break;
        score[best] = -1.0f;
        if (!move(defs[best], src[best], reach, 1.0f, (rng.next() & 1u) != 0, out[best]))
            continue;
        constrain(src, out);
        for (int i = 0; i < n; i++)
            changed += out[i] != src[i];
    }
    return changed;
}

} // namespace
} // namespace twisted::mutate
