#pragma once
// Twisted (TG-121): the Master EQ in an export. What you hear of it is made by the audio chip, behind everything that an export
// can write. So an export puts it on in software, where time does not matter: nothing of this runs while music plays.
// Five bands at the chip's frequencies, +-12 dB. The curves are close to the chip's, not measured against it.
#include <algorithm>
#include <cmath>
#include <cstdint>

class MasterEq
{
  public:
    static constexpr int kBands = 5;
    static constexpr float kHz[kBands] = { 115.0f, 330.0f, 990.0f, 3000.0f, 9900.0f };

    // setting: -1 to 1 for each band. false: nothing to do
    bool start(const float* setting, float sampleRate)
    {
        used = 0;
        for (int i = 0; i < kBands; i++)
        {
            const float db = 12.0f * std::clamp(setting[i], -1.0f, 1.0f);
            if (std::fabs(db) < 0.05f)
                continue;
            const float a = std::pow(10.0f, db / 40.0f), w = 6.28318531f * kHz[i] / sampleRate, alpha = std::sin(w) / (2.0f * 0.9f), c = std::cos(w);
            const float scale = 1.0f / (1.0f + alpha / a);
            band[used++] = { (1.0f + alpha * a) * scale, -2.0f * c * scale, (1.0f - alpha * a) * scale, (1.0f - alpha / a) * scale, {}, {} };
        }
        return used > 0;
    }
    void process(int16_t* leftRight, int frames)
    {
        for (int i = 0; i < 2 * frames && used > 0; i++)
        {
            float x = leftRight[i];
            for (int k = 0; k < used; k++)
            {
                Band& b = band[k];
                const float y = b.b0 * x + b.z1[i & 1];
                b.z1[i & 1] = b.b1 * (x - y) + b.z2[i & 1]; // b1 is a1 as well
                b.z2[i & 1] = b.b2 * x - b.a2 * y;
                x = y;
            }
            leftRight[i] = static_cast<int16_t>(std::lround(std::clamp(x, -32767.0f, 32767.0f)));
        }
    }

  private:
    struct Band { float b0, b1, b2, a2, z1[2], z2[2]; };
    Band band[kBands] = {};
    int used = 0;
};
