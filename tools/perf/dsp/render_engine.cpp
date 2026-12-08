// Twisted Performance Recovery Programme - deterministic engine render (host).
// Builds one synth voice from the firmware's own engine source and renders it to a raw
// file (float32, stereo interleaved, 44.1 kHz), so two versions of an engine can be
// compared sample by sample (tools/perf/dsp/compare_engine.py).
//
// Build with -DTWISTED_HOST_TEST -DFEATURE_SYNTH -DENGINE_HEADER='"JunoSynthVoice.h"'
// -DENGINE_CREATE=createJunoSynth plus the engine's .cpp. Not part of the firmware.
//
//   render <out.f32> <note> <velocity 1-127> <blocks held> <blocks released> [id=value ...]
//          [auto=<id>,<min>,<max>,<every N blocks>,<seed>[,int] ...]
// "auto" changes a parameter to a new pseudo-random value every N blocks while the
// note plays (automation): the same sequence for the same seed.
#include ENGINE_HEADER
#include "PolySynth/MidiEvent.h"
#include "PolySynth/Patch.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

using namespace polysynth;

int main(int argc, char** argv)
{
    if (argc < 6)
    {
        fprintf(stderr, "usage: render out.f32 note velocity blocksHeld blocksReleased [id=value ...]\n");
        return 2;
    }
    const int note = atoi(argv[2]), velocity = atoi(argv[3]);
    const int held = atoi(argv[4]), released = atoi(argv[5]);

    auto type = ENGINE_CREATE();
    // createMetadata() registers the parameter handlers. The Twisted engines do not read
    // the patch there (Patch is an abstract class of the prebuilt library), so a
    // placeholder object is passed; an engine that did read it would crash here at once.
    Patch::Metadata metadata{};
    alignas(16) static unsigned char noPatch[256];
    type->createMetadata(*reinterpret_cast<Patch*>(noPatch), metadata);
    auto voice = type->createVoice(0);
    struct Automation
    {
        int id, every, whole;
        float lo, hi;
        uint32_t state;
    };
    std::vector<Automation> automation;
    for (int i = 6; i < argc; i++)
    {
        int id = 0;
        float value = 0;
        Automation a{};
        char kind[8] = {0};
        const int got = sscanf(argv[i], "auto=%d,%f,%f,%d,%u,%7s", &a.id, &a.lo, &a.hi, &a.every, &a.state, kind);
        if (got >= 5 && a.every > 0)
        {
            a.whole = strcmp(kind, "int") == 0;
            automation.push_back(a);
        }
        else if (sscanf(argv[i], "%d=%f", &id, &value) == 2)
            voice->onParamChange(id, value);
    }

    FILE* out = fopen(argv[1], "wb");
    if (out == nullptr)
        return 1;
    InstrumentVoice::InstrumentVoiceContext ctx{120.0f};
    std::array<sample_t, kAudioBufferSize> left{}, right{};
    std::vector<float> inter(2 * kAudioBufferSize);
    std::span<AudioBufferRef> noAux{};

    MidiEvent on{};
    on.type = MidiEvent::Type::kNoteOn;
    on.channel = 0;
    on.data.note.note = (uint8_t)note;
    on.data.note.velocity = (uint8_t)velocity;
    voice->onMidiEvent(ctx, on);
    for (int b = 0; b < held + released; b++)
    {
        if (b == held)
        {
            MidiEvent off = on;
            off.type = MidiEvent::Type::kNoteOff;
            voice->onMidiEvent(ctx, off);
        }
        for (Automation& a : automation)
        {
            if (b % a.every != 0)
                continue;
            a.state = a.state * 1664525u + 1013904223u;
            float v = a.lo + (a.hi - a.lo) * (float)(a.state >> 8) / 16777216.0f;
            if (a.whole)
                v = (float)(int)(v + 0.5f);
            voice->onParamChange(a.id, v);
        }
        left.fill(0);
        right.fill(0);
        voice->renderVoiceAudio(ctx, std::nullopt, AudioBufferStereoRef{AudioBufferRef(left), AudioBufferRef(right)}, noAux);
        for (size_t i = 0; i < kAudioBufferSize; i++)
        {
            inter[2 * i] = left[i];
            inter[2 * i + 1] = right[i];
        }
#ifdef TW_SELFTEST_BREAK
        // CI self-test only (TW_SELFTEST_BREAK=dsp): one bit of one sample per block, so the comparison must fail
        {
            uint32_t bits;
            memcpy(&bits, &inter[0], sizeof(bits));
            bits ^= 1u;
            memcpy(&inter[0], &bits, sizeof(bits));
        }
#endif
        fwrite(inter.data(), sizeof(float), inter.size(), out);
    }
    fclose(out);
    return 0;
}
