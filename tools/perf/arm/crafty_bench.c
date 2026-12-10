/* Twisted: CRAFTY rendered on the emulated Cortex-M7, built with the firmware's compiler and options.
 * For each case: a 64-bit hash of every output sample's bits (two builds are bit-exact on the Tracker's
 * own code generation and maths library if every hash matches) and the instructions it took (an
 * estimate of cost: no cache or memory timing). */
#include "cr_inst.h"
#include "cr_patch.h"
#include "cr_user.h"
#include <stdio.h>
#include <string.h>
#include <stdint.h>
void tw_timer_start(void);
uint32_t tw_timer_now(void);
static cr_inst_t inst;
static uint8_t user[CR_USER_BYTES];
static float lr[256];
static uint64_t total_ticks;
uint64_t tw_prof[8];
static void one(const char *name, uint32_t preset, int ftype, int res, uint32_t note, int blocks)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t t0, t;
    cr_inst_init(&inst);
    cr_inst_set_user(&inst, user);
    cr_inst_load(&inst, preset);
#ifdef TW_BENCH_OFF /* the cost of one part: that parameter set to 0 after the preset loads (not a comparison of output) */
    cr_inst_param(&inst, TW_BENCH_OFF, 0u);
#endif
    if (ftype >= 0) cr_inst_param(&inst, CR_FTYPE, (uint32_t)ftype);
    if (res >= 0) cr_inst_param(&inst, CR_RES, (uint32_t)res);
    cr_inst_transport(&inst, -1.0, 120.0f, 0);
    t0 = tw_timer_now();
    for (int b = 0; b < blocks; b++) {
        if (b == 0) cr_inst_note(&inst, note, 100);
        if (b == blocks * 2 / 3) cr_inst_note(&inst, note, 0);
        cr_inst_render(&inst, lr, 128);
        for (int i = 0; i < 256; i++) { uint32_t u; memcpy(&u, &lr[i], 4); h = (h ^ u) * 1099511628211ull; }
    }
#ifdef TW_SELFTEST_BREAK
    if (preset == 0u && note == 36u && ftype < 0) h ^= 1u; /* CI self-test: one case must come out different */
#endif
    t = tw_timer_now() - t0;
    total_ticks += t;
    printf("%s preset %lu ftype %d res %d note %lu: hash %08lx%08lx, %lu instructions per block\n", name, (unsigned long)preset, ftype,
           res, (unsigned long)note, (unsigned long)(h >> 32), (unsigned long)h, (unsigned long)((uint64_t)t * 40u / (uint64_t)blocks));
}
/* Twisted (OD-007): a note and its ending, rendered as CraftySynthVoice renders it: until the amp envelope has
 * ended and the output has stayed under -90 dB for 690 blocks (2 s), at most 'cap' blocks. The hash covers every
 * sample; the reverb's silence path is exercised once its lines hold only zeros. */
#ifdef TW_RVB_COUNT
extern uint32_t tw_rvb_blocks, tw_rvb_silent;
#endif
static void tail(uint32_t preset, uint32_t note, int on, int cap)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t t0, t;
    int b, quiet = 0;
    cr_inst_init(&inst);
    cr_inst_set_user(&inst, user);
    cr_inst_load(&inst, preset);
    cr_inst_transport(&inst, -1.0, 120.0f, 0);
#ifdef TW_RVB_COUNT
    tw_rvb_blocks = tw_rvb_silent = 0;
#endif
    t0 = tw_timer_now();
    for (b = 0; b < cap && quiet < 690; b++) {
        float peak = 0.f;
        if (b == 0) cr_inst_note(&inst, note, 100);
        if (b == on) cr_inst_note(&inst, note, 0);
        cr_inst_render(&inst, lr, 128);
        for (int i = 0; i < 256; i++) {
            uint32_t u;
            float a = lr[i] < 0.f ? -lr[i] : lr[i];
            memcpy(&u, &lr[i], 4);
            h = (h ^ u) * 1099511628211ull;
            peak = a > peak ? a : peak;
        }
        quiet = (inst.syn.env[1].st == 0u && peak < 3.0e-5f) ? quiet + 1 : 0;
    }
    t = tw_timer_now() - t0;
    total_ticks += t;
    printf("tail preset %lu ftype -1 res -1 note %lu: hash %08lx%08lx, %lu instructions per block, %d blocks",
           (unsigned long)preset, (unsigned long)note, (unsigned long)(h >> 32), (unsigned long)h,
           (unsigned long)((uint64_t)t * 40u / (uint64_t)b), b);
