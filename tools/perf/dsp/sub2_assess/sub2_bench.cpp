// Twisted (Phase 2, TWP-F04): SUB2's cost on the emulated Cortex-M7 (firmware compiler and options; run_cost.sh).
// The cases (sub2_cases.h, written by run_cost.sh from presets.py): each mode preset, and the costliest settings.
// Prints, per case, the mean and the largest instructions per 128-sample block of a held note and its release.
#include ENGINE_HEADER
#include "PolySynth/MidiEvent.h"
#include "PolySynth/Patch.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include <array>
#include <cstdint>
#include <cstdio>
using namespace polysynth;
extern "C" void tw_timer_start(void);
extern "C" uint32_t tw_timer_now(void);

struct Case
{
    const char* name;
    int n;
    int id[56];
    float v[56];
    int note;
};
#include "sub2_cases.h"

int main()
{
    auto type = ENGINE_CREATE();
    Patch::Metadata metadata{};
    alignas(16) static unsigned char noPatch[256];
    type->createMetadata(*reinterpret_cast<Patch*>(noPatch), metadata);
    tw_timer_start();
    InstrumentVoice::InstrumentVoiceContext ctx{ 120.0f };
    std::array<sample_t, kAudioBufferSize> l{}, r{};
    std::span<AudioBufferRef> noAux{};
    for (const Case& c : kCases)
    {
        auto voice = type->createVoice(0);
        for (int k = 0; k < c.n; k++)
            voice->onParamChange(c.id[k], c.v[k]);
        uint64_t sum = 0;
        uint32_t worst = 0;
        const int held = 160, rel = 40;
        for (int b = 0; b < held + rel; b++)
        {
            if (b == 0 || b == 60 || b == 100)
            {
                MidiEvent on{};
                on.type = MidiEvent::Type::kNoteOn;
                on.data.note.note = static_cast<uint8_t>(c.note + (b == 60 ? 5 : 0));
                on.data.note.velocity = 110;
                voice->onMidiEvent(ctx, on);
            }
            if (b == held)
            {
                MidiEvent off{};
                off.type = MidiEvent::Type::kNoteOff;
                off.data.note.note = static_cast<uint8_t>(c.note);
                voice->onMidiEvent(ctx, off);
            }
            l.fill(0);
            r.fill(0);
            const uint32_t t0 = tw_timer_now();
            voice->renderVoiceAudio(ctx, std::nullopt, AudioBufferStereoRef{ AudioBufferRef(l), AudioBufferRef(r) }, noAux);
            const uint32_t t = (tw_timer_now() - t0) * 40u;
            sum += t;
            if (t > worst)
                worst = t;
        }
        printf("%-28s mean %6lu, largest %6lu instructions per block\n", c.name, (unsigned long)(sum / (held + rel)),
               (unsigned long)worst);
    }
    return 0;
}
