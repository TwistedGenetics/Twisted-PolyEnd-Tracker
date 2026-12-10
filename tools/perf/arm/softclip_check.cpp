// Twisted (OD-013): polysynth::sdk::saturateSoftClip(buf, gainDb) against twSaturateSoftClipLinear(buf, cached
// dbToAmplitude(gainDb)), built with the firmware's compiler and options and run on the emulated Cortex-M7.
// Every output sample is compared bit for bit, gains changing between blocks as the part gain does.
#include "PolySynth/sdk/SynthVoiceSDK.h"
#include "TwistedSynthGain.h"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

static uint32_t rng = 12345u;
static uint32_t next() { rng = rng * 1664525u + 1013904223u; return rng; }
static float uniform(float lo, float hi) { return lo + (hi - lo) * static_cast<float>(next() >> 8) / 16777216.0f; }

int main()
{
    const float gains[] = { -90.5f, -90.0f, -89.99f, -60.0f, -24.0f, -12.3f, -6.0f, -1e-4f, -0.0f, 0.0f, 0.5f, 3.0f, 6.0f, 12.0f, 24.0f };
    const float specials[] = { 0.0f, -0.0f, 1.0f, -1.0f, 1.5f, -1.5f, 1e-30f, -1e-30f, 3.0f, -3.0f, 1e6f, -1e6f };
    TwGainCache cache;
    long differ = 0, cases = 0;
    for (int block = 0; block < 6000; block++)
    {
        const float db = (block % 3 == 0) ? gains[(block / 3) % 15] : (block % 3 == 1 ? uniform(-100.0f, 30.0f) : gains[block % 15]);
        std::array<float, polysynth::kAudioBufferSize> a{}, b{};
        for (size_t i = 0; i < a.size(); i++)
        {
            a[i] = (next() % 17 == 0) ? specials[next() % 12] : uniform(-3.0f, 3.0f);
            b[i] = a[i];
        }
        polysynth::sdk::saturateSoftClip(a, db);
        twSaturateSoftClipLinear(b, cache.get(db, polysynth::sdk::dbToAmplitude));
#ifdef TW_SELFTEST_BREAK
        if (block == 100) b[5] = b[5] + 1.0f;
#endif
        cases++;
        if (std::memcmp(a.data(), b.data(), sizeof(float) * a.size()) != 0)
            differ++;
    }
    std::printf("softclip (OD-013): %ld of %ld blocks differ\n", differ, cases);
    return differ == 0 ? 0 : 1;
}
