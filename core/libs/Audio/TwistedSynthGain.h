#pragma once
// Twisted (OD-013): the synth parts' post-fader soft clip with the gain's dB-to-linear conversion (a powf) done once
// per gain change instead of once per channel every block. The loop is polysynth::sdk::saturateSoftClip's
// (synth/include/PolySynth/sdk/SynthVoiceSDK.h); tools/perf/arm/softclip_check.cpp compares the two on the
// firmware's compiler, bit for bit.
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>

// saturateSoftClip(buf, gainDb) with gainRaw == dbToAmplitude(gainDb)
inline void twSaturateSoftClipLinear(std::span<float> buf, const float gainRaw)
{
    for (auto& element : buf)
    {
        float sample = std::clamp(element * gainRaw, -1.5f, 1.5f);
        sample = sample - (sample * sample * sample) / 6.72f;
        element = std::clamp(sample, -1.0f, 1.0f);
    }
}

// toLinear(db), kept until db changes (compared bit for bit)
struct TwGainCache
{
    uint32_t dbBits = 0;
    float linear = 0.0f;
    bool valid = false;

    template <class ToLinear> float get(float db, ToLinear toLinear)
    {
        uint32_t bits;
        std::memcpy(&bits, &db, sizeof bits);
        if (!valid || bits != dbBits)
        {
            linear = toLinear(db);
            dbBits = bits;
            valid = true;
        }
        return linear;
    }
};
