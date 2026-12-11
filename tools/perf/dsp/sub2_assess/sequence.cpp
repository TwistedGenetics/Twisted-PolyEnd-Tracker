// Twisted (Phase 2, TWP-F04): plays a script of events on one engine voice (host build of the firmware's source) and
// writes the left channel as float32.
//   sequence out.f32 event...
//   events: on:<note>:<velocity>  off:<note>  b:<blocks>  p:<param id>=<value>
#include ENGINE_HEADER
#include "PolySynth/MidiEvent.h"
#include "PolySynth/Patch.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include <array>
#include <cstdio>
#include <cstdlib>
using namespace polysynth;

int main(int argc, char** argv)
{
    if (argc < 3)
        return 2;
    auto type = ENGINE_CREATE();
    Patch::Metadata metadata{};
    alignas(16) static unsigned char noPatch[256];
    type->createMetadata(*reinterpret_cast<Patch*>(noPatch), metadata);
    auto voice = type->createVoice(0);
    InstrumentVoice::InstrumentVoiceContext ctx{ 120.0f };
    std::array<sample_t, kAudioBufferSize> l{}, r{};
    std::span<AudioBufferRef> noAux{};
    FILE* out = fopen(argv[1], "wb");
    if (!out)
        return 1;
    for (int i = 2; i < argc; i++)
    {
        int a = 0, b = 0;
        float v = 0;
        if (sscanf(argv[i], "on:%d:%d", &a, &b) == 2 || sscanf(argv[i], "off:%d", &a) == 1)
        {
            MidiEvent e{};
            e.type = argv[i][1] == 'n' ? MidiEvent::Type::kNoteOn : MidiEvent::Type::kNoteOff;
            e.data.note.note = static_cast<uint8_t>(a);
            e.data.note.velocity = static_cast<uint8_t>(b ? b : 64);
            voice->onMidiEvent(ctx, e);
        }
        else if (sscanf(argv[i], "p:%d=%f", &a, &v) == 2)
            voice->onParamChange(a, v);
        else if (sscanf(argv[i], "b:%d", &a) == 1)
            for (int k = 0; k < a; k++)
            {
                l.fill(0);
                r.fill(0);
                voice->renderVoiceAudio(ctx, std::nullopt, AudioBufferStereoRef{ AudioBufferRef(l), AudioBufferRef(r) },
                                        noAux);
                fwrite(l.data(), sizeof(float), l.size(), out);
            }
    }
    fclose(out);
    return 0;
}
