#pragma once
// Twisted: a shared base for the DREADNOUGHT engines (SUB, JUNO): a PRESET parameter plus one parameter per patch
// value. Wide-range values are offsets from the preset (the screen shows where they end up); values with few
// settings start on "PRESET (...)" and can pick their own. Changing PRESET keeps your changes on top of the new one.
//
// The engine class (Derived) supplies, as static members:
//   static constexpr int kValues;                 // patch values
//   static const char* valueName(int k);
//   static int valueMin(int k), valueMax(int k);
//   static int presetCount();
//   static const char* presetName(int i);
//   static int presetValue(int i, int k);
//   static std::string valueText(int k, int v);   // how a value reads on screen
// and a ParamIdEnum with kPreset = 0 and then exactly kValues named enumerators.
// The voice reads the values in use from p[k] and gets onValuesChanged() after any change.

#include "PolySynth/sdk/SynthVoiceSDK.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>

namespace polysynth::twisted
{

template<class Derived, class ParamIdEnum, int kMaxValues = 64>
class PresetVoice : public sdk::CustomSynthVoice<Derived, ParamIdEnum>
{
  public:
    using Base = sdk::CustomSynthVoice<Derived, ParamIdEnum>;

    // a value is a choice (not an offset) when it has only a few settings
    static constexpr int kChoiceMax = 8;
    static bool isChoice(int k) { return Derived::valueMax(k) - Derived::valueMin(k) < kChoiceMax; }

    static int presetIndexOf(const Patch& patch)
    {
        auto v = patch.getParamValue(0);
        return v ? std::clamp<int>(static_cast<int>(std::lround(*v)), 0, Derived::presetCount() - 1) : 0;
    }

    static int finalValue(int preset, int k, float knob)
    {
        const int pv = Derived::presetValue(preset, k);
        const int n = static_cast<int>(std::lround(knob));
        if (isChoice(k))
            return n <= 0 ? pv : std::clamp(Derived::valueMin(k) + n - 1, Derived::valueMin(k), Derived::valueMax(k));
        return std::clamp(pv + n, Derived::valueMin(k), Derived::valueMax(k));
    }

    static void setPreset(Derived& v, float x)
    {
        v.preset = std::clamp<int>(static_cast<int>(std::lround(x)), 0, Derived::presetCount() - 1);
        v.recompute();
    }
    static void setKnob(Derived& v, int k, float x)
    {
        v.knob[k] = x;
        v.recompute();
    }

    // the parameters: PRESET, then one per value (ids 1..kValues)
    static void addPresetParams(Patch::Metadata& metadata, sdk::ParamHelper<Derived>& helper)
    {
        (void)metadata;
        helper.addParam(
          0,
          Patch::Metadata::Param{
            .displayName = "Preset",
            .defaultValue = 0,
            .minValue = 0,
            .maxValue = static_cast<Patch::paramvalue_short_t>(Derived::presetCount() - 1),
            .isEnum = true,
            .valueFormatter = [](const Patch&, Patch::paramvalue_t value) {
                return std::string(Derived::presetName(
                  std::clamp<int>(static_cast<int>(std::lround(value)), 0, Derived::presetCount() - 1)));
            },
          },
          [](auto& v, Patch::optional_paramvalue_t val) { setPreset(v, *val); });
        addAll(helper, std::make_integer_sequence<int, Derived::kValues>{});
    }

  protected:
    int preset = 0;
    float knob[kMaxValues] = {};
    int p[kMaxValues] = {};

    void recompute()
    {
        for (int k = 0; k < Derived::kValues; k++)
            p[k] = finalValue(preset, k, knob[k]);
        static_cast<Derived*>(this)->onValuesChanged();
    }