#ifdef TW_RVB_COUNT
    printf(", reverb control blocks %lu, silent %lu", (unsigned long)tw_rvb_blocks, (unsigned long)tw_rvb_silent);
#endif
    printf("\n");
}
/* Twisted (OD-008): every reverb mode with its mix full, at settings that reach the saturators, the sustaining top
 * of DECAY and the extremes of SIZE, WARP, DENSITY and MOD; SIZE moved during the note (the lines glide again) */
static void reverb(uint32_t mode, const uint8_t *s, int blocks)
{
    uint64_t h = 1469598103934665603ull;
    uint32_t t0, t;
    cr_inst_init(&inst);
    cr_inst_set_user(&inst, user);
    cr_inst_load(&inst, 3u);
    cr_inst_param(&inst, CR_VMODE, mode * 22u);
    cr_inst_param(&inst, CR_VMIX, 127u);
    cr_inst_param(&inst, CR_VSIZE, s[0]);
    cr_inst_param(&inst, CR_VDECAY, s[1]);
    cr_inst_param(&inst, CR_VDENS, s[2]);
    cr_inst_param(&inst, CR_VWARP, s[3]);
    cr_inst_param(&inst, CR_VMOD, s[4]);
    cr_inst_transport(&inst, -1.0, 120.0f, 0);
    t0 = tw_timer_now();
    for (int b = 0; b < blocks; b++) {
        if (b == 0) cr_inst_note(&inst, 48u, 110);
        if (b == blocks / 3) cr_inst_param(&inst, CR_VSIZE, 127u - s[0]);
        if (b == blocks / 2) cr_inst_note(&inst, 48u, 0);
        cr_inst_render(&inst, lr, 128);
        for (int i = 0; i < 256; i++) { uint32_t u; memcpy(&u, &lr[i], 4); h = (h ^ u) * 1099511628211ull; }
    }
    t = tw_timer_now() - t0;
    total_ticks += t;
    printf("reverb mode %lu size %u decay %u dens %u warp %u mod %u: hash %08lx%08lx, %lu instructions per block\n", (unsigned long)mode,
           s[0], s[1], s[2], s[3], s[4], (unsigned long)(h >> 32), (unsigned long)h, (unsigned long)((uint64_t)t * 40u / (uint64_t)blocks));
}
int main(void)
{
    memset(user, 0xFF, sizeof user);
    tw_timer_start();
    for (uint32_t p = 0; p < CR_NFACTORY; p++)
        for (uint32_t n = 36; n <= 84; n += 24) one("factory", p, -1, -1, n, 120);
    for (uint32_t p = 0; p < 10; p += 9)
        for (int ft = 0; ft < 128; ft += 11)
            for (int r = 0; r < 128; r += 42) one("filter", p, ft, r, 36, 120);
    for (uint32_t p = 0; p < CR_NFACTORY; p += 2)
        tail(p, 48u + (p & 7u), 30, 1500);
    {
        static const uint8_t RS[5][5] = {{64, 64, 64, 0, 64}, {127, 127, 127, 127, 127}, {0, 0, 0, 64, 0},
                                         {100, 126, 30, 90, 100}, {20, 124, 127, 10, 30}};
        for (uint32_t m = 0; m < 6u; m++)
            for (int s = 0; s < 5; s++)
                reverb(m, RS[s], 240);
    }
    printf("total: %lu million instructions\n", (unsigned long)(total_ticks * 40u / 1000000u));
#ifdef TW_BENCH_STAGES
    if (tw_prof[4] && tw_prof[5])
        printf("stages (instructions): control %lu per call; per sample: oscillators %lu, sub+filter+dist+era+phaser+delay %lu, chorus+reverb+ott %lu\n",
               (unsigned long)(tw_prof[0] * 40u / tw_prof[4]), (unsigned long)(tw_prof[1] * 40u / tw_prof[5]),
               (unsigned long)(tw_prof[2] * 40u / tw_prof[6]), (unsigned long)(tw_prof[3] * 40u / tw_prof[7]));
#endif
    return 0;
}
