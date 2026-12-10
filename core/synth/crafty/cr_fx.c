/* SPDX-License-Identifier: GPL-3.0-only
 * Crafty Synth: the effects (see cr_fx.h). Copyright (C) 2026 Jamie (TwistedGenetics). */
#include "cr_fx.h"
#include "cr_math.h"

#define FS 44100.f

#ifndef CR_FX_BLOCK /* Twisted: where the chorus and OTT block functions go (the Tracker+: see crafty_cr_fx.c) */
#define CR_FX_BLOCK
#endif

/* Twisted (OD-008): a * b + c as the firmware's compiler forms it where it fuses (written-out loops would not
 * fuse it on their own): one fused multiply-add on the Cortex-M7; elsewhere (the host's DSP checks, built without
 * contraction) the plain expression, as that compiler forms it */
#if defined(__arm__) && defined(__ARM_FEATURE_FMA)
#define CR_FMA(a, b, c) __builtin_fmaf((a), (b), (c))
#else
#define CR_FMA(a, b, c) ((a) * (b) + (c))
#endif
static float xclampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static float soft3(float x)            /* cubic soft clip: unity at 0, flat at +-1.5 */
{
    x = xclampf(x, -1.5f, 1.5f);
    return x - 0.148148148f * x * x * x;
}

/* ---- EraCrush's machines: native rate, bits, mu (0 linear), output filter Hz (0: tracks the rate), its Q ---- */
static const float ERA[5][5] = {
    {26040.f, 12.f, 0.f, 11000.f, 0.62f},     /* SP-1200: gritty 12-bit linear, a biting output filter */
    {40000.f, 12.f, 18.f, 15000.f, 0.71f},    /* MPC60: companded 12-bit, smooth */
    {31250.f, 12.f, 0.f, 0.f, 0.71f},         /* S950: filters track the rate */
    {44100.f, 16.f, 0.f, 0.f, 0.71f},         /* S1000: clean, for rate tricks */
    {28867.f, 8.f, 0.f, 4400.f, 0.66f}};      /* Amiga (Paula): 8-bit, the LED filter */

/* ---- Horizon's modes, in small: clean and warped ratios, the feedback permutation, density (Hadamard blend)
 * at DENSITY 0 / 100, input diffusion, the most gain a pass, loop high / low pass, mod rate and depth (ms), drive,
 * bloom (input into lines 0-1 only, output from the late ones) ---- */
typedef struct {
    float clean[8], warped[8];
    int8_t src[8];
    float dmin, dmax, diff, fbmax, hp, lp, mrate, mdepth, drive;
    uint8_t bloom;
} vmode_t;
static const vmode_t VM[6] = {
    {{0.5f, 0.375f, 0.333f, 0.25f, 0.2f, 0.167f, 0.125f, 0.1f}, {0.5f, 0.437f, 0.391f, 0.344f, 0.307f, 0.271f, 0.244f, 0.217f},
     {1, 0, 3, 2, 5, 4, 7, 6}, 0.85f, 1.f, 0.75f, 0.96f, 40.f, 6000.f, 0.8f, 0.4f, 1.f, 0},          /* Room */
    {{1.f, 0.75f, 0.667f, 0.5f, 0.375f, 0.333f, 0.25f, 0.188f}, {1.f, 0.873f, 0.781f, 0.687f, 0.613f, 0.541f, 0.487f, 0.433f},
     {1, 0, 3, 2, 5, 4, 7, 6}, 0.75f, 1.f, 0.7f, 0.995f, 40.f, 8500.f, 0.5f, 0.9f, 1.f, 0},          /* Hall */
    {{1.f, 0.75f, 0.667f, 0.5f, 0.375f, 0.333f, 0.25f, 0.188f}, {1.f, 0.873f, 0.781f, 0.687f, 0.613f, 0.541f, 0.487f, 0.433f},
     {0, 1, 2, 3, 4, 5, 6, 7}, 0.f, 0.55f, 0.35f, 0.995f, 30.f, 16000.f, 0.25f, 2.f, 1.f, 0},        /* Halo */
    {{1.f, 0.97f, 0.5f, 0.49f, 0.75f, 0.74f, 0.25f, 0.245f}, {0.93f, 1.f, 0.71f, 0.66f, 0.83f, 0.78f, 0.59f, 0.55f},
     {6, 7, 0, 1, 2, 3, 4, 5}, 0.2f, 0.85f, 0.65f, 0.995f, 40.f, 9000.f, 0.35f, 1.5f, 1.f, 1},       /* Swell */
    {{1.f, 0.99f, 0.75f, 0.74f, 0.875f, 0.86f, 0.625f, 0.61f}, {0.97f, 1.f, 0.89f, 0.85f, 0.94f, 0.91f, 0.81f, 0.77f},
     {6, 7, 0, 1, 2, 3, 4, 5}, 0.4f, 1.f, 0.75f, 1.01f, 50.f, 6500.f, 0.12f, 2.5f, 1.f, 1},          /* Abyss */
    {{1.f, 1.f, 0.5f, 0.5f, 0.75f, 0.75f, 0.25f, 0.25f}, {1.f, 0.98f, 0.5f, 0.52f, 0.74f, 0.77f, 0.26f, 0.24f},
     {1, 0, 3, 2, 5, 4, 7, 6}, 0.f, 0.4f, 0.25f, 1.04f, 150.f, 3200.f, 0.3f, 0.6f, 2.2f, 0},         /* Dub */
};
static const uint16_t DIFF_LEN[4] = {142, 107, 379, 277};

