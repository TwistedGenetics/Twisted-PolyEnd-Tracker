// Twisted (CE-009): a real .psyn plugin on the emulated Cortex-M7. Prints every byte it takes while it is loaded, shown,
// given 1 to 8 voices, played with random settings, and removed. run_cost.sh
#include "PsynImage.h"
#include <cmath>
#include <cstdio>
#include <cstring>
extern "C" void tw_timer_start(void);
extern "C" uint32_t tw_timer_now(void);
extern "C" const uint8_t psyn_file[], psyn_file_end[];
using namespace twpsyn;
alignas(32) static uint8_t memory[2 * 1024 * 1024];
static Arena arena;
struct Patch { float v[512]; bool has[512]; } patch;
static float lo[512], hi[512]; static bool choice[512]; static int params, allocs, frees, slots; static char texts;
static uint32_t rng = 1; static float uni() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 16777216.f; }
#ifndef TW_CASES
#define TW_CASES 6
#endif
static const uint8_t* at; static int32_t rd(void*, void* to, uint32_t n) { memcpy(to, at, n); at += n; return n; }
static PsynHostApi host = {
    .api_version = 1, .sample_rate = 44100, .block_size = 128,
    .slot_alloc = [](size_t n, size_t) { allocs++; return arena.alloc(n); }, .slot_free = [](void* p) { frees += p != nullptr; arena.free(p); },
    .patch_get_param_value = [](const void* p, int i, float* o) { auto& q = *(const Patch*)p; if (!p || i < 0 || i >= 512 || !q.has[i]) return false; *o = q.v[i]; return true; },
    .patch_get_param_final_value = [](const void* p, int i, float* o) { auto& q = *(const Patch*)p; if (!p || i < 0 || i >= 512 || !q.has[i]) return false; *o = q.v[i]; return true; },
    .patch_set_param_value = [](void* p, int i, bool h, float v, int) { auto& q = *(Patch*)p; q.has[i] = h; q.v[i] = v; },
    .patch_get_sample = [](const void*, int, PsynSampleData*) { return false; },
    .meta_set_info = [](void*, int, bool, bool, int) {},
    .meta_set_param_count = [](void*, int n) { params = n; },
    .meta_set_param = [](void*, int i, const PsynParamDesc* d) { lo[i] = d->min_value; choice[i] = d->is_enum; hi[i] = d->max_value; patch.has[i] = d->has_default; patch.v[i] = d->default_value; },
    .meta_add_sample_slot = [](void*, const PsynSampleSlotDesc*) { slots++; },
    .meta_add_flat_section = [](void*, const char*, const char*, const PsynLayoutElement*, int) {},
    .meta_add_33_section = [](void*, const char*, const char*, const PsynLayoutElement*, int) { return 0; },
    .meta_add_33_subsection = [](void*, int, const char*, const PsynLayoutElement*, int) {},
    .meta_set_default_macro = [](void*, int, const PsynMacroDesc*) {},
    .read_file = [](const char*, void*, uint32_t) -> int32_t { return -1; }, .write_file = [](const char*, const void*, uint32_t) -> int32_t { return -1; },
    .load_wav_file = [](const char*, int16_t**, uint32_t*, uint8_t*, uint32_t*) { return false; }, .free_wav_file = [](int16_t*) {} };
int main()
{
    setvbuf(stdout, nullptr, _IONBF, 0);
    arena.init(memory, sizeof(memory));
    at = psyn_file;
    Source src{ rd, nullptr, (uint32_t)(psyn_file_end - psyn_file) };
    PsynHeader h; Plugin p;
    Result r = readHeader(src, h);
    if (r == Result::kOk) r = load(src, h, arena, host, p);
    if (r != Result::kOk) { printf("%s\n", message(r)); return 1; }
    const uint32_t image = arena.used();
    printf("image %lu", (unsigned long)image);
    p.api->create_metadata(&patch, &patch);
    printf(" | shown %lu params %d sample slots %d", (unsigned long)(arena.used() - image), params, slots);
    const uint32_t shown = arena.used();
    void* v[8] = {}; uint32_t last = arena.used(); const int most = h.max_voices;
    for (int i = 0; i < most; i++)
    {
        v[i] = p.api->create_voice(i);
        if (!v[i]) { printf(" voice %d refused\n", i + 1); return 1; }
        if (i == 0 || arena.used() - last != 0) { if (i < 2) printf(" | voice %d %lu", i + 1, (unsigned long)(arena.used() - last)); }
        last = arena.used();
        if (p.api->voice_set_patch) p.api->voice_set_patch(v[i], &patch);
    }
    const uint32_t full = arena.used();
    static float l[128], rr[128], a[128], b[128]; float* aux[2] = { a, b };
    PsynVoiceContext ctx{ 170.f, 2.f }; float loud = 0; uint32_t worst = 0; uint64_t sum = 0; uint32_t n = 0; bool finite = true;
    uint64_t hash = 1469598103934665603ull;
    tw_timer_start();
    for (int c = 0; c < TW_CASES; c++)
    {
        if (c) for (int i = 0; i < params; i++) for (int k = 0; k < most; k++) { patch.has[i] = true; if (!k) { patch.v[i] = lo[i] + (hi[i] - lo[i]) * uni(); if (choice[i]) patch.v[i] = std::floor(patch.v[i] + 0.5f); } // a value between two choices stops PHZ for good: the host must round
                if (p.api->voice_on_param_change) p.api->voice_on_param_change(v[k], i, true, patch.v[i]); }
        for (int k = 0; k < most; k++) { PsynMidiEvent on{ PSYN_MIDI_NOTE_ON, 0, (uint8_t)(36 + (c * 5 + k * 7) % 48), 110, 0, 0 }; p.api->voice_on_midi_event(v[k], &ctx, &on); }
        for (int q = 0; q < 40; q++)
        {
            if (q == 30) for (int k = 0; k < most; k++) { PsynMidiEvent off{ PSYN_MIDI_NOTE_OFF, 0, (uint8_t)(36 + (c * 5 + k * 7) % 48), 0, 0, 0 }; p.api->voice_on_midi_event(v[k], &ctx, &off); }
            for (int k = 0; k < most; k++)
            {
                memset(l, 0, sizeof l); memset(rr, 0, sizeof rr);
                const uint32_t t = tw_timer_now();
                p.api->voice_render_audio(v[k], &ctx, l, rr, aux, 2);
                const uint32_t d = tw_timer_now() - t; worst = d > worst ? d : worst; sum += d; n++;
                for (int i = 0; i < 128; i++) { finite &= std::isfinite(l[i]) && std::isfinite(rr[i]); loud = std::fabs(l[i]) > loud ? std::fabs(l[i]) : loud; uint32_t u; memcpy(&u, &l[i], 4); hash = (hash ^ u) * 1099511628211ull; }
            }
        }
    }
    char text[32]; for (int i = 0; i < params; i++) if (p.api->format_param) p.api->format_param(&patch, i, patch.v[i], text, 32);
    printf(" | %d voices %lu | room needed %lu", most, (unsigned long)full, (unsigned long)arena.reach());
    for (auto x : v) if (x) p.api->destroy_voice(x);
    const bool back = arena.used() == shown; // the plugin's own tables stay until it goes
    arena.init(memory, sizeof(memory));
    printf(" | all given back: %s | loudest %.2f, finite %s | instructions a block and voice: mean %lu worst %lu | hash %08lx%08lx\n", back ? "yes" : "NO", loud, finite ? "yes" : "NO", (unsigned long)(sum * 40 / n), (unsigned long)(worst * 40), (unsigned long)(hash >> 32), (unsigned long)hash);
    return 0;
}
