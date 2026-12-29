// Twisted (CE-009): PsynEngine.cpp with a real plugin on the emulated Cortex-M7: memory rules, refusals, and the same sound
// as the plugin gives when it is called directly. run_engine_check.sh
#include "PsynEngine.h"
#include "PolySynth/sdk/InstrumentTypeRegistry.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include "engine_stub.h"
#include <cstdio>
#include <cmath>
#include <array>
using namespace twpsyn;
static constexpr int NOTE = 60;
extern "C" const uint8_t psyn_file[], psyn_file_end[];
alignas(32) int16_t externalRamSampleMemory[SAMPLE_MEMORY_SIZE / 2];
int16_t* externalRamEffectsBuff = externalRamSampleMemory + EDIT_BUFF_OFFSET / 2;
alignas(32) uint8_t externalRamScratchBuff[SHARED_SCRATCH_MEMORY_SIZE];
Files newFileManager; Project mtProject; int holds; static mtEffect e0; mtEffect* sampleEditorEffect[2] = { &e0, nullptr };
static FileSystem card; static int openFiles, failAt = -1; static uint32_t cut;
FileSystem* Files::getFileSystem() { return &card; }
static uint32_t bytes() { return (uint32_t)(psyn_file_end - psyn_file) - cut; }
std::pair<bool, FileSystem::FileHandle> FileSystem::openFile(const char* p, FileOpenMode) { if (*p != 'x') return { false, {} }; openFiles++; return { true, { new uint32_t(0) } }; }
int32_t FileSystem::readFile(void* to, int32_t n, FileHandle h) { if (failAt >= 0 && failAt-- == 0) return -1; n = std::min<int32_t>(n, bytes() - *h.at); memcpy(to, psyn_file + *h.at, n); *h.at += n; return n; }
size_t FileSystem::getFileSize(FileHandle) { return bytes(); }
void FileSystem::closeFile(FileHandle h) { openFiles--; delete h.at; }
namespace polysynth { void InstrumentTypeRegistry::addInstrumentType(int id, std::unique_ptr<InstrumentType> t) { instrumentTypes[id] = std::move(t); }
std::shared_ptr<const InstrumentType> InstrumentTypeRegistry::getInstrumentType(int id) const { return instrumentTypes.at(id); } }
static int failed; static void check(bool ok, const char* what) { failed += !ok; printf("%s  %s\n", ok ? "ok  " : "FAIL", what); }
static uint32_t sampleSum(uint32_t end) { uint32_t s = 0; for (uint32_t i = 0; i < end / 2; i++) s = s * 31 + (uint16_t)externalRamSampleMemory[i]; return s; }
static void samples(uint32_t end) { for (uint32_t i = 0; i < SAMPLE_MEMORY_SIZE / 2; i++) externalRamSampleMemory[i] = i * 40503u >> 3; mtProject.instrument[1] = { 1, { end / 4 } }; mtProject.sampleMemory[1] = { { externalRamSampleMemory, externalRamSampleMemory + end / 4 }, 0, false }; mtProject.used_memory = end; }
using polysynth::Patch;
struct TestPatch final : Patch // values only
{
    std::vector<optional_paramvalue_t> v = std::vector<optional_paramvalue_t>(512); Metadata m; Sequencer q;
    optional_paramvalue_t getParamValue(int i) const override { return v[i]; }
    tiny_optional<float> getParamValueEditMapped(int) const override { return {}; }
    void setParamValueEditMapped(int, tiny_optional<float>, ParamChangeSource) override {}
    optional_paramvalue_t getParamFinalValue(int i) const override { return v[i]; }
    void setParamValue(int i, optional_paramvalue_t x, ParamChangeSource) override { v[i] = x; }
    void subscribeParamUpdates(std::weak_ptr<ParamChangeListener>) override {}
    void unsubscribeParamUpdates(const ParamChangeListener&) override {}
    void startBatchUpdate() override {} void finishBatchUpdate() override {}
    optional_paramvalue_t getMacroValue(int) const override { return {}; }
    void setMacroValue(int, optional_paramvalue_t, tiny_optional<int>) override {}
    void setMacroModifier(int, int, tiny_optional<int>) override {} void setMacroModifierAmount(int, int, float) override {}
    tiny_optional<float> getMacroModifierAmount(int, int) override { return {}; }
    void clearMacroModifiers() override {} void changeMacroModifierAmount(int, int, paramvalue_t) override {}
    void setMacroBipolar(int, bool) override {} void setMacroDisplayName(int, std::string) override {}
    const polysynth::Sample* getSample(int) const override { return nullptr; }
    polysynth::LoadStatus loadSample(int, const std::string&) override { return {}; }
    const Metadata& getMetadata() const override { return m; } const Sequencer& getSequencer() const override { return q; }
    void setSequence(const Sequencer::Sequence&, int) override {} void setSequencerConfig(const Sequencer::Config&) override {}
};
// the plugin called directly, with nothing of PsynEngine.cpp in between
static Arena bare; static TestPatch* barePatch;
static const PsynHostApi bareHost = [] { PsynHostApi h{}; h.api_version = 1; h.sample_rate = 44100; h.block_size = 128;
    h.slot_alloc = [](size_t n, size_t) { return bare.alloc(n); }; h.slot_free = [](void* p) { bare.free(p); };
    h.patch_get_param_value = h.patch_get_param_final_value = [](const void* p, int i, float* o) { if (!p || !barePatch->v[i].has_value()) return false; *o = *barePatch->v[i]; return true; };
    h.patch_set_param_value = [](void*, int, bool, float, int) {}; h.patch_get_sample = [](const void*, int, PsynSampleData*) { return false; };
    h.meta_set_info = [](void*, int, bool, bool, int) {}; h.meta_set_param_count = [](void*, int) {}; h.meta_set_param = [](void*, int, const PsynParamDesc*) {};
    h.meta_add_sample_slot = [](void*, const PsynSampleSlotDesc*) {}; h.meta_add_flat_section = [](void*, const char*, const char*, const PsynLayoutElement*, int) {};
    h.meta_add_33_section = [](void*, const char*, const char*, const PsynLayoutElement*, int) { return 0; }; h.meta_add_33_subsection = [](void*, int, const char*, const PsynLayoutElement*, int) {};
    h.meta_set_default_macro = [](void*, int, const PsynMacroDesc*) {}; return h; }();