void cr_fx_init(cr_fx_t *f, int16_t *mem)
{
    uint8_t *b = (uint8_t *)f;
    uint32_t i;
    for (i = 0; i < sizeof *f; i++)
        b[i] = 0;
    for (i = 0; i < CR_FX_MEM; i++)
        mem[i] = 0;
    f->line = mem;
    f->diff = mem + 8u * CR_VLINE;
    f->cho = f->diff + 4u * CR_VDIFF;
    for (i = 0; i < 8u; i++) {
        f->vlen[i] = f->vlen_t[i] = 1000.f;
        f->vgin[i] = (i & 1u) ? -0.35f : 0.35f;   /* Twisted P1: the line inputs' gains (cr_fx_reverb) */
    }
    f->er_q = 2048.f;
    f->vquiet = CR_VLINE;                       /* Twisted (OD-007): the lines and diffusers were just cleared */
}

void cr_fx_set(cr_fx_t *f, uint32_t era, float crush, float phmix, float phrate, float chmix, float chrate,
               uint32_t vmode, float size, float decay, float vmix, float warp, float dens, float vmod, float ott)
{
    uint32_t i;
    {   /* Twisted: called every control block; the coefficients only change when an argument does */
        const float a[15] = { (float)era, crush, phmix, phrate, chmix, chrate, (float)vmode, size, decay, vmix,
                              warp, dens, vmod, ott, 0.f };
        int same = f->set_valid;
        for (i = 0; i < 15u && same; i++)
            same = a[i] == f->set_last[i];
        if (same)
            return;
        for (i = 0; i < 15u; i++)
            f->set_last[i] = a[i];
        f->set_valid = 1;
    }
    /* EraCrush */
    f->era = era > 5u ? 5u : era;
    if (f->era) {
        const float *m = ERA[f->era - 1u];
        float rate = m[0] * cr_exp2f(-crush * 4.32f), post = m[3] > 0.f ? m[3] : 0.45f * rate, g;
        f->er_inc = rate / FS;
        f->er_q = cr_exp2f(m[1] - 1.f);
        f->er_mu = m[2];
        f->er_munorm = m[2] > 0.f ? 1.f / cr_log2f(1.f + m[2]) : 1.f;
        f->er_g = 1.f + crush * 1.5f;                                     /* a little hotter as it crushes */
        f->er_mk = 1.f / (1.f + crush * 0.6f);
        g = cr_tanf(3.14159265f * xclampf(post, 50.f, 0.45f * FS) / FS);
        f->er_post_g = g;
        f->er_post_k = 1.f / m[4];
        /* Twisted P1: the output filter's three coefficients, as cr_fx_era formed them for every sample
         * (one division a sample); they depend only on the two values above */
        f->er_a1 = 1.f / (1.f + g * (g + f->er_post_k));
        f->er_a2 = g * f->er_a1;
        f->er_a3 = g * f->er_a2;
    }
    /* phaser, chorus */
    f->ph_mix = phmix;
    f->ph_inc = 0.02f * cr_exp2f(phrate * 8.2f) / FS;                    /* 0.02 .. 6 Hz */
    f->ch_mix = chmix;
    f->ch_inc = 0.1f * cr_exp2f(chrate * 6.3f) / FS;                     /* 0.1 .. 8 Hz */
    f->ch_depth = (0.0035f / (1.f + chrate * 3.f)) * FS;                  /* deeper when slow (stays in tune) */
    /* reverb */
    if (vmode > 5u)
        vmode = 5u;
    f->vmode = vmode;
    {
        const vmode_t *v = &VM[vmode];
        float base = 0.010f * cr_exp2f(size * 3.2f) * FS;                 /* 10 .. 92 ms: the longest line */
        for (i = 0; i < 8u; i++) {
            float r = v->clean[i] + (v->warped[i] - v->clean[i]) * warp;
            f->vlen_t[i] = xclampf(base * r, 8.f, (float)CR_VLINE - 80.f);
        }
        /* DECAY: the reverb time, 0.3 .. 30 s, each line's gain set by its length (short lines lose a little at
         * each of their many passes). At the top the sustaining modes (Abyss, Dub: most gain above 1) hold */
        {
            float rt = 0.3f * cr_exp2f(xclampf(decay, 0.f, 1.f) * 6.64f);
            for (i = 0; i < 8u; i++)
                f->vgl[i] = decay >= 0.98f && v->fbmax > 1.f ? v->fbmax : cr_exp2f(-f->vlen_t[i] * 9.966f / (rt * FS));
            f->vg = f->vgl[0];
        }
        f->vdense = v->dmin + (v->dmax - v->dmin) * dens;
        /* the mixing: butterflies at an angle (45 degrees: a Hadamard), so energy is kept at any DENSITY */
        f->vsin = cr_sin_turn(f->vdense * 0.125f);
        f->vcos = cr_sin_turn(f->vdense * 0.125f + 0.25f);
        f->vdiff = v->diff * dens;
        f->vlp = 1.f - cr_exp2f(-6.2832f * xclampf(v->lp * 1.6f, 100.f, 18000.f) / FS * 1.4427f);
        f->vhp = 1.f - cr_exp2f(-6.2832f * v->hp * 0.25f / FS * 1.4427f);   /* (short lines: many passes a second) */
        f->vmod_inc = v->mrate * (0.3f + vmod) / FS;
        f->vmod_d = v->mdepth * 0.001f * FS * vmod;
        f->vdrive = v->drive;
        f->vout_g = 0.5f;
        /* Twisted P1: what cr_fx_reverb tested and divided for every line of every sample */
        f->vdrive_r = 1.f / f->vdrive;
        for (i = 0; i < 8u; i++)
            f->vsat[i] = (uint8_t)(f->vgl[i] > 0.97f || f->vdrive > 1.f);
        f->vsettled = 0;   /* the targets may have moved */
    }
    f->vmix = vmix;
    f->ott = ott;
    f->ot_mk = 1.f + ott * 0.5f;
}

