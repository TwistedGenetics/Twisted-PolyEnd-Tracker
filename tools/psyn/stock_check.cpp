// Do the built-in stock engines (prebuilt library) hang on the same random settings? run_stock_check.sh
#include "PluginGuard.h"
#include "PolySynth/sdk/InstrumentType.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
using namespace polysynth;
namespace polysynth { extern std::unique_ptr<InstrumentType> STOCK(); }
extern "C" __attribute__((used)) void tickBody(uint32_t* frame) { twpsyn::guardTick(frame); }
extern "C" __attribute__((naked)) void tickHandler() { __asm volatile("tst lr, #4\nite eq\nmrseq r0, msp\nmrsne r0, psp\nb tickBody\n"); }
extern void (*const vectors[16])(void) asm("vectors"); alignas(128) static void (*table[16])();
#include "test_patch.h"
int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    for (int i = 0; i < 16; i++) table[i] = vectors[i];
    table[15] = tickHandler; *(volatile uint32_t*)0xE000ED08 = (uint32_t)table;
    *(volatile uint32_t*)0xE000E014 = 25000 - 1; *(volatile uint32_t*)0xE000E018 = 0; *(volatile uint32_t*)0xE000E010 = 7;
    auto type = STOCK(); auto patch = std::make_shared<TestPatch>(); type->createMetadata(*patch, patch->m);
    const int params = patch->m.params.size(); uint32_t rng = 1; auto uni = [&] { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; };
    int hung = 0; InstrumentVoice::InstrumentVoiceContext ctx{ 170.f }; std::array<float, 128> l, r, a, b; AudioBufferRef sends[2] = { AudioBufferRef(a), AudioBufferRef(b) };
    float loud = 0;
    for (int c = 0; c < 60; c++)
    {
        auto v = type->createVoice(0); v->setPatch(patch);
        for (int k = 0; k < params; k++) { const auto& q = patch->m.params[k]; float y = (float)q.minValue + ((float)q.maxValue - (float)q.minValue) * uni(); if (q.isEnum) y = std::floor(y + .5f); patch->v[k] = y; }
        for (int k = 0; k < params; k++) v->onParamChange(k, patch->v[k]);
        std::function<void()> work = [&] { for (int q = 0; q < 200; q++) { if (q % 40 == 0) { MidiEvent on{}; on.type = MidiEvent::Type::kNoteOn; on.data.note.note = 40 + q / 10; on.data.note.velocity = 110; v->onMidiEvent(ctx, on); }
            l.fill(0); r.fill(0); v->renderVoiceAudio(ctx, std::nullopt, { AudioBufferRef(l), AudioBufferRef(r) }, sends); for (float x : l) loud = std::max(loud, std::fabs(x)); } };
        twpsyn::Guard g; g.ownCode = true; g.from = 0; g.bytes = 0xF0000000u; g.left = 400;
        if (!twpsyn::guardedCall(g, [](void* p) { (*(std::function<void()>*)p)(); }, &work)) { hung++; v.release(); }
    }
    printf("%d parameters, loudest %.2f: %d of 60 random settings hang\n", params, loud, hung);
}
