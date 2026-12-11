/* Twisted (TWP-F02): what each CRAFTY patch costs on the emulated Cortex-M7 (QEMU, -icount), built with the firmware's
 * compiler and options as tools/perf/arm/run_crafty.sh builds CRAFTY. Instruction counts are estimates (no cache or
 * memory timing), for comparing patches with each other and with the factory presets. Not part of the firmware.
 *   built with -DCOST_NOTE=<note>; reads patches.bin from the directory QEMU runs in (semihosting)
 * Per patch: one note held 1.2 s, released, 2.0 s in all; the mean and the largest block, in instructions. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cr_inst.h"

extern void tw_timer_start(void);
extern uint32_t tw_timer_now(void);
uint64_t tw_prof[8];
static cr_inst_t inst;
static float lr[2 * CR_INST_FRAMES];

#ifndef COST_NOTE
#define COST_NOTE 48
#endif
int main(void)
{
    const uint32_t note = COST_NOTE;
    FILE *f = fopen("patches.bin", "rb");
    if (!f) { printf("cannot open patches.bin\n"); return 1; }
    tw_timer_start();
    cr_patch_t p;
    int idx = 0;
    const int held = 414, all = 689; /* 1.2 s, 2.0 s */
    while (fread(&p, sizeof p, 1, f) == 1) {
        cr_inst_init(&inst);
        cr_inst_set_user(&inst, 0);
        (void)cr_patch_check(&p);
        cr_inst_use(&inst, &p);
        cr_inst_transport(&inst, -1.0, 120.0f, 0);
        while (cr_inst_tables_pending(&inst)) cr_inst_tables(&inst);
        uint64_t sum = 0;
        uint32_t peak = 0;
        for (int b = 0; b < all; b++) {
            if (b == 0) cr_inst_note(&inst, note, 100u);
            if (b == held) cr_inst_note(&inst, note, 0u);
            while (cr_inst_tables_pending(&inst)) cr_inst_tables(&inst);
            uint32_t t0 = tw_timer_now();
            cr_inst_render(&inst, lr, CR_INST_FRAMES);
            uint32_t t = (tw_timer_now() - t0) * 40u;
            sum += t;
            if (t > peak) peak = t;
        }
        printf("patch %d: mean %lu, largest %lu instructions per block\n", idx, (unsigned long)(sum / (uint64_t)all),
               (unsigned long)peak);
        idx++;
    }
    fclose(f);
    return 0;
}