float cr_fx_era(cr_fx_t *f, float x)
{
    float v3, v1, v2;
    if (!f->era)
        return x;
    f->er_ph += f->er_inc;
    if (f->er_ph >= 1.f) {                                                /* the sample clock */
        float c = xclampf(x * f->er_g, -1.f, 1.f);
        f->er_ph -= 1.f;
        if (f->er_mu > 0.f) {                                             /* companded (MPC60) */
            float a = c < 0.f ? -c : c, e;
            e = cr_log2f(1.f + f->er_mu * a) * f->er_munorm;
            e = (float)(int32_t)(e * f->er_q + 0.5f) / f->er_q;
            e = (cr_exp2f(e / f->er_munorm) - 1.f) / f->er_mu;
            f->er_hold = c < 0.f ? -e : e;
        } else
            f->er_hold = (float)(int32_t)(c * f->er_q + (c < 0.f ? -0.5f : 0.5f)) / f->er_q;
    }
    /* the machine's output filter: a 2-pole low pass on the held samples */
    {
        const float a1 = f->er_a1, a2 = f->er_a2, a3 = f->er_a3;
        v3 = f->er_hold - f->er_s2;
        v1 = a1 * f->er_s1 + a2 * v3;
        v2 = f->er_s2 + a2 * f->er_s1 + a3 * v3;
        f->er_s1 = 2.f * v1 - f->er_s1;
        f->er_s2 = 2.f * v2 - f->er_s2;
    }
    return v2 * f->er_mk;
}

