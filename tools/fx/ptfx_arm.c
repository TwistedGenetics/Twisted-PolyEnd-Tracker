// Twisted: loads a built .ptfx file as the Tracker does, at an address it was not linked for, and prints its output (QEMU, Cortex-M7).
#include "tracker_plugin.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern const unsigned char plugin_file[], plugin_params[];
static uint32_t extra;
static void more(uint32_t a, uint32_t b) { extra = a + b; }
static const int16_t* second(uint32_t* n, uint8_t* c) { *n = 0; *c = 0; return 0; }
static const char* text(uint8_t i) { (void)i; return "JUNGLE"; }
static const PtfxHostApi host = { 44100, sinf, cosf, tanf, tanhf, powf, expf, sqrtf, logf, log10f, fminf, fmaxf, fabsf, memcpy, memset, rand, more, 0, 0, second, text, text };
static int16_t in[2][12000], out[2][12000];
int main(void)
{
    PtfxHeader h; memcpy(&h, plugin_file, sizeof(h));
    const uint32_t size = h.code_size + h.bss_size;
    char* place = (char*)(((uintptr_t)malloc(size + 4096) + 4095u) & ~4095u) - 4096 + 4096; // code may use page-relative addresses
    memcpy(place, plugin_file + h.code_offset, h.code_size); memset(place + h.code_size, 0, h.bss_size);
    void* scratch = h.scratch_size ? calloc(1, h.scratch_size) : 0;
    __asm volatile("dsb\n isb");
    ((PtfxInitFunc)((uintptr_t)(place + h.init_offset) | 1u))(scratch, h.scratch_size, &host);
    const float* par = (const float*)plugin_params;
    for (int i = 0; i < 12; i++) ((PtfxSetParamFunc)((uintptr_t)(place + h.set_param_offset) | 1u))((uint8_t)i, i < h.num_params ? par[i] : 0.0f);
    uint32_t seed = 7;
    for (int i = 0; i < 12000; i++) { seed = seed * 1103515245u + 12345u; in[0][i] = (int16_t)(seed >> 17) / 2; in[1][i] = (int16_t)(20000.0f * sinf((float)i * 0.05f)); }
    const int gen = h.flags & PTFX_FLAG_GENERATOR; uint32_t n = gen && extra && extra < 12000 ? extra : 12000, done = 0;
    while (done < n) { uint32_t k = n - done > 5000 ? 5000 : n - done; const int16_t* i[2] = { in[0] + done, in[1] + done }; int16_t* o[2] = { out[0] + done, out[1] + done };
        int32_t got = ((PtfxProcessBlockFunc)((uintptr_t)(place + h.process_block_offset) | 1u))(gen ? 0 : i, o, k, 2); if (got <= 0) break; done += (uint32_t)got; }
    printf("%lu\n", (unsigned long)done);
    for (uint32_t i = 0; i < done; i += 1) printf("%d %d\n", out[0][i], out[1][i]);
    return 0;
}
