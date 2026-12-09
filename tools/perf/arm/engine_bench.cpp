// Twisted: a Twisted synth engine (JUNO, REESE, SUB, ...) on the emulated Cortex-M7, built with the
// firmware's compiler and options. Each case sets every parameter at random within its range, plays
// one note with some parameters automated, and prints a 64-bit hash of every output sample's bits and
// the instructions per block. Two builds are bit-exact on the Tracker's own code and maths library
// when every hash matches. The cases are fixed (same seeds), so two builds play the same cases.
#include ENGINE_HEADER
#include "PolySynth/MidiEvent.h"
#include "PolySynth/Patch.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include <array>
#include <cstdio>
#include <cstring>
#include <cstdint>
using namespace polysynth;
extern "C" void tw_timer_start(void);
extern "C" uint32_t tw_timer_now(void);

static uint32_t rng;
static float uni() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) / 16777216.0f; }

int main()
{
    auto type = ENGINE_CREATE();
    Patch::Metadata metadata{};
    alignas(16) static unsigned char noPatch[256];
    type->createMetadata(*reinterpret_cast<Patch*>(noPatch), metadata);
    const int nparams = (int)metadata.params.size();
    std::array<float, 512> lo{}, hi{};
    for (int i = 0; i < nparams && i < 512; i++)
    {
        lo[i] = (float)metadata.params[i].minValue;
        hi[i] = (float)metadata.params[i].maxValue;
    }
    tw_timer_start();
    uint64_t totalTicks = 0;
    InstrumentVoice::InstrumentVoiceContext ctx{120.0f};
    std::array<sample_t, kAudioBufferSize> left{}, right{};
    std::span<AudioBufferRef> noAux{};
    for (int c = 0; c < TW_CASES; c++)
    {
        rng = 0x9E3779B9u * (uint32_t)(c + 1);
        auto voice = type->createVoice(0);
        const bool whole = (c & 1) != 0;
        auto pick = [&](int id) { float v = lo[id] + (hi[id] - lo[id]) * uni(); return whole ? (float)(int)(v + 0.5f) : v; };
        if (c % 5 != 0) // one case in five plays the defaults
            for (int id = 0; id < nparams; id++)
                voice->onParamChange(id, pick(id));
        MidiEvent on{};
        on.type = MidiEvent::Type::kNoteOn;
        on.data.note.note = (uint8_t)(24 + (c * 7) % 72);
        on.data.note.velocity = (uint8_t)(1 + (c * 37) % 127);
        voice->onMidiEvent(ctx, on);
        uint64_t h = 1469598103934665603ull;
        const uint32_t t0 = tw_timer_now();
        const int held = 96, rel = 48;
        for (int b = 0; b < held + rel; b++)
        {
            if (b == held)
            {
                MidiEvent off = on;
                off.type = MidiEvent::Type::kNoteOff;
                voice->onMidiEvent(ctx, off);
            }
            if (c % 3 == 2 && b % 16 == 8 && nparams > 0)
            {
                const int id = (int)(uni() * (float)nparams) % nparams;
                voice->onParamChange(id, pick(id));
            }
            left.fill(0);
            right.fill(0);
            voice->renderVoiceAudio(ctx, std::nullopt, AudioBufferStereoRef{AudioBufferRef(left), AudioBufferRef(right)}, noAux);
            for (size_t i = 0; i < kAudioBufferSize; i++)
            {
                uint32_t u;
                memcpy(&u, &left[i], 4);
                h = (h ^ u) * 1099511628211ull;
                memcpy(&u, &right[i], 4);
                h = (h ^ u) * 1099511628211ull;
            }
        }
        const uint32_t t = tw_timer_now() - t0;
        totalTicks += t;
        printf("case %d note %d: hash %08lx%08lx, %lu instructions per block\n", c, (int)on.data.note.note, (unsigned long)(h >> 32),
               (unsigned long)h, (unsigned long)((uint64_t)t * 40u / (uint64_t)(held + rel)));
    }
    printf("total: %lu million instructions\n", (unsigned long)(totalTicks * 40u / 1000000u));
    return 0;
}