float cr_fx_phaser(cr_fx_t *f, float x)
{
    float lfo, hz, t, c, u, y;
    uint32_t i;
    if (f->ph_mix <= 0.f)
        return x;
    f->ph_lfo += f->ph_inc;
    if (f->ph_lfo >= 1.f)
        f->ph_lfo -= 1.f;
    lfo = f->ph_lfo < 0.5f ? 2.f * f->ph_lfo : 2.f - 2.f * f->ph_lfo;    /* a triangle */
    hz = 200.f * cr_exp2f(lfo * 4.f);
    t = 3.14159265f * hz / FS;                                            /* tan for small angles */
    c = (1.f - t) / (1.f + t);
    u = x + 0.55f * f->ph_fb;
    for (i = 0; i < 4u; i++) {
        float a = -c * u + f->ph_ap[i];
        f->ph_ap[i] = u + c * a;
        u = a;
    }
    f->ph_fb = u;
    y = 0.5f * (x + u);
    return x + (y - x) * f->ph_mix;
}

/* Twisted (OD-008): always inlined (it was a call in flash, 8 a reverb sample and 2 a chorus sample, from ITC) */
static inline __attribute__((always_inline)) float tap(const int16_t *buf, uint32_t len, uint32_t w, float d)
{
    float rp = (float)w - d, fr, a0, a1;
    uint32_t r0;
    if (rp < 0.f)
        rp += (float)len;
    r0 = (uint32_t)rp;
    fr = rp - (float)r0;
    a0 = (float)buf[r0 & (len - 1u)];
    a1 = (float)buf[(r0 + 1u) & (len - 1u)];
    return (a0 + (a1 - a0) * fr) * (1.f / 16384.f);
}

static inline __attribute__((always_inline)) void chorus_one(cr_fx_t *f, float x, float *l, float *r)
{
    float tri, dl, dr, wl, wr, c = 0.007f * FS;                          /* 7 ms in the middle */
    f->cho[f->cho_w] = (int16_t)(xclampf(x, -1.99f, 1.99f) * 16384.f);
    f->ch_lfo += f->ch_inc;
    if (f->ch_lfo >= 1.f)
        f->ch_lfo -= 1.f;
    tri = f->ch_lfo < 0.5f ? 4.f * f->ch_lfo - 1.f : 3.f - 4.f * f->ch_lfo;
    dl = c + f->ch_depth * tri;
    dr = c - f->ch_depth * tri;                                           /* the other side the other way */
    wl = tap(f->cho, CR_CHO_LEN, f->cho_w, dl);
    wr = tap(f->cho, CR_CHO_LEN, f->cho_w, dr);
    f->cho_w = (f->cho_w + 1u) & (CR_CHO_LEN - 1u);
    *l = x * (1.f - 0.5f * f->ch_mix) + wl * f->ch_mix * 0.8f;
    *r = x * (1.f - 0.5f * f->ch_mix) + wr * f->ch_mix * 0.8f;
}

void cr_fx_chorus(cr_fx_t *f, float x, float *l, float *r)
{
    if (f->ch_mix <= 0.f) {
        *l = *r = x;
        return;
    }
    chorus_one(f, x, l, r);
}

/* Twisted (perf): a control block at a time (its settings do not change within one), each sample as above */
CR_FX_BLOCK void cr_fx_chorus_block(cr_fx_t *f, const float *x, float *l, float *r, uint32_t n)
{
    uint32_t k;
    if (f->ch_mix <= 0.f) {
        for (k = 0; k < n; k++)
            l[k] = r[k] = x[k];
        return;
    }
    for (k = 0; k < n; k++)
        chorus_one(f, x[k], &l[k], &r[k]);
}