int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    polysynth::InstrumentTypeRegistry registry; registerTypes(registry); mtProject.max_memory = SAMPLE_MEMORY_SIZE;
    check(sampleMemoryLimit() == SAMPLE_MEMORY_SIZE, "no plugin: all of the sample memory");
    Info i; check(measure("x", i) == Result::kOk && i.bytes > 50000 && sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && openFiles == 0, "measured without taking sample memory");
    printf("      %s, %s: %lu bytes with %d voices\n", i.name, i.title, (unsigned long)i.bytes, i.voices);
    samples(SAMPLE_MEMORY_SIZE); uint32_t sum = sampleSum(SAMPLE_MEMORY_SIZE);
    check(openPlugin(0, "x") == Result::kNoMemory && sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && sampleSum(SAMPLE_MEMORY_SIZE) == sum && !isOpen(0) && e0.resets == 0, "samples fill the memory: refused, every sample as it was");
    const uint32_t tight = SAMPLE_MEMORY_SIZE - i.bytes + 1024; samples(tight); sum = sampleSum(tight);
    check(openPlugin(0, "x") == Result::kNoMemory && sampleSum(tight) == sum && mtProject.max_memory == SAMPLE_MEMORY_SIZE, "1 KB too little: refused");
    const uint32_t end = (SAMPLE_MEMORY_SIZE - i.bytes - 1024) & ~3u; samples(end); sum = sampleSum(end);
    bool ok = true;
    for (int k = 0; k < 24; k++) { failAt = k; const Result r = openPlugin(0, "x"); if (r == Result::kOk) { closePlugin(0); } else ok &= r == Result::kReadError; ok &= sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && openFiles == 0; }
    failAt = -1; cut = 100; ok &= openPlugin(0, "x") == Result::kDamaged; cut = 0; ok &= openPlugin(0, "none") == Result::kReadError;
    check(ok && sampleSum(end) == sum, "a failing card, a cut file, no file: nothing taken, samples as they were");
    check(openPlugin(0, "x") == Result::kOk && isOpen(0) && mtProject.max_memory < SAMPLE_MEMORY_SIZE && mtProject.max_memory >= end && sampleSum(end) == sum, "just enough: loaded, samples as they were");
    check((uint8_t*)(externalRamEffectsBuff + 2 * EDIT_BUFF_SIZE) == (uint8_t*)externalRamSampleMemory + mtProject.max_memory && e0.resets > 0, "the Sample Editor's work area ends below the plugin");
    check(openPlugin(0, "x") == Result::kRefused && openPlugin(1, "x") == Result::kNoMemory && openPlugin(3, "x") == Result::kRefused, "the same part again, a part without room, a part that is not there: refused");
    auto type = registry.getInstrumentType(kFirstTypeId);
    polysynth::InstrumentVoice::InstrumentVoiceContext ctx{ 170.0f };
    std::array<float, 128> l, r; static std::array<float, 128> s1, s2; polysynth::AudioBufferRef sends[2] = { polysynth::AudioBufferRef(s1), polysynth::AudioBufferRef(s2) };
    auto patch = std::make_shared<TestPatch>(); float loudest = 0;
    type->createMetadata(*patch, patch->m);
    const int params = (int)patch->m.params.size();
    for (int k = 0; k < params; k++) patch->v[k] = patch->m.params[k].defaultValue;
    printf("      %d parameters on %d pages; the first is %s = %s\n", params, (int)patch->m.layoutFlat.sections.size(), patch->m.params[0].displayName.c_str(), patch->m.params[0].valueFormatter(*patch, *patch->v[0]).c_str());
    check(params > 10 && !patch->m.layoutFlat.sections.empty(), "parameters and pages are there");
    auto play = [&](polysynth::InstrumentVoice& v) { uint32_t h = 2166136261u; float loud = 0;
        v.setPatch(patch); for (int k = 0; k < params; k++) v.onParamChange(k, patch->v[k]);
        polysynth::MidiEvent on{}; on.type = polysynth::MidiEvent::Type::kNoteOn; on.data.note.note = NOTE; on.data.note.velocity = 110; v.onMidiEvent(ctx, on);
        for (int b = 0; b < 60; b++) { l.fill(0); r.fill(0); v.renderVoiceAudio(ctx, std::nullopt, { polysynth::AudioBufferRef(l), polysynth::AudioBufferRef(r) }, sends); for (float x : l) { uint32_t u; memcpy(&u, &x, 4); h = (h ^ u) * 16777619u; loud = std::max(loud, std::fabs(x)); } }
        loudest = std::max(loudest, loud); return h; };
    uint32_t first = 0;
    // plugins draw random start phases in the order their voices are made: always all of them, freshly loaded
    auto all = [&](int part) { std::vector<std::unique_ptr<polysynth::InstrumentVoice>> v; auto t = registry.getInstrumentType(kFirstTypeId + part); for (int k = 0; k < info(part).voices; k++) v.push_back(t->createVoice(k)); return v; };
    {
        auto voices = all(0);
        first = play(*voices[0]);
        bool every = true; for (auto& v : voices) { v->setPatch(patch); polysynth::MidiEvent on{}; on.type = polysynth::MidiEvent::Type::kNoteOn; on.data.note.note = NOTE; on.data.note.velocity = 100; v->onMidiEvent(ctx, on); every &= v->getLastNote().has_value(); }
        check(every, "no voice is missing");
        check(sampleSum(end) == sum && holds == 0, "all voices made and one played: samples as they were");
    }
    const uint32_t whereFrom = mtProject.max_memory; uint8_t* where = (uint8_t*)externalRamSampleMemory + whereFrom; // plugins draw random numbers from their address
    closePlugin(0);
    check(!isOpen(0) && sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && mtProject.max_memory == SAMPLE_MEMORY_SIZE && externalRamEffectsBuff == externalRamSampleMemory + EDIT_BUFF_OFFSET / 2, "closed: every byte is back");
    {
        static const uint8_t* at; at = psyn_file; bare.init(where, SAMPLE_MEMORY_SIZE - whereFrom); barePatch = patch.get();
        const Source src{ [](void*, void* to, uint32_t n) -> int32_t { memcpy(to, at, n); at += n; return n; }, nullptr, bytes() };
        PsynHeader hd; Plugin p; uint32_t h = 2166136261u;
        if (readHeader(src, hd) == Result::kOk && load(src, hd, bare, bareHost, p) == Result::kOk)
        {
            static char some; p.api->create_metadata(nullptr, &some); void* v = nullptr; for (int k = 0; k < hd.max_voices; k++) { void* n = p.api->create_voice(k); if (!k) v = n; } p.api->voice_set_patch(v, patch.get());
            for (int k = 0; k < params; k++) p.api->voice_on_param_change(v, k, patch->v[k].has_value(), patch->v[k].value_or(0.f));
            const PsynVoiceContext c{ 170.0f, 2.0f }; const PsynMidiEvent on{ PSYN_MIDI_NOTE_ON, 0, NOTE, 110, 0, 0 }; p.api->voice_on_midi_event(v, &c, &on);
            static float a[128], b[128]; float* aux[2] = { a, b };
            for (int k = 0; k < 60; k++) { l.fill(0); r.fill(0); p.api->voice_render_audio(v, &c, l.data(), r.data(), aux, 2); for (float x : l) { uint32_t u; memcpy(&u, &x, 4); h = (h ^ u) * 16777619u; } }
        }
        printf("      loudest %.3f\n", loudest);
        check(h == first && loudest > 0.001f, "it sounds, and exactly as the plugin called directly, bit for bit");
    }
    samples(1000000); const bool three = openPlugin(0, "x") == Result::kOk && openPlugin(1, "x") == Result::kOk && openPlugin(2, "x") == Result::kOk;
    { auto v = all(2); loudest = 0; play(*v[0]); check(three && loudest > 0.001f, "three parts at once: the third sounds"); }
    { closePlugin(1); auto v = all(0); loudest = 0; play(*v[0]); check(loudest > 0.001f, "one closed: the others play on"); auto quiet = registry.getInstrumentType(kFirstTypeId + 1)->createVoice(0); quiet->onParamChange(3, 1.f); check(!quiet->isActive(), "a part without its plugin is silent"); }
    closePlugin(0); closePlugin(2); check(sampleMemoryLimit() == SAMPLE_MEMORY_SIZE, "all closed: every byte is back");
    printf("plugin engine: %d failed\n", failed); return failed != 0;
}
