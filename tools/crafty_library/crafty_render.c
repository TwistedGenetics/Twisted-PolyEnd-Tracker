/* Twisted (TWP-F02): renders CRAFTY patches on the host with Crafty Synth's own C engine (core/synth/crafty), for the
 * offline preset library tools (validate.py). Not part of the firmware.
 *   crafty_render <patches.bin> <jobs.txt> <out dir>
 * patches.bin: whole cr_patch_t records (128 bytes each). jobs.txt: one render a line:
 *   <patch index> <note> <velocity> <blocks held> <blocks in all> <out name>
 * Each render: a fresh instance, the patch (cr_inst_use), its wavetable banks built (as the Tracker's main loop
 * builds them), one note, then float32 stereo interleaved at 44.1 kHz into <out dir>/<out name>. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cr_inst.h"

static cr_inst_t inst;
static float lr[2 * CR_INST_FRAMES];

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "usage: crafty_render patches.bin jobs.txt outdir\n"); return 2; }
    FILE *pf = fopen(argv[1], "rb");
    if (!pf) return 1;
    fseek(pf, 0, SEEK_END);
    long n = ftell(pf) / (long)sizeof(cr_patch_t);
    fseek(pf, 0, SEEK_SET);
    cr_patch_t *pp = (cr_patch_t *)malloc(sizeof(cr_patch_t) * (size_t)(n ? n : 1));
    if (fread(pp, sizeof(cr_patch_t), (size_t)n, pf) != (size_t)n) return 1;
    fclose(pf);
    FILE *jf = fopen(argv[2], "r");
    if (!jf) return 1;
    long idx; int note, vel, held, all; char name[256], path[1024];
    while (fscanf(jf, "%ld %d %d %d %d %255s", &idx, &note, &vel, &held, &all, name) == 6) {
        if (idx < 0 || idx >= n) { fprintf(stderr, "no patch %ld\n", idx); return 1; }
        cr_patch_t p = pp[idx];
        if (cr_patch_check(&p) != 0) { fprintf(stderr, "patch %ld: not a patch\n", idx); return 1; }
        cr_inst_init(&inst);
        cr_inst_set_user(&inst, 0);
        cr_inst_use(&inst, &p);
        cr_inst_transport(&inst, -1.0, 120.0f, 0);
        while (cr_inst_tables_pending(&inst)) cr_inst_tables(&inst);
        snprintf(path, sizeof(path), "%s/%s", argv[3], name);
        FILE *o = fopen(path, "wb");
        if (!o) return 1;
        for (int b = 0; b < all; b++) {
            if (b == 0) cr_inst_note(&inst, (uint32_t)note, (uint32_t)vel);
            if (b == held) cr_inst_note(&inst, (uint32_t)note, 0u);
            while (cr_inst_tables_pending(&inst)) cr_inst_tables(&inst);
            cr_inst_render(&inst, lr, CR_INST_FRAMES);
            fwrite(lr, sizeof(float), 2 * CR_INST_FRAMES, o);
        }
        fclose(o);
    }
    fclose(jf);
    return 0;
}