#ifndef CR_HOT
#define CR_HOT
#endif
/* Twisted (OD-008): which of the table's three feedback permutations a mode uses (0: another, taken by the loop) */
static inline __attribute__((always_inline)) uint32_t perm_of(const vmode_t *v)
{
    static const int8_t P1[8] = {1, 0, 3, 2, 5, 4, 7, 6}, P2[8] = {0, 1, 2, 3, 4, 5, 6, 7}, P3[8] = {6, 7, 0, 1, 2, 3, 4, 5};
    uint32_t i, e1 = 1, e2 = 1, e3 = 1;
    for (i = 0; i < 8u; i++) {
        e1 &= v->src[i] == P1[i];
        e2 &= v->src[i] == P2[i];
        e3 &= v->src[i] == P3[i];
    }
    return e1 ? 1u : e2 ? 2u : e3 ? 3u : 0u;
}
static inline __attribute__((always_inline)) void reverb_one(cr_fx_t *f, const vmode_t *v, uint32_t perm, float *l, float *r)
{
    float in = 0.5f * (*l + *r), d, y[8], fb[8], wl = 0.f, wr = 0.f;
    uint32_t i;
    /* the delays glide to their lengths (moving SIZE bends the tail, no clicks). Twisted P1: once a pass
     * moves none of them, the same pass would move none again (the same values in, the same values out) */
    if (!f->vsettled) {
        uint32_t moved = 0;
        for (i = 0; i < 8u; i++) {
            const float was = f->vlen[i];
            f->vlen[i] += (f->vlen_t[i] - f->vlen[i]) * 0.0005f;
            moved |= (uint32_t)(f->vlen[i] != was);
        }
        f->vsettled = moved == 0u;
    }
    /* input diffusion: 4 all-passes. Twisted P1: the loops of this function written out one step at a time,
     * each step's arithmetic as it was (the bloom modes' line loop stays a loop: its weights come from the index) */
    d = in;
#define DIFFUSE(I) do { \
        int16_t *buf = f->diff + (I) * CR_VDIFF; \
        float dz = (float)buf[(f->dw - DIFF_LEN[I]) & (CR_VDIFF - 1u)] * (1.f / 16384.f), g = f->vdiff, u = d + g * dz; \
        buf[f->dw] = (int16_t)(xclampf(u, -1.99f, 1.99f) * 16384.f); \
        d = dz - g * u; \
    } while (0)
    DIFFUSE(0); DIFFUSE(1); DIFFUSE(2); DIFFUSE(3);
#undef DIFFUSE
    f->dw = (f->dw + 1u) & (CR_VDIFF - 1u);
    /* the lines, read (modulated: the sweeps worked out every 8 samples) */
    if ((f->vtick++ & 7u) == 0u) {
        f->vmod_ph += f->vmod_inc * 8.f;
        if (f->vmod_ph >= 1.f)
            f->vmod_ph -= 1.f;
        for (i = 0; i < 8u; i++) {
            float ph = f->vmod_ph + (float)i * 0.125f;
            ph -= (float)(int32_t)ph;
            f->vmo[i] = f->vmod_d * (1.f + cr_sin_turn(ph));
        }
    }
#define TAP(I) y[I] = tap(f->line + (I) * CR_VLINE, CR_VLINE, f->vw, f->vlen[I] + f->vmo[I])
    TAP(0); TAP(1); TAP(2); TAP(3); TAP(4); TAP(5); TAP(6); TAP(7);
