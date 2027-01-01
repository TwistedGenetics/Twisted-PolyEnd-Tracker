// Twisted (CE-009): the firmware's own synth class with plugins and the library's real patch files, on the emulated
// Cortex-M7: choosing, saving and opening projects, missing plugins, presets. run_synth_check.sh
#include "Synth.h"
#include "synth_stub.h"
#include "PolySynth/Synth.h"
#include "PolySynth/sdk/InstrumentTypeRegistry.h"
#include <cstdio>
extern "C" const uint8_t psyn_a[], psyn_a_end[], psyn_b[], psyn_b_end[];
namespace polysynth
{
extern std::unique_ptr<InstrumentType> createMidiOut(); extern std::unique_ptr<InstrumentType> createSimpleAnalogSynth(); extern std::unique_ptr<InstrumentType> createFatAnalogSynth(); extern std::unique_ptr<InstrumentType> createVASynth(); extern std::unique_ptr<InstrumentType> createFMSynth(); extern std::unique_ptr<InstrumentType> createDrumSynth(); extern std::unique_ptr<InstrumentType> createShapingSynth();
void InstrumentTypeRegistry::registerInstrumentTypes(InstrumentTypeRegistry& r, const Synth::Allocator&)
{
    r.addInstrumentType((int)InstrumentTypeId::kMidiOut, createMidiOut()); r.addInstrumentType((int)InstrumentTypeId::kSimpleAnalogSynth, createSimpleAnalogSynth()); r.addInstrumentType((int)InstrumentTypeId::kFatAnalogSynth, createFatAnalogSynth()); r.addInstrumentType((int)InstrumentTypeId::kVASynth, createVASynth());
    r.addInstrumentType((int)InstrumentTypeId::kFMSynth, createFMSynth()); r.addInstrumentType((int)InstrumentTypeId::kDrumSynth, createDrumSynth()); r.addInstrumentType((int)InstrumentTypeId::kShapingSynth, createShapingSynth());
    twpsyn::registerTypes(r);
}
}
void disableAudioInterrupt() {} void enableAudioInterrupt() {}
Files newFileManager; Project mtProject; namespace twpsyn { bool scratchIsFree() { return true; } } extern "C" void twSysTickBody(uint32_t*) {} extern "C" bool twWatchdog(bool) { return true; } static mtEffect e0; mtEffect* sampleEditorEffect[2] = { &e0, nullptr };
alignas(32) int16_t externalRamSampleMemory[SAMPLE_MEMORY_SIZE / 2]; int16_t* externalRamEffectsBuff; alignas(32) uint8_t externalRamScratchBuff[SHARED_SCRATCH_MEMORY_SIZE];
struct Board : Platform { Card card; FileSystem* getFileSystem() override { return &card; }
#include "platform_rest.h"
};
static int failed;
static void check(bool ok, const char* what) { failed += !ok; printf("%s  %s\n", ok ? "ok  " : "FAIL", what); }
using twpsyn::kSynthType; using twpsyn::Result;
int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0); static Board board; Card& card = board.card; newFileManager.fs = &card; mtProject.max_memory = SAMPLE_MEMORY_SIZE;
    card.files["System/PluginTest.txt"] = { 1 }; card.files["System/Synths/A.psyn"].assign(psyn_a, psyn_a_end); card.files["System/Synths/B.psyn"].assign(psyn_b, psyn_b_end); card.files["System/Synths/bad.psyn"].assign(5000, 7);
    static Synth synth; synth.init(&board, [] { return tiny_optional<float>(170.f); }); auto& parts = mtProject.values.synthPart;
    for (int i = 0; i < 3; i++) { synth.initSynthPartSettings(i, parts[i]); parts[i].voiceCount = i == 0 ? 4 : 1; }
    synth.updateToSettings(mtProject.values, true); for (int i = 0; i < 3; i++) (void)synth.loadPatchFromWorkspace(i);
    auto saved = [&](const char* to) { synth.saveDirtyWorkspacePatches(); synth.copyWorkspacePatches("Workspace", to); auto v = mtProject.values; for (auto& q : v.synthPart) if (q.synthType == kSynthType) q.synthType = twpsyn::kStandIn; return v; }; // as writeProjectFileToFileStruct()
    auto open = [&](const char* from, const strMtValues& v) { synth.copyWorkspacePatches(from, "Workspace"); synth.releasePlugins(); check(twpsyn::sampleMemoryLimit() == SAMPLE_MEMORY_SIZE, "while the samples are loaded, all sample memory is theirs"); mtProject.values = v; for (int i = 0; i < 3; i++) synth.validateSynthPartSettings(i, parts[i]);
        const int missing = synth.openProjectPlugins(mtProject.values); synth.updateToSettings(mtProject.values, true); for (int i = 0; i < 3; i++) (void)synth.loadPatchFromWorkspace(i); return missing; };
    auto set = [&](int part, int k, float x) { synth.getPatch(part).setParamValue(k, x, polysynth::Patch::ParamChangeSource{}); synth.setPatchDirty(part); };
    auto get = [&](int part, int k) { return synth.getPatch(part).getParamValue(k).value_or(-99.f); };
    const auto plain = saved("Projects/plain"); check(!card.files.count("Projects/plain/synthplugins.bin"), "a project without plugins has no new file");

    parts[0].synthType = kSynthType; synth.setInstrumentType(0, Synth::typeIdOf(0, kSynthType)); check(synth.isPlugin(0) && synth.isPluginSilent(0) && synth.getSynthName(0) == "Synth 1 (no plugin)", "PLUG, nothing chosen yet: silent");
    check(synth.choosePlugin(0, "/System/Synths/bad.psyn") != Result::kOk && twpsyn::sampleMemoryLimit() == SAMPLE_MEMORY_SIZE, "a damaged file: refused, no memory taken");
    check(synth.choosePlugin(0, "/System/Synths/A.psyn") == Result::kOk && twpsyn::isOpen(0) && !synth.isPluginSilent(0), "chosen: loaded"); const std::string plugTitle = twpsyn::info(0).title; printf("      %s, %u KB\n", synth.getSynthName(0).c_str(), (unsigned)twpsyn::info(0).bytes / 1024);
    const auto& meta = synth.getPatch(0).getMetadata(); int k = 0; while (meta.params[k].isEnum || meta.params[k].maxValue - meta.params[k].minValue < 1) k++; const float lo = meta.params[k].minValue, hi = meta.params[k].maxValue, mine = lo + (hi - lo) * 0.25f, other = lo + (hi - lo) * 0.75f;
    check(meta.params.size() > 10 && card.files.count("Workspace/synthplugins.bin"), "its parameters are there; the name is kept in the project"); set(0, k, mine);
    const auto one = saved("Projects/one"); const auto file = card.files["Projects/one/0.patch"];
    check(synth.savePatch(0, "Mine") && synth.getPatchList(0).size() == 1 && card.files.count(std::string("Patches/PLUG-") + twpsyn::info(0).name + "/Mine.patch"), "a preset of its own, in its own folder");

    parts[1].synthType = kSynthType; check(synth.choosePlugin(1, "System/Synths/A.psyn") == Result::kOk && synth.getPatchList(1).size() == 1 && synth.loadPatch(1, "Mine") && get(1, k) == mine, "the preset loads in another part too");
    check(synth.choosePlugin(1, "System/Synths/B.psyn") == Result::kOk && synth.getPatchList(1).empty(), "another plugin: other presets");
    mtProject.instrument[1] = { 1, { 0 } }; const uint32_t end = twpsyn::sampleMemoryLimit() - 2048; mtProject.sampleMemory[1] = { { externalRamSampleMemory, nullptr }, end / 2, false }; mtProject.used_memory = end; memset(externalRamSampleMemory, 0x5A, end); // now the samples fill the rest
    const uint32_t bytes = twpsyn::info(1).bytes; check(synth.choosePlugin(1, "System/Synths/bad.psyn") != Result::kOk && twpsyn::isOpen(1) && twpsyn::info(1).bytes == bytes, "a refused file: the part keeps its plugin");
    parts[2].synthType = kSynthType; check(synth.choosePlugin(2, "System/Synths/A.psyn") == Result::kNoMemory, "no room beside the samples: refused");
    bool same = true; for (uint32_t i = 0; i < end; i++) same &= ((uint8_t*)externalRamSampleMemory)[i] == 0x5A; check(same, "the samples are untouched"); mtProject.instrument[1].isActive = 0; mtProject.used_memory = 0; parts[2].synthType = 0; synth.setInstrumentType(2, Synth::typeIdOf(2, 0));

    check(open("Projects/plain", plain) == 0 && !twpsyn::isOpen(0) && !twpsyn::isOpen(1) && twpsyn::sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && !card.files.count("Workspace/synthplugins.bin"), "a project without plugins: every byte is back, no file left over");
    check(open("Projects/one", one) == 0 && twpsyn::isOpen(0) && get(0, k) == mine && !twpsyn::isOpen(1), "the project with it: loaded again, the sound is the same");

    // missing
    const auto a = card.files["System/Synths/A.psyn"]; card.files.erase("System/Synths/A.psyn");
    check(open("Projects/one", one) == 1 && synth.isPluginSilent(0) && parts[0].synthType == kSynthType && !strcmp(synth.pluginFile(0), "A.psyn"), "the plugin is missing: silent, its name is known");
    synth.setPatchDirty(0); synth.initSynthPartMacrosValues(0, parts[0]); const auto again = saved("Projects/again"); synth.savePatchToWorkspace(0);
    check(card.files["Projects/again/0.patch"] == file && card.files["Projects/again/synthplugins.bin"] == card.files["Projects/one/synthplugins.bin"], "saved without the plugin: its patch and name are still there, byte for byte");
    card.files["Synths/A.psyn"] = a; check(open("Projects/again", again) == 0 && get(0, k) == mine, "the plugin is back (old folder): it sounds as before");
    // another plugin under the same name, damaged files
    set(0, k, other); auto v = saved("Projects/two"); const auto kept = card.files["Projects/two/0.patch"]; card.files["Synths/A.psyn"].assign(psyn_b, psyn_b_end); check(open("Projects/two", v) == 1 && synth.isPluginSilent(0), "another plugin under the same name: silent"); (void)saved("Projects/two"); check(card.files["Projects/two/0.patch"] == kept, "and the patch is kept");
    { auto newer = a; { const std::string title = plugTitle; auto at = std::search(newer.begin(), newer.end(), title.begin(), title.end()); check(title.size() > 3 && at != newer.end(), "its title is in the file"); if (at != newer.end()) at[1] ^= 0x20; } card.files["Synths/A.psyn"] = newer; const int m = open("Projects/two", v); if (m == 0) { check(synth.otherPluginVersions() == 1 && get(0, k) == other, "another version of it: plays, and it is told"); (void)saved("Projects/two"); check(open("Projects/two", v) == 0 && synth.otherPluginVersions() == 1, "saved with it: the first version stays known"); } else check(synth.isPluginSilent(0), "a longer file is refused by the loader: silent"); card.files["System/Synths/A.psyn"] = newer; card.files["Synths/A.psyn"] = a; check(open("Projects/two", v) == 0 && synth.otherPluginVersions() == 0, "two versions on the card: the project's own"); card.files.erase("System/Synths/A.psyn"); }
    bool fine = true; for (size_t i = 0; i < synth.getPatch(0).getMetadata().params.size(); i++) { const auto x = synth.getPatch(0).getParamValue(i); const auto& q = synth.getPatch(0).getMetadata().params[i]; fine &= !x.has_value() || (*x >= q.minValue && *x <= q.maxValue); }
    check(fine, "every value is within its limits"); card.files["Synths/A.psyn"] = a;
    card.files["Projects/two/synthplugins.bin"][20] ^= 1; check(open("Projects/two", v) == 1 && synth.isPluginSilent(0), "a damaged name file: silent, nothing else"); { const auto bad = card.files["Projects/two/synthplugins.bin"]; (void)saved("Projects/two"); check(card.files["Projects/two/synthplugins.bin"] == bad, "and it is not written over"); }
    // older firmware has opened the project, where the part is an ACD, and has saved it
    { (void)open("Projects/plain", plain); parts[0].synthType = 0; synth.setInstrumentType(0, Synth::typeIdOf(0, 0)); synth.savePatchToWorkspace(0); card.files["Projects/old/0.patch"] = card.files["Workspace/0.patch"]; card.files["Projects/old/synthplugins.bin"] = card.files["Projects/one/synthplugins.bin"]; auto acd = one; check(acd.synthPart[0].synthType == 0 && open("Projects/old", acd) == 0 && !synth.isPlugin(0) && parts[0].synthType == 0 && !card.files.count("Workspace/synthplugins.bin"), "saved by older firmware as an ACD: it stays an ACD"); }
    // the Tracker stops while a plugin is being loaded: the next start holds that one back, and only that one
    { using twpsyn::PluginTrial; const char* mark = PluginTrial::kFile; auto& trial = synth.pluginTrial(); uint32_t now = 1000; const auto run = [&](uint32_t ms) { trial.update(&card, now); now += ms; trial.update(&card, now); };
      trial = {}; card.files.erase(mark); check(open("Projects/one", one) == 0 && card.files.count(mark) && !synth.isPluginHeldBack(), "its name is on the card while it is on trial"); run(9000); check(card.files.count(mark), "after 9 s still"); run(2000); check(!card.files.count(mark), "after 10 s it is taken away");
      trial = {}; check(open("Projects/one", one) == 0 && !synth.isPluginHeldBack(), "the next start loads it"); const auto keptMark = card.files[mark];
      trial = {}; check(open("Projects/one", one) == 1 && synth.isPluginHeldBack() && synth.isPluginSilent(0) && !strcmp(synth.pluginFile(0), "A.psyn"), "the Tracker had stopped: held back, silent, its name kept");
      const auto heldFile = saved("Projects/held"); (void)heldFile; check(card.files["Projects/held/0.patch"] == card.files["Projects/one/0.patch"] && card.files["Projects/held/synthplugins.bin"] == card.files["Projects/one/synthplugins.bin"], "saved meanwhile: patch and name byte for byte");
      trial = {}; check(open("Projects/one", one) == 1 && synth.isPluginHeldBack(), "also at the start after that: no loop"); check(trial.mayLoad(&card, "B.psyn") && !trial.mayLoad(&card, "A.psyn"), "another plugin may load");
      check(synth.choosePlugin(0, "Synths/A.psyn") == Result::kOk && !synth.isPluginSilent(0), "chosen by hand: it loads"); run(11000); check(!card.files.count(mark), "and is trusted again after 10 s"); trial = {}; check(open("Projects/one", one) == 0, "so the next start loads it");
      bool whole = true; for (size_t bit = 0; bit < keptMark.size() * 8; bit++) { card.files[mark] = keptMark; card.files[mark][bit / 8] ^= 1 << bit % 8; trial = {}; whole &= trial.mayLoad(&card, "A.psyn"); } for (size_t n = 0; n < keptMark.size(); n++) { card.files[mark] = keptMark; card.files[mark].resize(n); trial = {}; whole &= trial.mayLoad(&card, "A.psyn"); } check(whole, "a damaged mark holds nothing back"); card.files[mark] = keptMark; trial = {}; check(!trial.mayLoad(&card, "A.psyn"), "the whole one does"); card.files.erase(mark); trial = {}; (void)open("Projects/one", one); run(11000); }
    { const auto said = card.files["System/PluginTest.txt"]; card.files.erase("System/PluginTest.txt"); synth.pluginTrial() = {}; check(open("Projects/one", one) == 1 && synth.isPluginSilent(0) && !synth.isPluginHeldBack() && synth.choosePlugin(0, "Synths/A.psyn") != Result::kOk, "a card that is no test card: no plugin is loaded, the patch is kept"); card.files["System/PluginTest.txt"] = said; synth.pluginTrial() = {}; }
    // back to a built-in synth
    check(open("Projects/one", one) == 0 && twpsyn::isOpen(0), "once more"); parts[0].synthType = 2; synth.setInstrumentType(0, Synth::typeIdOf(0, 2)); synth.leavePlugin(0); check(!twpsyn::isOpen(0) && twpsyn::sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && !card.files.count("Workspace/synthplugins.bin") && synth.getInstrumentTypeIdx(0) == 2, "VAP instead: the memory is back, the file is gone");
    SynthPartSettings s = plain.synthPart[0]; s.synthType = 57; synth.validateSynthPartSettings(0, s); check(s.synthType == 3, "a number that is no synth: the default, as before");
    printf("\nsynth with plugins: %d failed\n", failed); return failed != 0;
}
