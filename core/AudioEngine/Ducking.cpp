#include "Ducking.h"

#ifdef PLATFORM_IMX
#include "Audio.h"
#include "mtAudioEngine.h"

namespace ducking
{
namespace
{
Settings settings;
Envelope envelope;
float now = 1.0f;
uint32_t leaving = 0; // parts that were ducked and are no longer meant: they come back in one block (high half), then rest (low half)
}
bool running = false;

Settings get() { return settings; }

void set(const Settings& s)
{
    if (!s.valid())
        return;
    AudioNoInterrupts();
    envelope.set(s, AUDIO_SAMPLE_RATE_EXACT / AUDIO_BLOCK_SAMPLES);
    if (running)
        leaving |= (uint32_t)(settings.targets & ~s.targets) << 16;
    if (s.source == 0)
        envelope.end();
    settings = s;
    AudioInterrupts();
}

AUDIO_CORE_RAM void noteOn(int track, int instrument)
{
    if (settings.source == track + 1 && (settings.instrument == 0 || settings.instrument == instrument + 1))
    {
        envelope.trigger();
        running = true;
    }
}

AUDIO_CORE_RAM void block()
{
    const float was = now;
    now = envelope.next();
    running = now != 1.0f || was != 1.0f || leaving != 0; // one block more: then the slide has ended at exactly 1
    const uint32_t back = (leaving | leaving >> 16) & ~settings.targets;
    leaving >>= 16;
    const int32_t gain = (int32_t)(now * 65536.0f);
    auto* const fx = engine.getMixerAndFx();
    auto* const left = fx->getTracksMixer(MixerAndFxChannelType::kLeft);
    auto* const right = fx->getTracksMixer(MixerAndFxChannelType::kRight);
    for (int i = 0; i < kTargets; i++)
        if ((settings.targets | back) >> i & 1)
        {
            const int32_t g = back >> i & 1 ? 65536 : gain;
            left->slideTo(i, g);
            right->slideTo(i, g);
        }
}
} // namespace ducking
#endif