#undef TAP
    /* the feedback: rotations mixing the lines (DENSITY: their angle, 45 degrees all the way to a Hadamard), then
     * the mode's permutation: an orthogonal matrix, so the loop loses only what DECAY and the filters take */
    {
        float h[8], a, b2, c = f->vcos, sn = f->vsin;
        /* Twisted (OD-008): the copy into h and the mode's permutation written out, each value and product as the
         * loops formed it (h and fb stay arrays in memory: the loop below still indexes them) */
#define BF1(J) do { a = y[J]; b2 = y[(J) + 1]; h[J] = a * c + b2 * sn; h[(J) + 1] = b2 * c - a * sn; } while (0)
#define BF(J, ST) do { a = h[J]; b2 = h[(J) + (ST)]; h[J] = a * c + b2 * sn; h[(J) + (ST)] = b2 * c - a * sn; } while (0)
        BF1(0); BF1(2); BF1(4); BF1(6);                  /* the order the loops took */
        BF(0, 2); BF(1, 2); BF(4, 2); BF(5, 2);
        BF(0, 4); BF(1, 4); BF(2, 4); BF(3, 4);
#undef BF
#undef BF1
#define FB(I, S) fb[I] = h[S] * f->vgl[I]
        switch (perm) {
        case 1u: FB(0, 1); FB(1, 0); FB(2, 3); FB(3, 2); FB(4, 5); FB(5, 4); FB(6, 7); FB(7, 6); break;
        case 2u: FB(0, 0); FB(1, 1); FB(2, 2); FB(3, 3); FB(4, 4); FB(5, 5); FB(6, 6); FB(7, 7); break;
        case 3u: FB(0, 6); FB(1, 7); FB(2, 0); FB(3, 1); FB(4, 2); FB(5, 3); FB(6, 4); FB(7, 5); break;
        default:
            for (i = 0; i < 8u; i++)
                fb[i] = h[(uint32_t)v->src[i]] * f->vgl[i];
            break;
        }
#undef FB
    }
    if (v->bloom) {
        /* Twisted (OD-008): the bloom modes' line loop written out. The firmware's compiler fused the loop's
         * multiply-adds (loop filters, the input into lines 0-1, the weighted sums) and formed each weight
         * 0.4 + 0.15 i as one fused multiply-add; CR_FMA writes them so, so they stay so */
        static const float BW[8] = {CR_FMA(0.15f, 0.f, 0.4f), CR_FMA(0.15f, 1.f, 0.4f),
                                    CR_FMA(0.15f, 2.f, 0.4f), CR_FMA(0.15f, 3.f, 0.4f),
                                    CR_FMA(0.15f, 4.f, 0.4f), CR_FMA(0.15f, 5.f, 0.4f),
                                    CR_FMA(0.15f, 6.f, 0.4f), CR_FMA(0.15f, 7.f, 0.4f)};
#define BLINE(I) do { \
            float x = fb[I]; \
            f->vlpz[I] = CR_FMA(f->vlp, x - f->vlpz[I], f->vlpz[I]);              /* loop low pass */ \
            f->vhpz[I] = CR_FMA(f->vhp, f->vlpz[I] - f->vhpz[I], f->vhpz[I]);     /* loop high pass */ \
            x = f->vlpz[I] - f->vhpz[I]; \
            if ((I) < 2) \
                x = CR_FMA(d, 0.7f, x); \
            if (f->vsat[I])                                         /* the saturator holds the sustain modes */ \
                x = soft3(x * f->vdrive) * f->vdrive_r; \
            f->line[(I) * CR_VLINE + f->vw] = (int16_t)(xclampf(x, -1.99f, 1.99f) * 16384.f); \
            if ((I) & 1) wr = CR_FMA(y[I], BW[I], wr); else wl = CR_FMA(y[I], BW[I], wl); \
        } while (0)
        BLINE(0); BLINE(1); BLINE(2); BLINE(3); BLINE(4); BLINE(5); BLINE(6); BLINE(7);
#undef BLINE
    } else {
#define LINE(I) do { \
            float x = fb[I]; \
            f->vlpz[I] += f->vlp * (x - f->vlpz[I]); \
            f->vhpz[I] += f->vhp * (f->vlpz[I] - f->vhpz[I]); \
            x = f->vlpz[I] - f->vhpz[I]; \
            x += d * f->vgin[I];   /* a value, not a constant: the compiler may not fold it (the multiply-add must stay as it was) */ \
            if (f->vsat[I]) \
                x = soft3(x * f->vdrive) * f->vdrive_r; \
            f->line[(I) * CR_VLINE + f->vw] = (int16_t)(xclampf(x, -1.99f, 1.99f) * 16384.f); \
        } while (0)
        LINE(0); wl += y[0];
        LINE(1); wr += y[1];
        LINE(2); wl += -y[2];
        LINE(3); wr += -y[3];
        LINE(4); wl += y[4];
        LINE(5); wr += y[5];
        LINE(6); wl += -y[6];
        LINE(7); wr += -y[7];
#undef LINE
    }
    f->vw = (f->vw + 1u) & (CR_VLINE - 1u);
    wl *= f->vout_g;
    wr *= f->vout_g;
    *l += (wl - *l) * f->vmix;
    *r += (wr - *r) * f->vmix;
}

void cr_fx_reverb(cr_fx_t *f, float *l, float *r)
{
    if (f->vmix <= 0.f)
        return;
    f->vquiet = 0;                              /* Twisted (OD-007): not tracked here */
    reverb_one(f, &VM[f->vmode], perm_of(&VM[f->vmode]), l, r);
}