  private:
    template<int K>
    static void addOne(sdk::ParamHelper<Derived>& helper)
    {
        const bool choice = isChoice(K);
        const int range = Derived::valueMax(K) - Derived::valueMin(K);
        helper.addParam(
          K + 1,
          Patch::Metadata::Param{
            .displayName = Derived::valueName(K),
            .defaultValue = 0.0f,
            .minValue = static_cast<Patch::paramvalue_short_t>(choice ? 0 : -range),
            .maxValue = static_cast<Patch::paramvalue_short_t>(choice ? range + 1 : range),
            .isEnum = choice,
            .valueFormatter =
              [](const Patch& patch, Patch::paramvalue_t value) {
                  const int pr = presetIndexOf(patch);
                  std::string s = Derived::valueText(K, finalValue(pr, K, value));
                  if (isChoice(K) && std::lround(value) <= 0)
                      s = "Preset (" + s + ")";
                  return s;
              },
          },
          [](auto& v, Patch::optional_paramvalue_t val) { setKnob(v, K, *val); });
    }
    template<int... K>
    static void addAll(sdk::ParamHelper<Derived>& helper, std::integer_sequence<int, K...>)
    {
        (addOne<K>(helper), ...);
    }
};

// ---- small float DSP pieces shared by the engines --------------------------------------------------------------
namespace dsp
{
constexpr float kSr = 44100.0f;

inline float softClip(float x) // a cheap tanh
{
    x = std::clamp(x, -3.0f, 3.0f);
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
inline float polyBlep(float t, float dt)
{
    if (t < dt)
    {
        t /= dt;
        return t + t - t * t - 1.0f;
    }
    if (t > 1.0f - dt)
    {
        t = (t - 1.0f) / dt;
        return t * t + t + t + 1.0f;
    }
    return 0.0f;
}
inline float wrap01(float p) { return p - std::floor(p); }
inline float saw(float ph, float dt) { return (2.0f * ph - 1.0f) - polyBlep(ph, dt); }
// a pulse high for the first w of the cycle
inline float pulse(float ph, float dt, float w)
{
    return (ph < w ? 1.0f : -1.0f) + polyBlep(ph, dt) - polyBlep(wrap01(ph - w + 1.0f), dt);
}
// Twisted (perf P1): a phase kept as a 0.64 fixed-point fraction of a cycle (it wraps
// by itself and adds with two integer instructions), read as a float.
// x / 2^64 as a float, rounded to nearest (ties to even) like a double-to-float
// conversion: the top 32 significant bits plus a sticky bit, then one exact scale.
inline float phaseToFloat(uint64_t x)
{
    const uint32_t hi = static_cast<uint32_t>(x >> 32), lo = static_cast<uint32_t>(x);
    uint32_t top, rest;
    int shift;
    if (hi != 0u)
    {
        const int n = __builtin_clz(hi);
        top = n != 0 ? (hi << n) | (lo >> (32 - n)) : hi;
        rest = n != 0 ? lo << n : lo;
        shift = n;
    }
    else if (lo != 0u)
    {
        const int n = __builtin_clz(lo);
        top = lo << n;
        rest = 0u;
        shift = 32 + n;
    }
    else
    {
        return 0.0f;
    }
    top |= rest != 0u ? 1u : 0u;
    const uint32_t scaleBits = static_cast<uint32_t>(127 - 32 - shift) << 23; // 2^-(32+shift)
    float scale;
    std::memcpy(&scale, &scaleBits, sizeof(scale));
    return static_cast<float>(top) * scale;
}

// Twisted (perf P1, review of Build E): a phase in [0, 1) that steps exactly as the double
//     cph += step; if (cph >= 1.0) cph -= 1.0;
// does, rounding included, without double arithmetic (which this FPU does in library calls).
// The value is held in 96-bit fixed point (hi: 2^-1 .. 2^-64, lo: 2^-65 .. 2^-96): every value
// the double loop can reach fits (a step of at least 2^-40 and a start that is a double of at
// least 2^-40 or zero), and each sum is rounded to 53 significant bits, ties to even, as the
// double addition rounds it. read() is (float)cph. Checked against the double loop in test_phase.cpp.
struct DoublePhase
{
    uint64_t hi = 0;
    uint32_t lo = 0;
    uint64_t stepHi = 0;
    uint32_t stepLo = 0;

    static void split(double v, uint64_t& h, uint32_t& l) // v in [0, 1), exactly
    {
        const double s = v * 18446744073709551616.0; // exact (a power of two)
        h = static_cast<uint64_t>(s);
        l = static_cast<uint32_t>((s - static_cast<double>(h)) * 4294967296.0); // both exact
    }
    void start(double phase, double step)
    {
        split(phase, hi, lo);
        split(step, stepHi, stepLo);
    }
    float read() const { return phaseToFloat(hi | (lo != 0u ? 1u : 0u)); } // lo: below float's rounding bit
    void advance()
    {
        // the exact sum, 1 + 96 bits
        const uint32_t l = lo + stepLo;
        const uint64_t h = hi + stepHi + (l < lo ? 1u : 0u);
        const bool one = h < hi; // the sum reached 1 (it stays below 2)
        uint64_t H = h, L = static_cast<uint64_t>(l) << 32; // 128-bit view, the low 32 bits zero
        int drop;                                          // bits below the result's last place
        if (one)
            drop = 128 - 52; // [1, 2): the last place is 2^-52
        else
        {
            const int k = H != 0u ? __builtin_clzll(H) + 1 : 64 + __builtin_clzll(L) + 1; // in [2^-k, 2^-(k-1))
            drop = 128 - (k + 52);
        }
        if (drop > 0)
        {
            // round to nearest, ties to even, at bit 'drop'
            bool up, tie, odd;
            if (drop >= 64)
            {
                const int d = drop - 64; // the whole of L and the low d bits of H go (d < 64)
                if (d == 0)
                {
                    up = (L >> 63) != 0u;               // the first dropped bit
                    tie = up && (L << 1) == 0u;         // ... and nothing below it
                    odd = (H & 1u) != 0u;
                }
                else
                {
                    const uint64_t mask = ~0ull >> (64 - d);
                    const uint64_t half = 1ull << (d - 1);
                    const uint64_t rem = H & mask;
                    up = rem > half || (rem == half && L != 0u);
                    tie = rem == half && L == 0u;
                    odd = ((H >> d) & 1u) != 0u;
                    H &= ~mask;
                }
                if (tie)
                    up = odd;
                L = 0u;
                if (up)
                {
                    const uint64_t before = H;
                    H += d != 0 ? (1ull << d) : 1u;
                    if (H < before) // rounded up to 1 (or to 2)
                    {
                        hi = 0u; // 1.0 - 1.0, or (2.0 cannot happen: the sum stays below 2 - 2^-53)
                        lo = 0u;
                        return;
                    }
                }
            }
            else
            {
                const int d = drop; // the low d bits of L go (d > 32: the low 32 are zero)
                const uint64_t mask = ~0ull >> (64 - d);
                const uint64_t half = 1ull << (d - 1);
                const uint64_t rem = L & mask;
                tie = rem == half;
                odd = ((L >> d) & 1u) != 0u;
                up = rem > half || (tie && odd);
                L &= ~mask;
                if (up)
                {
                    const uint64_t before = L;
                    L += 1ull << d;
                    if (L < before)
                        H++; // cannot carry out of H: the value is below 2^-12 here
                }
            }
        }
        hi = H;
        lo = static_cast<uint32_t>(L >> 32);
        // (one: the value was in [1, 2); dropping the carry is the "cph -= 1.0", exact)
    }
};

inline float noteToInc(float note) { return 440.0f * std::exp2((note - 69.0f) / 12.0f) / kSr; }
// times 1 ms .. 10 s over 0..127 (DREADNOUGHT's envelope scale)
inline float valueToMs(int v) { return std::pow(1.075254f, static_cast<float>(std::clamp(v, 0, 127))); }
// a one-pole coefficient per tick of n samples covering ~99 % of the way in that time
inline float tickCoef(int v, int n)
{
    return std::min(1.0f, 1.0f - std::exp(-4.6f * n / (valueToMs(v) * 0.001f * kSr)));
}
inline float cutoffHz(float steps) // 0..127: 30 Hz .. 16 kHz, log
{
    return 30.0f * std::pow(16000.0f / 30.0f, std::clamp(steps, 0.0f, 127.0f) / 127.0f);
}
inline float lfoHz(int v) // 0.05 .. 20 Hz, log
{
    return 0.05f * std::pow(400.0f, static_cast<float>(std::clamp(v, 0, 127)) / 127.0f);
}
inline std::string msText(int v)
{
    const float ms = valueToMs(v);
    char b[16];
    if (ms < 1000.0f)
        snprintf(b, sizeof(b), "%d ms", static_cast<int>(ms + 0.5f));
    else
        snprintf(b, sizeof(b), "%.1f s", static_cast<double>(ms / 1000.0f));
    return b;
}
inline std::string hzText(float hz)
{
    char b[16];
    if (hz < 1000.0f)
        snprintf(b, sizeof(b), "%d Hz", static_cast<int>(hz + 0.5f));
    else
        snprintf(b, sizeof(b), "%.1f kHz", static_cast<double>(hz / 1000.0f));
    return b;
}
inline std::string intText(int v, bool sign = false)
{
    char b[16];
    snprintf(b, sizeof(b), sign ? "%+d" : "%d", v);
    return b;
}

// a 4-pole zero-delay-feedback ladder (Zavalishin's topology), its input through a soft clip
struct Ladder
{
    float s[4] = {};
    float G = 0.5f, k = 0.0f;
    void set(float hz, float res01to4) // res: 0 .. ~4.3 (self-oscillates past 4)
    {
        const float g = std::tan(3.14159265f * std::min(hz, 18000.0f) / kSr);
        G = std::min(g / (1.0f + g), 0.75f);
        k = res01to4;
    }
    float tick(float x, float comp)
    {
        float in = std::clamp(x, -4.0f, 4.0f) * comp;
        float S = G * s[0] + s[1];
        S = G * S + s[2];
        S = G * S + s[3];
        S *= (1.0f - G);
        const float G4 = G * G * G * G;
        const float y = (G4 * in + S) / (1.0f + k * G4);
        float u = 2.0f * softClip((in - k * y) * 0.5f);
        for (int j = 0; j < 4; j++)
        {
            const float v = G * (u - s[j]);
            u = v + s[j];
            s[j] = u + v;
        }
        return u;
    }
    void reset(float seed = 0.0f)
    {
        s[0] = seed;
        s[1] = s[2] = s[3] = 0.0f;
    }
};
} // namespace dsp

} // namespace polysynth::twisted
