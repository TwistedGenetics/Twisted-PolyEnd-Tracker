// Twisted (TG-114): the list of what moves what, for every synth of the firmware. The factory ones from
// factory_synth_params.txt: their parameters as their library gives them
#include "ModRoutes.h"
#include "CraftySynthVoice.h"
#include "ChiptuneSynthVoice.h"
#include "FmSynthVoice.h"
#include "JunoSynthVoice.h"
#include "ReeseSynthVoice.h"
#include "Sub2SynthVoice.h"
#include "SubSynthVoice.h"
#include "../../tools/crafty_library/fake_patch.h"
#include <fstream>
#include <sstream>
#include <iostream>
using namespace twisted_routes;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
static std::string all(const polysynth::Patch& p, int* count = nullptr) { Route r[kMost]; const int n = list(p, r, kMost); if (count) *count = n; std::string s; for (int i = 0; i < n; i++) { CHECK(r[i].param >= 0 && r[i].param < (int)p.getMetadata().params.size() && strlen(r[i].text) > 2); for (int k = 0; k < i; k++) CHECK(r[k].param != r[i].param); s += r[i].text; s += " | "; } return s; }
int main()
{
    std::ifstream f("tools/song/factory_synth_params.txt"); std::string line; std::map<std::string, std::unique_ptr<FakePatch>> factory; FakePatch* now = nullptr; CHECK(f.good());
    while (std::getline(f, line))
    {
        if (line.rfind("== ", 0) == 0) { std::string name = line.substr(line.rfind(' ') + 1); factory[name] = std::make_unique<FakePatch>(); now = factory[name].get(); continue; }
        const size_t end = line.find(']'); if (line.empty() || line[0] != '[' || end == std::string::npos) continue;
        polysynth::Patch::Metadata::EditorLayout::EditorSection s; s.name = line.substr(1, end - 1); size_t at = end + 2;
        while (at < line.size()) { const size_t colon = line.find(':', at), range = line.find("..", colon), open = line.rfind('(', range), close = line.find(')', range); const int id = atoi(line.c_str() + at); if ((int)now->m.params.size() <= id) now->m.params.resize(id + 1); now->m.params[id].displayName = line.substr(colon + 1, open - colon - 1); s.elements.push_back({ .type = polysynth::Patch::Metadata::EditorLayout::EditorElement::Type::kParam, .id = id }); at = close + 2; }
        now->m.layoutFlat.sections.push_back(s);
    }
    CHECK(factory.size() == 6); for (auto& [n, p] : factory) printf("%-5s %s\n", n.c_str(), all(*p).c_str());
    CHECK(all(*factory["ACD"]) == "LFO > Pitch | Env > PW | LFO > PW | Env > Cutoff | Key > Cutoff | LFO > Cutoff | "); CHECK(all(*factory["FAT"]) == "LFO > Oscillator | Env > Cutoff | LFO > Cutoff | "); CHECK(all(*factory["PERC"]).empty());
    for (const char* n : { "VAP", "WTFM" }) { int c; (void)all(*factory[n], &c); CHECK(c == 8); auto& p = *factory[n]; for (auto& q : p.m.params) if (q.displayName == "Src 2") q.valueFormatter = [](const polysynth::Patch&, float) { return std::string("LFO 2"); }; else if (q.displayName == "Dest 2") q.valueFormatter = [](const polysynth::Patch&, float) { return std::string("A very long destination"); }; CHECK(all(p).find("LFO 2 > A very long des") != std::string::npos); }
    const std::pair<const char*, std::unique_ptr<polysynth::InstrumentType>> ours[] = { { "CHIP", polysynth::createChiptuneSynth() }, { "REESE", polysynth::createReeseSynth() }, { "CRAFTY", polysynth::createCraftySynth() }, { "SUB", polysynth::createSubSynth() }, { "JUNO", polysynth::createJunoSynth() }, { "DX7", polysynth::createFmSynth() }, { "SUB2", polysynth::createSub2Synth() } };
    for (auto& [n, t] : ours) { FakePatch p; t->createMetadata(p, p.m); int c; const std::string s = all(p, &c); printf("%-6s %s\n", n, s.c_str()); CHECK(c >= 2); CHECK(strcmp(n, "CRAFTY") != 0 || (c == 10 && s.find("LFO 1 > NONE") != std::string::npos)); }
    printf("what moves what: all passed\n");
}