/* Twisted (OD-007): the reverb's silence, bit for bit. Once every line and diffuser holds only zeros (vquiet), with
 * an input of zeros (either sign) and the lines' lengths settled, every tap reads +0, the feedback is +0, the
 * diffusers pass a zero and write zeros, and both outputs come out +0. What still moves is exactly this: the loop
 * filters (falling towards zero), the lines' write values (zeros until a filter says otherwise), the pointers
 * and the modulation sweep. One sample of reverb_one in that state; returns the lines' write values ORed. */
static inline __attribute__((always_inline)) uint32_t reverb_silent_one(cr_fx_t *f)
{
    int16_t *w = f->line + f->vw;
    uint32_t nz = 0, i;
#pragma GCC unroll 1
    for (i = 0; i < 8u; i++) {                  /* each step as reverb_one's LINE takes it, with fb[i] = +0 */
        float x = f->vfb0;
        f->vlpz[i] += f->vlp * (x - f->vlpz[i]);
        f->vhpz[i] += f->vhp * (f->vlpz[i] - f->vhpz[i]);
        x = f->vlpz[i] - f->vhpz[i];
        if (f->vsat[i])
            x = soft3(x * f->vdrive) * f->vdrive_r;
        {
            const int16_t s = (int16_t)(xclampf(x, -1.99f, 1.99f) * 16384.f);
            w[i * CR_VLINE] = s;
            nz |= (uint16_t)s;
        }
    }
    f->vw = (f->vw + 1u) & (CR_VLINE - 1u);
    f->dw = (f->dw + 1u) & (CR_VDIFF - 1u);
    return nz;
}

/* OD-007: the OR of the m values of a ring of len (a power of two) from w on, read a pair at a time (a neighbour
 * read with them can only make the answer more cautious) */
static inline __attribute__((always_inline)) uint32_t ld32(const void *p)   /* a word, whatever its type */
{
    uint32_t v;
    __builtin_memcpy(&v, p, 4);
    return v;
}
static __attribute__((noinline)) uint32_t or16(const int16_t *buf, uint32_t len, uint32_t w, uint32_t m)
{
    uint32_t acc = 0, s = w, e = w + m, j;
    if (e > len) {
        for (j = 0; j < ((e - len + 1u) & ~1u); j += 2u)
            acc |= ld32(buf + j);
        e = len;
    }
    for (j = s & ~1u; j < ((e + 1u) & ~1u); j += 2u)
        acc |= ld32(buf + j);
    return acc;
}
#ifdef TW_RVB_COUNT
uint32_t tw_rvb_blocks, tw_rvb_silent;           /* the ARM bench's counts only (tools/perf/arm/crafty_bench.c) */
#endif
/* OD-007: the sweep's offsets from its phase, as reverb_one works them out (once a silent block: in flash) */
static __attribute__((noinline)) void reverb_vmo(cr_fx_t *f)
{
    uint32_t i;
    for (i = 0; i < 8u; i++) {
        float ph = f->vmod_ph + (float)i * 0.125f;
        ph -= (float)(int32_t)ph;
        f->vmo[i] = f->vmod_d * (1.f + cr_sin_turn(ph));
    }
}
/* Twisted (perf): a control block at a time (its settings do not change within one), each sample as above */
CR_HOT void cr_fx_reverb_block(cr_fx_t *f, float *l, float *r, uint32_t n)
{
    const vmode_t *v = &VM[f->vmode];
    uint32_t k = 0, zin = 0, i;
    if (f->vmix <= 0.f)
        return;
    {   /* OD-007: is the input all zeros (of either sign)? */
        for (i = 0; i < n; i++)
            zin |= ld32(&l[i]) | ld32(&r[i]);
        zin = (zin & 0x7FFFFFFFu) == 0u;
    }
#ifdef TW_RVB_COUNT
    tw_rvb_blocks++;
    tw_rvb_silent += zin && f->vsettled && f->vquiet >= CR_VLINE;
#endif
    if (zin && f->vsettled && f->vquiet >= CR_VLINE) {
        uint32_t swept = 0;
        while (k < n) {
            const uint32_t nz = reverb_silent_one(f);
            if ((f->vtick++ & 7u) == 0u) {     /* the sweep as reverb_one moves it; vmo below, from the last step */
                f->vmod_ph += f->vmod_inc * 8.f;
                if (f->vmod_ph >= 1.f)
                    f->vmod_ph -= 1.f;
                swept = 1u;
            }
            l[k] = 0.f;
            r[k] = 0.f;
            k++;
            if (nz) {                           /* a line holds something again: the rest as before */
                f->vquiet = 0;
                break;
            }
        }
        if (swept)
            reverb_vmo(f);
        if (k == n)
            return;
    }
    {
        const uint32_t vw0 = f->vw, dw0 = f->dw, m = n - k, perm = perm_of(v);
        for (; k < n; k++)
            reverb_one(f, v, perm, &l[k], &r[k]);
        if (zin) {                              /* OD-007: did this block write only zeros? */
            uint32_t any = 0;
            for (i = n - m; i < n; i++)         /* a sound out means a line holds one: no need to look */
                any |= ld32(&l[i]) | ld32(&r[i]);
            any &= 0x7FFFFFFFu;
            for (i = 0; i < 8u && !any; i++)
                any = or16(f->line + i * CR_VLINE, CR_VLINE, vw0, m);
            for (i = 0; i < 4u && !any; i++)
                any = or16(f->diff + i * CR_VDIFF, CR_VDIFF, dw0, m);
            f->vquiet = any ? 0u : (f->vquiet + m < CR_VLINE ? f->vquiet + m : CR_VLINE);
        } else {
            f->vquiet = 0;
        }
    }
}

