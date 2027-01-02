// Twisted (CE-009): PsynEngine.cpp with a real plugin on the emulated Cortex-M7: memory rules, refusals, and the same sound
// as the plugin gives when it is called directly. run_engine_check.sh
#include "PsynEngine.h"
#include "PolySynth/sdk/InstrumentTypeRegistry.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include "engine_stub.h"
#include "PluginFence.h"
#include "PluginGuard.h"
#include "PluginCheck.h"
#include <cstdio>
#include <cmath>
#include <array>
#include <functional>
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
#include "test_patch.h"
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
// ---- the 1 ms timer as on the Tracker, and an "audio interrupt" below it (PendSV)
namespace twpsyn { void guardTick(uint32_t*); }
extern "C" void tw_timer_start(void);
static volatile uint32_t ticks; 
extern "C" __attribute__((used)) void twSysTickBody(uint32_t* frame) { ticks = ticks + 1; twpsyn::guardTick(frame); }
extern "C" __attribute__((naked)) void tickHandler() { __asm volatile("tst lr, #4\nite eq\nmrseq r0, msp\nmrsne r0, psp\nb twSysTickBody\n"); }
static bool dogWorks = true, dogOn = false, scratchFree = true; extern "C" bool twWatchdog(bool on) { dogOn = on && dogWorks; return dogWorks; }
namespace twpsyn { bool scratchIsFree() { return scratchFree; } }
static volatile uint32_t faults; extern "C" __attribute__((used)) uint32_t faultBody(uint32_t* frame) { const uint32_t cause = *(volatile uint32_t*)0xE000ED28; faults = faults + 1; if (!twpsyn::guardFault(frame, cause)) { printf("FAIL  a fault that is not the plugin's: pc %08lx lr %08lx cause %lx\n", (unsigned long)frame[6], (unsigned long)frame[5], (unsigned long)cause); exit(1); } *(volatile uint32_t*)0xE000ED28 = cause; *(volatile uint32_t*)0xE000ED2C = *(volatile uint32_t*)0xE000ED2C; return 1; }
extern "C" __attribute__((naked)) void faultHandler() { __asm volatile("tst lr, #4\nite eq\nmrseq r0, msp\nmrsne r0, psp\npush {r0, lr}\nbl faultBody\ncmp r0, #0\npop {r0, lr}\nit ne\nbxne lr\nb .\n"); }
static std::function<void()> audioWork; extern "C" void audioHandler() { audioWork(); }
extern void (*const vectors[16])(void) asm("vectors");
alignas(128) static void (*table[16])();
// ---- the MPU, with the same region numbers as board.c
static volatile uint32_t& mpu(uint32_t a) { return *(volatile uint32_t*)a; }
static uint32_t mpuState() { uint32_t h = mpu(0xE000ED08) * 31u + mpu(0xE000ED94); for (uint32_t i = 0; i < 16; i++) { mpu(0xE000ED98) = i; h = h * 31u + mpu(0xE000EDA0); if (mpu(0xE000EDA0) & 1u) h = h * 31u + mpu(0xE000ED9C); } return h; }
static void startMpu()
{
    const auto region = [](uint32_t n, uint32_t base, int power, uint32_t type) { mpu(0xE000ED98) = n; mpu(0xE000ED9C) = base; mpu(0xE000EDA0) = 3u << 24 | type << 16 | (uint32_t)(power - 1) << 1 | 1u; };
    region(2, 0x60000000u, 29, 16); region(5, 0x00000000u, 22, 3); region(6, 0x20000000u, 22, 3); region(7, 0x20200000u, 18, 3); region(8, 0x60000000u, 24, 3); region(10, 0x40000000u, 20, 16); mpu(0xE000ED94) = 5u; __asm volatile("dsb\nisb");
}
static void startTimers()
{
    for (int i = 0; i < 16; i++) table[i] = vectors[i];
    table[3] = table[4] = table[5] = table[6] = faultHandler; table[14] = audioHandler; table[15] = tickHandler;
    *(volatile uint32_t*)0xE000ED08 = (uint32_t)table; *(volatile uint32_t*)0xE000ED20 = 0x00F00000; // PendSV lowest, SysTick highest
    *(volatile uint32_t*)0xE000E014 = 25000 - 1; *(volatile uint32_t*)0xE000E018 = 0; *(volatile uint32_t*)0xE000E010 = 7;
    tw_timer_start();
}
// calls f with known values in every register that a function must keep, and stores what is there afterwards
extern "C" __attribute__((naked)) void withKnown(void (*)(void*), void*, uint32_t*, float*)
{
    __asm volatile("push {r4-r11, lr}\nsub sp, #4\nvpush {d8-d15}\npush {r2, r3}\n"
                   "mov r4, #44\nmov r5, #55\nmov r6, #66\nmov r7, #77\nmov r8, #88\nmov r9, #99\nmov r10, #110\nmov r11, #121\n"
                   "vldmia r3, {s16-s31}\nmov r3, r0\nmov r0, r1\nblx r3\npop {r2, r3}\n"
                   "stmia r2, {r4-r11}\nvstmia r3, {s16-s31}\nvpop {d8-d15}\nadd sp, #4\npop {r4-r11, pc}\n");
}
// a guard as PsynEngine.cpp makes it: the plugin's room begins with its two stacks
static void fencedIn(twpsyn::Guard& g, const uint8_t* room, const FenceRegions& regions, bool irq) { g.fence = &regions; g.gate = (uint32_t)room + (irq ? kAudioStack : kStacks); g.top = g.gate - kGateBytes; }
static bool keeps(bool interrupt, std::function<void()> f)
{
    bool ok = false;
    auto body = [&]
    {
        uint32_t regs[8]; float fp[16], was[16];
        for (int i = 0; i < 16; i++) fp[i] = was[i] = 1.5f + i;
        withKnown([](void* g) { (*static_cast<std::function<void()>*>(g))(); }, &f, regs, fp);
        ok = !memcmp(fp, was, sizeof(fp));
        for (int i = 0; i < 8; i++) ok &= regs[i] == (uint32_t)(44 + 11 * i);
    };
    if (!interrupt) { body(); return ok; }
    audioWork = body;
    *(volatile uint32_t*)0xE000ED04 = 1u << 28; __asm volatile("dsb\nisb");
    return ok;
}
int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    startTimers(); startMpu(); const uint32_t mpuWas = mpuState();
    polysynth::InstrumentTypeRegistry registry; registerTypes(registry); mtProject.max_memory = SAMPLE_MEMORY_SIZE; check(fenceReady() && mpuState() == mpuWas, "the memory protection is ready, and changes nothing until a plugin runs");
    check(sampleMemoryLimit() == SAMPLE_MEMORY_SIZE, "no plugin: all of the sample memory");
    { // every way in is shut without a working watchdog, with the work memory in use, or without fence and stack (second review)
      Info n{}; dogWorks = false; const Result a = measure("x", n), b = openPlugin(0, "x"); dogWorks = true; scratchFree = false; const Result c = measure("x", n), e = openPlugin(0, "x"); scratchFree = true;
      check(a == Result::kRefused && b == a && c == a && e == a && !isOpen(0) && !dogOn && sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && openFiles == 0, "no watchdog, or a preview in the work memory: no plugin is even read");
      static int ran; ran = 0; twpsyn::Guard g; g.left = 20; bool any = twpsyn::guardedCall(g, [](void*) { ran++; }, nullptr); static FenceRegions some; g.fence = &some; any |= twpsyn::guardedCall(g, [](void*) { ran++; }, nullptr); g.fence = nullptr; g.top = 0x20001000u; any |= twpsyn::guardedCall(g, [](void*) { ran++; }, nullptr); check(!any && ran == 0, "a call without fence, or without a stack of its own, is not made"); }
    Info i; check(measure("x", i) == Result::kOk && i.bytes > 50000 && sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && openFiles == 0, "measured without taking sample memory");
    printf("      %s, %s: %lu bytes with %d voices\n", i.name, i.title, (unsigned long)i.bytes, i.voices);
    samples(SAMPLE_MEMORY_SIZE); uint32_t sum = sampleSum(SAMPLE_MEMORY_SIZE);
    check(openPlugin(0, "x") == Result::kNoMemory && sampleMemoryLimit() == SAMPLE_MEMORY_SIZE && sampleSum(SAMPLE_MEMORY_SIZE) == sum && !isOpen(0) && e0.resets == 0, "samples fill the memory: refused, every sample as it was");
    const uint32_t odd = (SAMPLE_MEMORY_SIZE + (uint32_t)externalRamSampleMemory) % 16384u, needs = ((i.bytes + 16383u) & ~16383u) + odd, tight = SAMPLE_MEMORY_SIZE - needs + 1024; samples(tight); sum = sampleSum(tight);
    check(openPlugin(0, "x") == Result::kNoMemory && sampleSum(tight) == sum && mtProject.max_memory == SAMPLE_MEMORY_SIZE, "1 KB too little: refused");
    const uint32_t end = SAMPLE_MEMORY_SIZE - needs; samples(end); sum = sampleSum(end);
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
    // --- freezes. Random settings over the whole range hang some of Polyend's plugins for good
    uint32_t rng = 1; auto uni = [&] { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; };
    closePlugin(0); openPlugin(0, "x");
    int hung = 0, played = 0, clean = 0; bool regs = true, silent = true, others = true, once = true; uint32_t worst[2] = {};
    { auto third = all(2); const uint32_t otherSound = play(*third[0]); (void)otherSound;
      for (int c = 0; c < 60; c++)
      {
        const bool interrupt = c & 1;
        auto v = all(0); for (auto& x : v) x->setPatch(patch);
        const auto set = [&] { for (int k = 0; k < params; k++) { const auto& q = patch->m.params[k]; float y = q.minValue + ((float)q.maxValue - q.minValue) * uni(); for (auto& x : v) x->onParamChange(k, y); } };
        regs &= keeps(interrupt, set);
        for (int b = 0; b < 40 && stopped(0) == Stop::kNo; b++)
            for (auto& x : v)
            {
                polysynth::MidiEvent on{}; on.type = polysynth::MidiEvent::Type::kNoteOn; on.data.note.note = 40 + b; on.data.note.velocity = 110;
                const uint32_t t0 = ticks;
                regs &= keeps(interrupt, [&] { if (b % 10 == 0) x->onMidiEvent(ctx, on); l.fill(1); r.fill(1); s1.fill(1); s2.fill(1); x->renderVoiceAudio(ctx, std::nullopt, { polysynth::AudioBufferRef(l), polysynth::AudioBufferRef(r) }, sends); });
                worst[interrupt] = std::max(worst[interrupt], ticks - t0); played++;
                if (stopped(0) == Stop::kHung) { float sum = 0; for (int i = 0; i < 128; i++) sum += std::fabs(l[i]) + std::fabs(r[i]) + std::fabs(s1[i]) + std::fabs(s2[i]); clean += sum == 0; }
                if (stopped(0) != Stop::kNo) break;
            }
        if (stopped(0) != Stop::kNo)
        {
            hung += stopped(0) == Stop::kHung;
            const uint32_t t0 = ticks; for (int q = 0; q < 200; q++) for (auto& x : v) { x->renderVoiceAudio(ctx, std::nullopt, { polysynth::AudioBufferRef(l), polysynth::AudioBufferRef(r) }, sends); silent &= l[5] == 0 && !x->isActive() && !x->handlesAnyNote(); }
            once &= ticks - t0 < 60; { int who = -1; once &= takeStopped(who) == stopped(0) && who == 0 && takeStopped(who) == Stop::kNo; } /* told once */ loudest = 0; play(*third[0]); others &= loudest > 0.001f && stopped(2) == Stop::kNo;
            v.clear(); closePlugin(0); once &= openPlugin(0, "x") == Result::kOk && stopped(0) == Stop::kNo;
        }
      } }
    printf("      %d of 60 random settings hung it, %d blocks, longest call %lu ms in the interrupt, %lu ms in the main loop\n", hung, played, (unsigned long)worst[1], (unsigned long)worst[0]);
    check(worst[1] <= 2, "in the audio interrupt a hang costs at most 2 ms, less than one audio block");
    check(regs, "every call, cut or not, main loop or interrupt: registers and stack as they must be");
    check(clean == hung && silent, "cut in the middle of a block: that block and all later ones are silence");
    check(once, "cut once, never entered again; closed and loaded afresh it plays");
    check(others, "the other part's plugin plays on");
    // on purpose, for the test on the Tracker (words "hang" and "crash")
    { bool early = true, right = true, back = true, rest = true; uint32_t longest = 0;
      for (int crash = 0; crash < 2; crash++)
      {
        closePlugin(0); openPlugin(0, "x"); auto third = all(2); auto v = all(0); static polysynth::InstrumentVoice* x; x = v[0].get(); x->setPatch(patch); for (int k = 0; k < params; k++) x->onParamChange(k, patch->v[k]);
        early &= !breakOnPurpose(crash); const auto block = [&] { l.fill(1); r.fill(1); s1.fill(1); s2.fill(1); x->renderVoiceAudio(ctx, std::nullopt, { polysynth::AudioBufferRef(l), polysynth::AudioBufferRef(r) }, sends); }; polysynth::MidiEvent on{}; on.type = polysynth::MidiEvent::Type::kNoteOn; on.data.note.note = 50; on.data.note.velocity = 110; x->onMidiEvent(ctx, on);
        for (int k = 0; k < 1500 && stopped(0) == Stop::kNo; k++) { if (k % 20 == 0) x->onMidiEvent(ctx, on); keeps(true, block); audioBlock(1000, 2089796); } x->onMidiEvent(ctx, on);
        const Stop st0 = stopped(0); const bool br = breakOnPurpose(crash); right &= st0 == Stop::kNo && br; const uint32_t t0 = ticks; const bool whole = keeps(true, block); longest = std::max(longest, ticks - t0); float sum = 0; for (int i = 0; i < 128; i++) sum += std::fabs(l[i]) + std::fabs(r[i]); right &= whole && stopped(0) == Stop::kHung && sum == 0;
        loudest = 0; play(*third[0]); rest &= loudest > 0.001f && stopped(2) == Stop::kNo; v.clear(); closePlugin(0); openPlugin(0, "x"); auto w = all(0); loudest = 0; play(*w[0]); back &= loudest > 0.001f && stopped(0) == Stop::kNo;
      }
      check(early, "on purpose: not before it has played"); check(right && longest <= 2, "on purpose, hang and crash: silent within 2 ms, registers whole"); check(rest, "the other part plays on"); check(back, "and loaded again it plays"); }
    // both at once: the main loop hangs in a plugin, the audio interrupt comes and hangs too
    { static volatile bool in, out; in = out = true; const uint32_t t0 = ticks; static uint32_t innerTook;
      const auto hang = [](void*) { for (volatile uint32_t i = 0;; i = i + 1) {} };
      audioWork = [&] { const uint32_t t1 = ticks; twpsyn::Guard g; g.ownCode = true; g.bytes = 0xF0000000u; g.left = kAudioLimitMs; in = twpsyn::guardedCall(g, hang, nullptr); innerTook = ticks - t1; };
      const bool kept = keeps(false, [&] { twpsyn::Guard g; g.ownCode = true; g.bytes = 0xF0000000u; g.left = kLoopLimitMs; out = twpsyn::guardedCall(g, [](void*) { *(volatile uint32_t*)0xE000ED04 = 1u << 28; __asm volatile("dsb\nisb"); for (volatile uint32_t i = 0;; i = i + 1) {} }, nullptr); });
      check(kept && !in && !out && innerTook <= 2 && ticks - t0 <= 24, "main loop and audio interrupt hang at the same time: each is cut at its own limit, registers and stack kept"); }
    // a crash inside the plugin: it is cut off just the same, in the main loop and in the interrupt, as HardFault or as a fault of its own
    { bool good = true; int kinds = 0; const auto modeNow = [] { uint32_t m; __asm volatile("vmrs %0, fpscr" : "=r"(m)); return m & 0x07C00000u; }; const uint32_t mode = modeNow();
      void (*const crash[])(void*) = {
        [](void*) { __asm volatile("vmrs r3, fpscr\norr r3, r3, #0x00C00000\nvmsr fpscr, r3\nudf #0" ::: "r3"); },                 // no such instruction, with another rounding
        [](void*) { *(volatile uint32_t*)0xF0000000u = 1; __asm volatile("dsb"); },                                                 // no such memory
        [](void*) { reinterpret_cast<void (*)()>(0xE0000001u)(); __asm volatile("nop"); },                                          // jumps to where nothing may run
        [](void*) { reinterpret_cast<void (*)()>(0x00000100u)(); __asm volatile("nop"); } };                                        // or without the Thumb bit
      for (int own = 0; own < 2; own++) { *(volatile uint32_t*)0xE000ED24 = own ? 0x00070000u : 0; for (auto f : crash) for (int irq = 0; irq < 2; irq++) { static volatile bool back; back = true; const uint32_t was = faults; good &= keeps(irq, [&] { twpsyn::Guard g; g.ownCode = true; g.from = 0; g.bytes = 0xD0000000u; g.left = 20; back = twpsyn::guardedCall(g, f, nullptr); }); good &= !back && faults == was + 1 && modeNow() == mode; kinds++; if (!good) { printf("      own %d irq %d back %d faults %lu mode %lx\n", own, irq, back, (unsigned long)(faults - was), (unsigned long)modeNow()); break; } } }
      uint32_t frame[8] = { 1, 2, 3, 4, 5, 0x1001, 0x9000, 0x01000000 }; const uint32_t kept = frame[6]; bool ours = false; twpsyn::Guard g; g.ownCode = true; g.from = 0x1000; g.bytes = 0x100; g.left = 20;
      static uint32_t* fr; fr = frame; static bool any; any = false; twpsyn::guardedCall(g, [](void*) { any |= twpsyn::guardFault(fr, 1u << 9); any |= twpsyn::guardFault(fr, 1u << 16); fr[6] = 0x1010; any |= twpsyn::guardFault(fr, 1u << 12); any |= twpsyn::guardFault(fr, 0); fr[6] = 0x9000; }, nullptr); ours = !any && frame[6] == kept && !twpsyn::guardFault(frame, 1u << 9);
      check(good && kinds == 16, "a crash inside the plugin (4 kinds, main loop and interrupt): cut off, registers, stack and rounding kept"); check(ours, "a crash in our own code, also when a plugin called it, or without saved registers: still a crash"); }
    // ---- the fence: what a plugin can write, and what it can't
    { static uint8_t* const room = (uint8_t*)((uint32_t)(externalRamSampleMemory + 100000) & ~16383u); static FenceRegions regions; check(fenceFor(regions, (uint32_t)room, 180224) && !fenceFor(regions, (uint32_t)room + 1024, 180224) && !fenceFor(regions, (uint32_t)room, 1000000) && fenceFor(regions, (uint32_t)room, 180224), "a room on the borders: yes; off them, or too long: no");
      static volatile uint32_t* target; static uint32_t variable; static const uint32_t constant = 5; static volatile bool done; bool stopped_ = true, kept = true, allowed = true; int kinds = 0;
      uint32_t* const outside[] = { &variable, (uint32_t*)(room - 4), (uint32_t*)(room + 180224), (uint32_t*)externalRamSampleMemory, (uint32_t*)const_cast<uint32_t*>(&constant), (uint32_t*)0x40000008u, (uint32_t*)0x20000100u, (uint32_t*)0x60FEFFFCu };
      const auto fenced = [&](bool irq, void (*f)(void*)) { static volatile bool back; const bool regsKept = keeps(irq, [&] { Guard g; g.from = (uint32_t)room; g.bytes = 0; g.left = 20; fencedIn(g, room, regions, irq); back = guardedCall(g, f, nullptr); }); kept &= regsKept && mpuState() == mpuWas; return (bool)back; };
      for (int own = 0; own < 2; own++) { mpu(0xE000ED24) = own ? 0x00070000u : 0; for (uint32_t* t : outside) for (int irq = 0; irq < 2; irq++) { target = t; const uint32_t was = *target, f0 = faults; stopped_ &= !fenced(irq, [](void*) { *target = ~*target; }); const bool right = faults == f0 + 1 && (t == (uint32_t*)0x40000008u || *target == was); if (!right) printf("      %p irq %d own %d: %lu faults, %lx then %lx\n", (void*)t, irq, own, (unsigned long)(faults - f0), (unsigned long)was, (unsigned long)*target); stopped_ &= right; kinds++; } }
      for (uint32_t* t : { (uint32_t*)room, (uint32_t*)(room + 180220), (uint32_t*)(room + 131072) }) for (int irq = 0; irq < 2; irq++) { target = t; allowed &= fenced(irq, [](void*) { volatile uint32_t mine[40]; for (int k = 0; k < 40; k++) mine[k] = *target; *target = mine[7] + 1; *target = *target - 1; }); }
      check(stopped_ && kinds == 32, "a write outside (our variables, samples, code, devices, one word beside the room): stopped at the write, nothing changed"); check(allowed, "its own room and its own stack: written as ever"); check(kept, "after each of them registers, stack, memory protection and interrupts are as before");
      // interrupts while the fence is closed: the 1 ms timer and an audio interrupt that writes, has a plugin of its own, and comes back
      static uint32_t written; static int inner; static volatile uint32_t until; written = 0; inner = 0; audioWork = [] { written++; Guard g; g.left = 20; fencedIn(g, room, regions, true); inner += guardedCall(g, [](void*) { *(volatile uint32_t*)(room + 64) = 1; }, nullptr); written++; };
      const uint32_t f0 = faults; const bool whole = keeps(false, [&] { Guard g; g.left = 1000; fencedIn(g, room, regions, false); done = guardedCall(g, [](void*) { volatile uint32_t* mine = (volatile uint32_t*)room; for (int k = 0; k < 200; k++) { *(volatile uint32_t*)0xE000ED04 = 1u << 28; __asm volatile("dsb\nisb"); for (int q = 0; q < 2000; q++) *mine = *mine + 1; } until = 0; }, nullptr); }); // the last write is caught: the fence is still closed
      if (!whole || done || written != 400 || inner != 200 || faults != f0 + 1) printf("      %d %d %lu %d %lu\n", whole, done, (unsigned long)written, inner, (unsigned long)(faults - f0));
      check(whole && !done && written == 400 && inner == 200 && faults == f0 + 1 && mpuState() == mpuWas, "400 interrupts meanwhile work as ever, and the fence is closed again after each");
      // ---- its stacks
      { bool good = true; static uint32_t low, mine; uint32_t* const below = (uint32_t*)(room - 2048); const auto guardBand = [&] { uint32_t h = 0; for (int k = 0; k < 512; k++) h = h * 31u + below[k]; return h; }; const uint32_t was = guardBand();
        // it stands on its own stack, and ours can't be written: a variable of the function that called it
        for (int irq = 0; irq < 2; irq++) { good &= keeps(irq, [&] { uint32_t ourVariable = 7; Guard g; g.left = 20; fencedIn(g, room, regions, irq); const bool back = guardedCall(g, [](void* p) { uint32_t here; asm("mov %0, sp" : "=r"(here)); *(uint32_t*)room = here; *(volatile uint32_t*)p = 8; }, &ourVariable); good &= !back && ourVariable == 7; }); mine = *(uint32_t*)room; good &= mine >= (uint32_t)room + (irq ? 0u : kAudioStack) && mine < (uint32_t)room + (irq ? kAudioStack : kStacks); }
        check(good, "it runs on its own stack, another in the audio interrupt; a variable of the function that called it can't be changed");
        // it runs over: plainly, with floating-point registers in use, and with an interrupt at every step
        static void (*deep[3])(uint32_t) = { [](uint32_t n) { volatile uint32_t a[8]; a[n & 7] = n; if (n) deep[0](n + 1); a[0] = a[1]; }, [](uint32_t n) { volatile float a[6]; a[n & 3] = n * 1.5f; if (n) deep[1](n + 1); a[0] = a[1] * 2.f; }, [](uint32_t n) { volatile uint32_t a[2]; a[n & 1] = n; *(volatile uint32_t*)0xE000ED04 = 1u << 28; asm volatile("dsb\nisb"); if (n) deep[2](n + 1); a[0] = a[1]; } };
        static volatile uint32_t came; audioWork = [] { came = came + 1; volatile float x = came; x = x * 1.25f; }; good = true; int runs = 0; volatile uint32_t* const ticksWere = &ticks;
        for (int own = 0; own < 2; own++) { mpu(0xE000ED24) = own ? 0x00070000u : 0; for (int how = 0; how < 3; how++) for (int irq = 0; irq < (how == 2 ? 1 : 2); irq++) for (int n = 0; n < 12; n++) { static volatile bool back; static int which; which = how; static uint32_t pad; pad = (uint32_t)n * 8u; const uint32_t f0 = faults, c0 = came;
            const auto body = [&] { Guard g; g.from = (uint32_t)room; g.bytes = 180224; g.left = 50; fencedIn(g, room, regions, irq); g.top -= pad; back = guardedCall(g, [](void*) { deep[which](1); }, nullptr); };
            const auto keep = audioWork; const bool regs = keeps(irq, body); audioWork = keep; good &= regs && !back && faults == f0 + 1 && guardBand() == was && mpuState() == mpuWas && (how != 2 || came > c0 + 50); runs++; if (!good) { printf("      own %d how %d irq %d n %d: regs %d back %d faults %lu came %lu band %d\n", own, how, irq, n, regs, back, (unsigned long)(faults - f0), (unsigned long)(came - c0), guardBand() == was); own = how = 9; break; } } }
        (void)ticksWere; (void)low; check(good, "a stack that runs over: cut off at the border, nothing below it changed, interrupts at every step went on"); printf("      %d ways\n", runs);
      }
      { static int ok4; ok4 = 0; audioWork = [] { Guard g; g.left = 20; fencedIn(g, room, regions, true); ok4 += guardedCall(g, [](void*) { asm("mov %0, sp" : "=r"(*(uint32_t*)(room + 20008))); }, nullptr); };
        Guard g; g.left = 100; fencedIn(g, room, regions, false); static volatile uint32_t* const at = (volatile uint32_t*)(room + 20000); static int inner2; inner2 = 0;
        const bool back = guardedCall(g, [](void*) { asm("mov %0, sp" : "=r"(*(uint32_t*)(room + 20000))); onOurs<void>([] { uint32_t here; asm("mov %0, sp" : "=r"(here)); inner2 += here > (uint32_t)room + 180224 || here < (uint32_t)room; Guard h; h.left = 100; fencedIn(h, room, regions, false); inner2 += guardedCall(h, [](void*) { *(volatile uint32_t*)0xE000ED04 = 1u << 28; asm volatile("dsb\nisb"); asm("mov %0, sp" : "=r"(*(uint32_t*)(room + 20004))); }, nullptr); }); *(volatile uint32_t*)0xE000ED04 = 1u << 28; asm volatile("dsb\nisb"); *(uint32_t*)(room + 20012) = 5; }, nullptr);
        check(back && inner2 == 2 && ok4 == 2 && at[1] < at[0] && at[0] - at[1] < 2048 && at[2] < (uint32_t)room + kAudioStack && at[3] == 5 && mpuState() == mpuWas, "plugin, our function on our stack, plugin again on its own, further down; the audio interrupt meanwhile on the other"); }
      // ---- the processor's own registers, which no fence covers
      { const uint32_t at[] = { 0xE000E010, 0xE000E014, 0xE000ED08, 0xE000ED14, 0xE000ED1C, 0xE000ED20, 0xE000ED94, 0xE000E100, 0xE000E400, 0xE000E408 }, to[] = { 0, 99, 0x400, 0x210, 0x10000000, 0, 0, 2, 0x40, 0x80 }; static uint32_t where, what; bool good = true; audioWork = [] {};
        const auto all = [&] { uint32_t h = mpuState(); for (uint32_t a : at) h = h * 31u + (*(volatile uint32_t*)a & (a == 0xE000E010 ? 7u : ~0u)); uint32_t m; asm volatile("mrs %0, primask" : "=r"(m)); h = h * 31u + m; asm volatile("mrs %0, basepri" : "=r"(m)); h = h * 31u + m; asm volatile("mrs %0, control" : "=r"(m)); return h * 31u + (m & 3u); }; const uint32_t asItWas = all();
        int seen = 0; for (int k = 0; k < 10; k++) { where = at[k]; what = to[k]; static bool back; const bool kept2 = keeps(false, [&] { Guard g; g.left = 50; fencedIn(g, room, regions, false); back = guardedCall(g, [](void*) { *(volatile uint32_t*)where = what; asm volatile("dsb\nisb"); }, nullptr); good &= !back && g.changed; }); if (!kept2 || back || all() != asItWas) { printf("      %08lx: kept %d back %d state %d\n", (unsigned long)where, kept2, back, all() == asItWas); good = false; } seen++; }
        static void (*const special[])(void*) = { [](void*) { asm volatile("cpsid i"); }, [](void*) { asm volatile("msr basepri, %0" ::"r"(0x40)); }, [](void*) { asm volatile("cpsid f"); }, [](void*) { mpu(0xE000ED98) = 6; mpu(0xE000EDA0) = 0x0300002Bu; }, [](void*) { mpu(0xE000ED98) = 2; mpu(0xE000ED9C) = 0x60000000u; mpu(0xE000EDA0) = 0x0300002Bu; } };
        for (auto f : special) { static bool back; const bool kept2 = keeps(false, [&] { Guard g; g.left = 50; fencedIn(g, room, regions, false); back = guardedCall(g, f, nullptr); }); const bool right = kept2 && !back && all() == asItWas; if (!right) printf("      special %d: kept %d back %d state %d\n", seen, kept2, back, all() == asItWas); good &= right; seen++; }
        check(good && seen == 15, "15 changes of the processor's registers (clock tick, vectors, caches, priorities, protection, interrupts off): noticed and put back, the plugin is not used again");
        static bool fine; fine = true; int n = 0; for (int k = 0; k < 300; k++) { Guard g; g.left = 50; fencedIn(g, room, regions, false); fine &= guardedCall(g, [](void*) { for (volatile int q = 0; q < 300; q = q + 1) {} }, nullptr); n++; } check(fine, "300 calls that change nothing: none is blamed"); (void)n; }
      // what it costs
      static uint32_t t0, t1; const auto none = [](void*) {}; t0 = tw_timer_now(); for (int k = 0; k < 2000; k++) { Guard g; g.ownCode = true; g.left = 20; guardedCall(g, none, nullptr); } t1 = tw_timer_now(); const uint32_t plain = t1 - t0; t0 = tw_timer_now(); for (int k = 0; k < 2000; k++) { Guard g; g.left = 20; fencedIn(g, room, regions, false); guardedCall(g, none, nullptr); } t1 = tw_timer_now(); const uint32_t full = t1 - t0; t0 = tw_timer_now(); for (int k = 0; k < 2000; k++) { Guard g; g.left = 20; g.brief = true; fencedIn(g, room, regions, false); guardedCall(g, none, nullptr); } t1 = tw_timer_now(); printf("      a short question %lu;", (unsigned long)((t1 - t0 - plain) * 40u / 2000u)); t1 = t0 + full; printf("      the fence costs %lu instructions a call\n", (unsigned long)((t1 - t0 - plain) * 40u / 2000u));
      mpu(0xE000ED24) = 0; }
    // too slow, without hanging: the clock is turned up so that a block seems to take most of the time; then half as much with pauses
    { auto v = all(0); for (auto& x : v) x->setPatch(patch); cyclesPerTick = 2900; int blocks = 0;
            const auto block = [&] { audioBlock(0, 100000000u); l.fill(0); r.fill(0); v[0]->renderVoiceAudio(ctx, std::nullopt, { polysynth::AudioBufferRef(l), polysynth::AudioBufferRef(r) }, sends); };
      for (; blocks < 6000 && stopped(0) == Stop::kNo; blocks++) { const uint32_t a = tw_timer_now(); keeps(true, block); const uint32_t took = tw_timer_now() - a; while (tw_timer_now() - a < took * 3) {} }
            const bool light = stopped(0) == Stop::kNo && loadPercent(0) > 5 && loadPercent(0) < 60; const int at = loadPercent(0);
      for (blocks = 0; blocks < 20000 && stopped(0) == Stop::kNo; blocks++) keeps(true, [&] { polysynth::MidiEvent on{}; on.type = polysynth::MidiEvent::Type::kNoteOn; on.data.note.note = NOTE; on.data.note.velocity = 110; v[0]->onMidiEvent(ctx, on); /* a sounding voice costs more than a silent one */ audioBlock(0, 0xFFFFFFFFu); for (int i = 0; i < 20; i++) v[0]->renderVoiceAudio(ctx, std::nullopt, { polysynth::AudioBufferRef(l), polysynth::AudioBufferRef(r) }, sends); });
      printf("      %d %% was allowed, %d %% was switched off\n", at, loadPercent(0)); check(light && stopped(0) == Stop::kTooSlow && stopped(2) == Stop::kNo, "over 60 % of the processor for 0.3 s: switched off; below that it plays on"); cyclesPerTick = 29; }
    // three plugins that are each allowed: together with the rest of the audio they are too much. audioBlock() as the audio interrupt calls it
    { closePlugin(0); closePlugin(1); closePlugin(2); bool open = true; for (int p = 0; p < 3; p++) open &= openPlugin(p, "x") == Result::kOk; check(open, "three plugins again");
      auto a = all(0), b = all(1), c = all(2); std::vector<std::unique_ptr<polysynth::InstrumentVoice>>* sets[3] = { &a, &b, &c }; for (auto* s : sets) for (auto& x : *s) { x->setPatch(patch); for (int k = 0; k < params; k++) x->onParamChange(k, patch->v[k]); polysynth::MidiEvent on{}; on.type = polysynth::MidiEvent::Type::kNoteOn; on.data.note.note = NOTE; on.data.note.velocity = 110; x->onMidiEvent(ctx, on); }
      const auto off = [] { int n = 0; for (int p = 0; p < 3; p++) n += stopped(p) != Stop::kNo; return n; };
      cyclesPerTick = 29; int played3 = 0; uint32_t plugins = 0;
      // The block's length follows what parts 1 and 3 cost at that moment, as a sound that fades costs less: all plugins at once are 100 / longer of it
      uint32_t cost[3] = {}; const auto strike = [&] { for (auto* s : sets) { polysynth::MidiEvent on{}; on.type = polysynth::MidiEvent::Type::kNoteOn; on.data.note.note = NOTE; on.data.note.velocity = 110; (*s)[0]->onMidiEvent(ctx, on); } };
      const auto run = [&](int blocks, int rest, int longer, int heavy, bool busy = true) { for (int k = 0; k < blocks; k++) { if (k % 16 == 0) strike(); plugins = 0; for (auto& x : cost) x = 0;
          keeps(true, [&] { for (int p = 0; p < 3 && busy; p++) for (int i = 0; i < (p == heavy ? 3 : 1); i++) { l.fill(1); r.fill(1); const uint32_t t0 = tw_timer_now(); (*sets[p])[0]->renderVoiceAudio(ctx, std::nullopt, { polysynth::AudioBufferRef(l), polysynth::AudioBufferRef(r) }, sends); const uint32_t took = (tw_timer_now() - t0) * cyclesPerTick; plugins += took; cost[p] = took; played3 += l[5] != 0 || l[6] != 0 || l[100] != 0; } });
          const uint32_t lasts = busy ? (cost[0] + cost[2]) * (uint32_t)longer : 100000000u; audioBlock(plugins + lasts / 100 * rest, lasts); } };
      strike(); run(200, 10, 40, -1); check(off() == 0, "far from the limit nothing is stopped");
      run(600, 40, 4, -1); check(off() == 0, "38 % plugins and 40 % of everything else: nothing is stopped");
      run(60, 40, 4, 1); check(off() == 0, "too much for less than 0.2 s: not yet");
      run(300, 40, 4, 1); check(stopped(1) == Stop::kOverload && stopped(0) == Stop::kNo && stopped(2) == Stop::kNo, "too much together for 0.3 s: the plugin that uses most is switched off, the others play on");
      int who = -1; check(takeStopped(who) == Stop::kOverload && who == 1, "and the player is told which");
      run(600, 97, 1, -1, false); check(off() == 1, "the Tracker's own audio is too much, the plugins do nothing: none is blamed");
      run(400, 97, 200, -1); check(off() == 1, "or next to nothing: none is blamed");
      // one block: what is over the plugins' share is silent, and the block ends in time
      const auto one = [&] { int n = 0; keeps(true, [&] { for (int i = 0; i < 20; i++) { l.fill(1); r.fill(1); (*sets[2])[0]->renderVoiceAudio(ctx, std::nullopt, { polysynth::AudioBufferRef(l), polysynth::AudioBufferRef(r) }, sends); bool silent = true; for (float x : l) silent &= x == 0; n += !silent; } }); return n; };
      audioBlock(0, 100000000u); strike(); audioBlock(0, 100000000u); const int whole = one(); audioBlock(0, 100000000u); strike(); audioBlock(0, std::max<uint32_t>(1000u, cost[2] * 4)); const int part = one(); audioBlock(0, 100000000u); strike(); const int after = one();
      printf("      20 voices: %d sound, with a short block %d, then %d\n", whole, part, after); check(whole == 20 && part < 10 && after == 20 && off() == 1, "over 75 % of a block: the rest of the plugins is silent for this block, not switched off, and plays on in the next"); }
    closePlugin(1);
    { check(sampleMemoryLimit() < SAMPLE_MEMORY_SIZE, "still loaded"); }
    closePlugin(0); closePlugin(2); check(sampleMemoryLimit() == SAMPLE_MEMORY_SIZE, "all closed: every byte is back");
    // the check with a fence that does not hold: it says so, no plugin is loaded, and nothing but the memory kept for it has changed
    { closePlugin(0); closePlugin(1); closePlugin(2); uint8_t* const free = (uint8_t*)((uint32_t)(externalRamScratchBuff + 200000) & ~16383u); bool good = checkFence(free, kCheckBytes).good(); int bad = 0; const uint32_t left = tw_timer_now(); (void)left;
      const auto around = [&] { uint32_t h = 0; for (int k = 1; k <= 4096; k++) h = h * 31u + ((uint32_t*)free)[-k] + ((uint32_t*)(free + kCheckBytes))[k - 1]; return h * 31u + sampleSum(SAMPLE_MEMORY_SIZE); };
      for (int how = 0; how < 6; how++)
      {
          const uint32_t was = around(); const uint32_t region[] = { 6, 8, 5, 10, 0, 0 }; uint32_t old = 0;
          if (how < 4) { mpu(0xE000ED98) = region[how]; old = mpu(0xE000EDA0); mpu(0xE000EDA0) = how == 3 ? old & ~1u : (old & ~(7u << 24)) | 1u << 24; } // another access than at the start; switched off
          else if (how == 4) mpu(0xE000ED94) = 4u; // all of the protection off
          __asm volatile("dsb\nisb"); const FenceCheck c = how == 5 ? checkFence(free + 1024, kCheckBytes) : checkFence(free, kCheckBytes); if (how < 4) { mpu(0xE000ED98) = region[how]; mpu(0xE000EDA0) = old; } else if (how == 4) mpu(0xE000ED94) = 5u; __asm volatile("dsb\nisb");
          const bool right = !c.good() && around() == was && mpuState() == mpuWas; if (!right) printf("      how %d: good %d same %d mpu %d\n", how, c.good(), around() == was, mpuState() == mpuWas); bad += right;
      }
      // the protection takes every register, and still does nothing: the writes and the stack get through. Only the kept memory may change
      extern bool noFence; const uint32_t was = around(); noFence = true; const FenceCheck c = checkFence(free, kCheckBytes); noFence = false; uint32_t m; __asm volatile("mrs %0, basepri" : "=r"(m));
      check(good && bad == 6 && !c.good() && c.tried == 1 && c.stopped == 0 && around() == was && m == 0, "a protection that is wrong, switched off, or takes its settings and does nothing: no plugin, and nothing outside the kept memory has changed"); }
    { static char text[1536]; reportText(text, sizeof(text)); printf("%s", text); check(strstr(text, "fence: GOOD; 10 writes outside, 10 stopped, 10 left") != nullptr, "the check before the first plugin: everything was stopped"); }
    check(mpuState() == mpuWas, "the memory protection is as it was at the start"); printf("plugin engine: %d failed\n", failed); return failed != 0;
}
