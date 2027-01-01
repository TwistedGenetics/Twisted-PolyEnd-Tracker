// Twisted (TG-109, 115, 116): what the knobs of SUB, SUB2, JUNO and REESE stand for. The same value reached from two presets
// reads the same on the synth's own screen, and the picture of the filter is right for every setting
#include "FilterShape.h"
#include "JunoSynthVoice.h"
#include "PresetOffsets.h"
#include "ReeseSynthVoice.h"
#include "Sub2SynthVoice.h"
#include "SubSynthVoice.h"
#include "../../tools/crafty_library/fake_patch.h"
#include <cstdio>
#include <random>
bool twisted_offsets::ofCrafty(int, int, Base&) { return false; }
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
int main()
{
    using namespace polysynth;
    std::mt19937 rnd(3);
    const std::pair<InstrumentTypeId, std::unique_ptr<InstrumentType>> all[] = { { InstrumentTypeId::kSubSynth, createSubSynth() }, { InstrumentTypeId::kSub2Synth, createSub2Synth() }, { InstrumentTypeId::kJunoSynth, createJunoSynth() }, { InstrumentTypeId::kReeseSynth, createReeseSynth() } };
    long n = 0;
    for (auto& [type, synth] : all)
    {
        FakePatch a, b; synth->createMetadata(a, a.m); b.m.params.clear(); int counted = 0, envelope = 0;
        const auto& params = a.m.params; const int presets = (int)params[0].maxValue + 1; CHECK(presets > 3);
        twisted_offsets::Base from, to; CHECK(!twisted_offsets::baseOf(type, 0, 0, from) && !twisted_offsets::baseOf(type, 0, (int)params.size(), from));
        for (int id = 1; id < (int)params.size(); id++)
        {
            const bool here = twisted_offsets::baseOf(type, 0, id, from); counted += here; envelope += here && params[id].displayName.find("Attack") != std::string::npos;
            if (!here) { CHECK(params[id].isEnum || params[id].minValue >= -30); continue; } // a list, or a value of its own
            CHECK(!params[id].isEnum && from.high > from.low);
            for (int k = 0; k < 400; k++)
            {
                const int pa = rnd() % presets, pb = rnd() % presets; CHECK(twisted_offsets::baseOf(type, pa, id, from) && twisted_offsets::baseOf(type, pb, id, to));
                CHECK(from.value >= from.low && from.value <= from.high); const float knob = float(int(rnd() % 255) - 127) * (k % 4 ? 1.0f : 0.1f);
                const int is = from.with(knob); a.v[0] = (float)pa; a.v[id] = std::round(knob); b.v[0] = (float)pb; b.v[id] = float(is - to.value); if (params[id].displayName == "Transpose") continue;
                const std::string x = params[id].valueFormatter(a, a.v[id]), y = params[id].valueFormatter(b, b.v[id]); if (x != y) { printf("%s: %s and %s\n", params[id].displayName.c_str(), x.c_str(), y.c_str()); return 1; } n++;
            }
        }
        CHECK(counted > 10 && envelope >= 1); int cut = 0, peak = 0; for (auto& p : params) { cut += twisted_filter::knobOf(p.displayName.c_str()) == twisted_filter::kCutoff; peak += twisted_filter::knobOf(p.displayName.c_str()) == twisted_filter::kPeak; } CHECK(cut == 1 && peak == 1);
    }
    CHECK(twisted_filter::knobOf("LFO > Cutoff") == twisted_filter::kNone && twisted_filter::knobOf("RESO") == twisted_filter::kPeak && twisted_filter::knobOf("Filter Cutoff") == twisted_filter::kCutoff);
    for (int c = 0; c <= 20; c++) for (int r = 0; r <= 20; r++) for (int k = 0; k <= 20; k++)
    {
        int8_t p[64]; twisted_filter::points(c / 20.0f, r / 20.0f, k / 20.0f, p, 64); int top = 0; for (int i = 0; i < 64; i++) { CHECK(p[i] >= 0); if (p[i] > p[top]) top = i; }
        if (k == 0) CHECK(c < 2 || abs(p[0] - 80) <= 6); if (k == 20) CHECK(c > 18 || abs(p[63] - 80) <= 6); // passes what it lets through
        if (k == 0 && c < 14) CHECK(p[63] < 50); if (k == 20 && c > 6) CHECK(p[0] < 50); if (r > 9 && k % 10 == 0 && c > 0 && c < 20) CHECK(abs(top - int(std::lround(63 * c / 20.0f))) <= 1); // and the peak is at the cutoff
    }
    printf("preset offsets and filter pictures: %ld values passed\n", n);
}
