// TWP-F04: SUB note-start consistency. Plays: fresh note | note, release, same note again while the
// release is still sounding | note then an overlapping second note (legato). Writes float32 mono.
#include ENGINE_HEADER
#include "PolySynth/MidiEvent.h"
#include "PolySynth/Patch.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <vector>
using namespace polysynth;
int main(int argc, char** argv)
{
    // usage: retrig out.f32 mode(0 fresh,1 retrigger,2 legato) note2 [id=value ...]
    const int mode = atoi(argv[2]), note2 = atoi(argv[3]);
    auto type = ENGINE_CREATE();
    Patch::Metadata metadata{};
    alignas(16) static unsigned char noPatch[256];
    type->createMetadata(*reinterpret_cast<Patch*>(noPatch), metadata);
    auto voice = type->createVoice(0);
    for (int i = 4; i < argc; i++) { int id; float v; if (sscanf(argv[i], "%d=%f", &id, &v) == 2) voice->onParamChange(id, v); }
    InstrumentVoice::InstrumentVoiceContext ctx{120.0f};
    std::array<sample_t, kAudioBufferSize> l{}, r{};
    std::span<AudioBufferRef> noAux{};
    FILE* out = fopen(argv[1], "wb");
    auto ev = [&](bool on, int note) { MidiEvent e{}; e.type = on ? MidiEvent::Type::kNoteOn : MidiEvent::Type::kNoteOff;
                                       e.data.note.note = (uint8_t)note; e.data.note.velocity = 100; voice->onMidiEvent(ctx, e); };
    auto blocks = [&](int n) { for (int b = 0; b < n; b++) { l.fill(0); r.fill(0);
        voice->renderVoiceAudio(ctx, std::nullopt, AudioBufferStereoRef{AudioBufferRef(l), AudioBufferRef(r)}, noAux);
        fwrite(l.data(), sizeof(float), l.size(), out); } };
    if (mode == 1) { ev(true, 36); blocks(103); ev(false, 36); blocks(14); }        // 0.3 s, then 40 ms of release
    if (mode == 2) { ev(true, 36); blocks(103); }                                    // 0.3 s held, then the next note
    ev(true, note2); blocks(35);
    fclose(out);
}