static inline __attribute__((always_inline)) void ott_one(cr_fx_t *f, float *l, float *r)
{
    float b[2][3], peak[3], g[3];
    uint32_t c, k;
    for (c = 0; c < 2u; c++) {                                            /* three bands: < 120 Hz, mid, > 2.5 kHz */
        float x = c ? *r : *l, rest;
        f->ot_lo[c] += 0.0170f * (x - f->ot_lo[c]);
        rest = x - f->ot_lo[c];
        f->ot_hi[c] += 0.3005f * (rest - f->ot_hi[c]);
        b[c][0] = f->ot_lo[c];
        b[c][1] = f->ot_hi[c];
        b[c][2] = rest - f->ot_hi[c];
    }
    for (k = 0; k < 3u; k++) {
        float a = b[0][k] < 0.f ? -b[0][k] : b[0][k], a2 = b[1][k] < 0.f ? -b[1][k] : b[1][k], e;
        peak[k] = a > a2 ? a : a2;
        e = f->ot_env[k];
        e += (peak[k] > e ? 0.0075f : 0.00028f) * (peak[k] - e);         /* 3 ms attack, 80 ms release */
        f->ot_env[k] = e;
        /* towards -18 dB: quiet bands up (to x8), loud down (to x0.25), by DEPTH (every 8 samples) */
        if ((f->ot_tick & 7u) == 0u) {
            float t = 0.125f / (e + 1e-4f), gg = t > 8.f ? 8.f : t < 0.25f ? 0.25f : t;
            f->ot_g[k] = cr_exp2f(cr_log2f(gg) * 0.6f * f->ott);
        }
        g[k] = f->ot_g[k];
    }
    f->ot_tick++;
    *l = (b[0][0] * g[0] + b[0][1] * g[1] + b[0][2] * g[2] * 1.1f) * f->ot_mk * 0.6f + *l * (1.f - f->ott) * 0.4f;
    *r = (b[1][0] * g[0] + b[1][1] * g[1] + b[1][2] * g[2] * 1.1f) * f->ot_mk * 0.6f + *r * (1.f - f->ott) * 0.4f;
}

void cr_fx_ott(cr_fx_t *f, float *l, float *r)
{
    if (f->ott <= 0.f) {
        f->ot_tick = 0;
        return;
    }
    ott_one(f, l, r);
}

/* Twisted (perf): a control block at a time (its settings do not change within one), each sample as above */
CR_FX_BLOCK void cr_fx_ott_block(cr_fx_t *f, float *l, float *r, uint32_t n)
{
    uint32_t k;
    if (f->ott <= 0.f) {
        f->ot_tick = 0;
        return;
    }
    for (k = 0; k < n; k++)
        ott_one(f, &l[k], &r[k]);
}
