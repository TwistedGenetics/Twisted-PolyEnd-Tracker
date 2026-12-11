// Twisted (TWP-F02 / F03): host test of CRAFTY's staged patch changes (craftyBeginStagedUpdate / Commit), through the
// real voice. Not part of the firmware.
//   stage_test <patches.bin>
// For each patch, as PRESET 0 + knobs (CraftyPatchModel::knobsFor): (1) a voice playing INIT, given the patch inside a
// staged update mid-note, plays exactly what INIT alone plays until the commit (nothing applied early); (2) a voice
// given the patch in a staged update plays, from its next block, bit-identically to a voice given the same values
// one at a time (applied together and completely). Exit 1 on a difference.
#include "CraftySynthVoice.h"
#include "CraftyPatchModel.h"
#include "PolySynth/MidiEvent.h"
#include "PolySynth/Patch.h"
#include "PolySynth/sdk/InstrumentVoice.h"

extern "C" {
#include "crafty/cr_inst.h"
}

#include <array>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace polysynth;

struct Rig
{
    std::unique_ptr<InstrumentVoice> v;
    InstrumentVoice::InstrumentVoiceContext ctx{ 120.0f };
    std::array<sample_t, kAudioBufferSize> l{}, r{};
    std::span<AudioBufferRef> noAux{};
    explicit Rig(InstrumentType& t) : v(t.createVoice(0)) {}
    void note(bool on)
    {
        MidiEvent e{};
        e.type = on ? MidiEvent::Type::kNoteOn : MidiEvent::Type::kNoteOff;
        e.data.note.note = 48;
        e.data.note.velocity = 100;
        v->onMidiEvent(ctx, e);
    }
    std::vector<float> block()
    {
        l.fill(0);
        r.fill(0);
        v->renderVoiceAudio(ctx, std::nullopt, AudioBufferStereoRef{ AudioBufferRef(l), AudioBufferRef(r) }, noAux);
        std::vector<float> o(l.begin(), l.end());
        o.insert(o.end(), r.begin(), r.end());
        return o;
    }
};

int main(int argc, char** argv)
{
    auto type = createCraftySynth();
    Patch::Metadata metadata{};
    alignas(16) static unsigned char noPatch[256];
    type->createMetadata(*reinterpret_cast<Patch*>(noPatch), metadata);
    std::vector<cr_patch_t> ps;
    FILE* f = fopen(argv[1], "rb");
    cr_patch_t p;
    while (f && fread(&p, sizeof p, 1, f) == 1)
        ps.push_back(p);
    cr_patch_t init;
    (void)cr_preset_get(nullptr, 0, &init);
    int bad = 0, bad2 = 0, n = 0;
    for (const auto& target : ps)
    {
        float knob[CR_NP];
        (void)crafty_model::knobsFor(init, target, knob);
        {   // CRAFTY's instance pool holds four voices: three here, then two
        Rig staged(*type), plain(*type), ref(*type);
        // ref: INIT only. plain: the values before the note. staged: the values inside a staged update, mid-note.
        for (int id = 0; id < CR_NP; id++)
            plain.v->onParamChange(id + 1, knob[id]);
        staged.note(true);
        plain.note(true);
        ref.note(true);
        for (int b = 0; b < 4; b++) // INIT for a while, both
        {
            if (staged.block() != ref.block())
                bad++;
            plain.block();
        }
        craftyBeginStagedUpdate();
        staged.v->onParamChange(0, 0.0f);
        for (int id = 0; id < CR_NP; id++)
            staged.v->onParamChange(id + 1, knob[id]);
        if (staged.block() != ref.block()) // staging: still INIT
            bad++;
        plain.block();
        craftyCommitStagedUpdate();
        staged.block();
        plain.block();
        }
        // (2) a staged load before a note plays exactly what loading the values one by one plays
        Rig a(*type), c(*type);
        craftyBeginStagedUpdate();
        a.v->onParamChange(0, 0.0f);
        for (int id = 0; id < CR_NP; id++)
            a.v->onParamChange(id + 1, knob[id]);
        craftyCommitStagedUpdate();
        for (int id = 0; id < CR_NP; id++)
            c.v->onParamChange(id + 1, knob[id]);
        a.block(); // silent: the staged values are applied here
        c.block();
        a.note(true);
        c.note(true);
        for (int k = 0; k < 120; k++)
        {
            if (k == 80)
            {
                a.note(false);
                c.note(false);
            }
            if (a.block() != c.block())
            {
                bad2++;
                break;
            }
        }
        n++;
    }
    printf("staged updates: %d patches; played before the commit: %d; differ from a value-by-value load: %d\n", n, bad,
           bad2);
    return bad || bad2 ? 1 : 0;
}
