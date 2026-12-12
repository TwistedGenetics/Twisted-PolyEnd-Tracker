#pragma once
// Twisted (Phase 2, TWP-F03): CRAFTY Mutate. CRAFTY's values for the mutation engine (TwistedMutate.h), its safety
// rules, and the session the Mutate page keeps: the original snapshot, the results, undo, revert and keep.
//
// The session works on the part's effective patch (its PRESET with every knob applied, CraftyPatchModel.h), so the
// owner's edits are the starting point, and hands back knob values for the same PRESET: a mutated patch is always a
// patch the part can hold exactly (stepped values move only to choices, continuous values by offsets), PRESET itself
// never changes, and Revert gives back the snapshot's knobs bit for bit. The page applies a result in one batch
// (Patch::startBatchUpdate / finishBatchUpdate), never one value at a time while audio runs.

#include "CraftyPatchModel.h"
#include "TwistedMutate.h"
#ifndef TWISTED_HOST_TEST
#include "cr_section_macros.h"
#endif

extern "C" {
#include "crafty/cr_patch.h"
}

#include <cstring>

namespace polysynth::crafty_mutate
{
namespace
{
using namespace twisted::mutate;
using namespace polysynth::crafty_model;

// DC (TASK.md review: restrict DC-prone mutations). CRAFTY has no DC blocker. Its wavetables are DC-free (every bank,
// every position: |DC| <= 0.004), but its oscillator modifiers make DC from the wave they shape, by an amount that
// depends on that wave and on the modifier's amount (tools/crafty_library/dc_sweep.py: up to 0.37; even the folds
// reach 0.3 on an asymmetric wave). So a mutation leaves the modifiers' DC alone:
//   - it never changes a modifier's mode (OSC MOD MODE, B MODE) and never brings a modifier in from amount 0;
//   - an active modifier's amount only falls, and only where the DC rises with the amount (RING MOD, RISE/RUN,
//     SCRUNCH, MIN MOD, LO-FI PHASE, B RING WITH A); otherwise it stays;
//   - while a modifier is active, what it shapes stays: the waves, banks and mix, the unison (SPREAD), OSC B's
//     tuning, the depth, rate and shape of anything modulating them, and the filter's type and morph (a band-pass or
//     formant type can hide a modifier's DC that a low-pass lets through); the modulation routings stay and only
//     depths to destinations after the oscillators (cutoff, resonance, filter envelope, drive, chorus, phaser, sub)
//     move;
//   - no new modulation is routed to a modifier's amount;
//   - the sampler eras (ERA, CRUSH) never change: their quantising adds DC even without a modifier.
// Verified over every factory and library preset at 1 .. 100 % (mutate_dc.py).
enum
{
    OM_PM, OM_WSYNC, OM_RING, OM_TFOLD, OM_DEREZ, OM_ROR, OM_GLITCH, OM_WAMP, OM_FM, OM_HSYNC, OM_MIN, OM_SFOLD,
    OM_CRUSH, OM_SCRUNCH, OM_LOFI, OM_VOCAL
};
enum
{
    BM_FM, BM_PM, BM_SYNC, BM_RING, BM_FOLD
};
inline bool risingDc(int om) { return om == OM_RING || om == OM_ROR || om == OM_SCRUNCH || om == OM_MIN || om == OM_LOFI; }
inline bool dcSensitiveDest(int d) { return d == CR_D_W1 || d == CR_D_W2 || d == CR_D_MIX; }
inline bool modifierDest(int d) { return d == CR_D_OMAMT || d == CR_D_BAMT; }
inline bool postOscDest(int d) // after the oscillators: cannot change a modifier's DC
{
    return d == CR_D_CUT || d == CR_D_RES || d == CR_D_FEGAMT || d == CR_D_DIST || d == CR_D_CHMIX || d == CR_D_PHMIX ||
           d == CR_D_SUBLVL;
}

// the choice lists the mutation may pick from (canonical values: a part can hold them exactly)
struct Choices
{
    uint8_t bank1[8], bank2[9], octave[5], lshape[5], lmode[3], onoff[2], ftype[12], vmode[6],
      era[6], suboct[2], subwave[3], arprate[6], dest[CR_NSRC][CR_ND];
    uint8_t nDest[CR_NSRC];
};

// destinations a mutation may route a source to: what shapes the sound, not the pitch, the level, the arp, the banks
// (a bank change under modulation rebuilds wavetables), the reverb mode, another source's own depth or a modifier's
// amount (DC, above)
constexpr uint8_t kSafeDest[] = { CR_D_W1, CR_D_W2, CR_D_MIX, CR_D_L1RATE, CR_D_L2RATE, CR_D_CUT, CR_D_RES,
                                  CR_D_MORPH, CR_D_FEGAMT, CR_D_DIST, CR_D_SPREAD, CR_D_CHMIX, CR_D_PHMIX, CR_D_SUBLVL };

// Twisted: the tables live in external RAM, not fast RAM (DTC); they are filled on first use (main loop only)
#ifdef TWISTED_HOST_TEST
#define TW_MUTATE_TABLE
#else
#define TW_MUTATE_TABLE __NOINIT(EXTERNAL_RAM)
#endif

inline const Choices& choices()
{
    TW_MUTATE_TABLE static Choices c = []
    {
        Choices x{};
        for (int i = 0; i < 8; i++)
            x.bank1[i] = static_cast<uint8_t>(choiceValue(CR_W1BANK, i)); // factory banks only: user banks may be empty
        for (int i = 0; i < 9; i++)
            x.bank2[i] = static_cast<uint8_t>(choiceValue(CR_W2BANK, i));
        for (int i = 0; i < 5; i++)
            x.octave[i] = static_cast<uint8_t>(choiceValue(CR_OCT, i)); // -2 .. +2
        for (int i = 0; i < 5; i++)
            x.lshape[i] = static_cast<uint8_t>(choiceValue(CR_L1SHAPE, i));
        for (int i = 0; i < 3; i++)
            x.lmode[i] = static_cast<uint8_t>(choiceValue(CR_L1MODE, i));
        for (int i = 0; i < 2; i++)
            x.onoff[i] = static_cast<uint8_t>(choiceValue(CR_L1SYNC, i));
        for (int i = 0; i < 12; i++)
            x.ftype[i] = static_cast<uint8_t>(choiceValue(CR_FTYPE, i));
        for (int i = 0; i < 6; i++)
            x.vmode[i] = static_cast<uint8_t>(choiceValue(CR_VMODE, i));
        for (int i = 0; i < 2; i++)
            x.suboct[i] = static_cast<uint8_t>(choiceValue(CR_SUBOCT, i));
        for (int i = 0; i < 3; i++)
            x.subwave[i] = static_cast<uint8_t>(choiceValue(CR_SUBWAVE, i));
        for (int i = 0; i < 6; i++)
            x.arprate[i] = static_cast<uint8_t>(choiceValue(CR_ARPRATE, i));
        for (int s = 0; s < CR_NSRC; s++)
        {
            x.dest[s][x.nDest[s]++] = CR_D_NONE;
            for (uint8_t d : kSafeDest)
                if (cr_dest_ok(static_cast<uint32_t>(s), d))
                    x.dest[s][x.nDest[s]++] = d;
        }
        return x;
    }();
    return c;
}

// CRAFTY's table: group, kind, range, largest step, weight, choices, gate (off when the gate value is in [lo, hi])
inline const ParamDef* defs()
{
    TW_MUTATE_TABLE static ParamDef t[CR_NP];
    static bool made = false;
    if (made)
        return t;
    std::memset(static_cast<void*>(t), 0, sizeof t); // as a zero-initialised table (external RAM is not cleared)
    const Choices& c = choices();
    auto cont = [](uint32_t g, uint8_t lo, uint8_t hi, uint8_t step, uint8_t w, int8_t gate = -1, uint8_t gLo = 0,
                   uint8_t gHi = 0)
    { return ParamDef{ g, Kind::kContinuous, lo, hi, step, w, nullptr, 0, gate, gLo, gHi }; };
    auto pick = [](uint32_t g, const uint8_t* ch, uint8_t n, uint8_t w, int8_t gate = -1, uint8_t gLo = 0,
                   uint8_t gHi = 0) { return ParamDef{ g, Kind::kChoice, 0, 127, 0, w, ch, n, gate, gLo, gHi }; };
    const int8_t off = -1;
    // oscillators and wavetables
    t[CR_W1POS] = cont(kOscillators, 0, 127, 48, 70);
    t[CR_W2POS] = cont(kOscillators, 0, 127, 48, 70);
    t[CR_MIX] = cont(kOscillators, 0, 127, 40, 60);
    t[CR_OMAMT] = cont(kOscillators, 0, 100, 36, 50);
    t[CR_SPREAD] = cont(kOscillators, 0, 63, 20, 40);            // unison only: chords are pitch (constrain)
    t[CR_W1BANK] = pick(kOscillators, c.bank1, 8, 25);
    t[CR_W2BANK] = pick(kOscillators, c.bank2, 9, 25);
    t[CR_OMMODE] = cont(kNever, 0, 127, 0, 0);                              // DC: modes never change
    t[CR_BMODE] = cont(kNever, 0, 127, 0, 0);
    t[CR_BAMT] = cont(kOscillators, 0, 100, 36, 40);
    t[CR_SUBLVL] = cont(kOscillators, 0, 100, 30, 40);
    t[CR_SUBOCT] = pick(kOscillators, c.suboct, 2, 20, CR_SUBLVL, 0, 0);
    t[CR_SUBWAVE] = pick(kOscillators, c.subwave, 3, 20, CR_SUBLVL, 0, 0);
    // pitch and tuning
    t[CR_TUNE] = cont(kPitch, 32, 96, 16, 40);
    t[CR_FINE] = cont(kPitch, 48, 80, 10, 40);
    t[CR_OCT] = pick(kPitch, c.octave, 5, 20);
    t[CR_GLIDE] = cont(kPitch, 40, 88, 12, 30);
    // filter
    t[CR_CUT] = cont(kFilter, 8, 127, 30, 90);
    t[CR_RES] = cont(kFilter, 0, 100, 30, 70);
    t[CR_MORPH] = cont(kFilter, 0, 127, 30, 35);
    t[CR_FTYPE] = pick(kFilter, c.ftype, 12, 30);
    // filter envelope
    t[CR_FEGAMT] = cont(kFilterEnv, 0, 127, 24, 70);
    t[CR_FA] = cont(kFilterEnv, 0, 80, 20, 50, CR_FEGAMT, 64, 64);
    t[CR_FD] = cont(kFilterEnv, 0, 100, 20, 60, CR_FEGAMT, 64, 64);
    t[CR_FS] = cont(kFilterEnv, 0, 127, 40, 50, CR_FEGAMT, 64, 64);
    t[CR_FR] = cont(kFilterEnv, 0, 100, 20, 40, CR_FEGAMT, 64, 64);
    // amplifier envelope (its amount and the volume are the gain: never)
    t[CR_AA] = cont(kAmpEnv, 0, 72, 16, 50);
    t[CR_AD] = cont(kAmpEnv, 0, 104, 20, 60);
    t[CR_AS] = cont(kAmpEnv, 0, 127, 40, 50);
    t[CR_AR] = cont(kAmpEnv, 0, 104, 20, 60);
    t[CR_AEGAMT] = cont(kNever, 0, 127, 0, 0);
    t[CR_VOL] = cont(kNever, 0, 127, 0, 0);
    // LFOs and the modulation envelope (each only while it goes somewhere)
    t[CR_L1RATE] = cont(kLfoMod, 0, 127, 24, 60, CR_DST0 + CR_S_LFO1, 0, 0);
    t[CR_L1SHAPE] = pick(kLfoMod, c.lshape, 5, 40, CR_DST0 + CR_S_LFO1, 0, 0);
    t[CR_L1MODE] = pick(kLfoMod, c.lmode, 3, 20, CR_DST0 + CR_S_LFO1, 0, 0);
    t[CR_L1SYNC] = pick(kLfoMod, c.onoff, 2, 10, CR_DST0 + CR_S_LFO1, 0, 0);
    t[CR_L2RATE] = cont(kLfoMod, 0, 127, 24, 60, CR_DST0 + CR_S_LFO2, 0, 0);
    t[CR_L2SHAPE] = pick(kLfoMod, c.lshape, 5, 40, CR_DST0 + CR_S_LFO2, 0, 0);
    t[CR_L2MODE] = pick(kLfoMod, c.lmode, 3, 20, CR_DST0 + CR_S_LFO2, 0, 0);
    t[CR_L2SYNC] = pick(kLfoMod, c.onoff, 2, 10, CR_DST0 + CR_S_LFO2, 0, 0);
    t[CR_MA] = cont(kLfoMod, 0, 80, 16, 40, CR_DST0 + CR_S_MEG, 0, 0);
    t[CR_MD] = cont(kLfoMod, 0, 100, 20, 50, CR_DST0 + CR_S_MEG, 0, 0);
    t[CR_MS] = cont(kLfoMod, 0, 127, 40, 40, CR_DST0 + CR_S_MEG, 0, 0);
    t[CR_MR] = cont(kLfoMod, 0, 100, 20, 30, CR_DST0 + CR_S_MEG, 0, 0);
    // the modulation matrix: depths (bipolar round 64) and destinations
    for (int s = 0; s < CR_NSRC; s++)
    {
        t[CR_DEP0 + s] = cont(kMatrix, 24, 104, 16, 50, static_cast<int8_t>(CR_DST0 + s), 0, 0);
        t[CR_DST0 + s] = pick(kMatrix, c.dest[s], c.nDest[s], s <= CR_S_MEG ? 30 : 15);
    }
    // distortion and character
    t[CR_DIST] = cont(kDrive, 0, 100, 30, 60);
    t[CR_OTT] = cont(kDrive, 0, 90, 30, 40);
    t[CR_ERA] = cont(kNever, 0, 127, 0, 0);    // DC: the sampler eras' quantising adds DC (up to 0.08 measured)
    t[CR_CRUSH] = cont(kNever, 0, 127, 0, 0);
    // effects
    t[CR_DMIX] = cont(kEffects, 0, 70, 20, 40);
    t[CR_DTIME] = cont(kEffects, 40, 120, 16, 30, CR_DMIX, 0, 0);
    t[CR_DFB] = cont(kEffects, 0, 90, 20, 30, CR_DMIX, 0, 0);
    t[CR_DSYNC] = pick(kEffects, c.onoff, 2, 10, CR_DMIX, 0, 0);
    t[CR_VMIX] = cont(kEffects, 0, 70, 20, 40);
    t[CR_VMODE] = pick(kEffects, c.vmode, 6, 25, CR_VMIX, 0, 0);
    t[CR_VSIZE] = cont(kEffects, 0, 127, 24, 30, CR_VMIX, 0, 0);
    t[CR_VDECAY] = cont(kEffects, 0, 110, 20, 30, CR_VMIX, 0, 0);
    t[CR_VWARP] = cont(kEffects, 0, 127, 24, 20, CR_VMIX, 0, 0);
    t[CR_VDENS] = cont(kEffects, 0, 127, 24, 20, CR_VMIX, 0, 0);
    t[CR_VMOD] = cont(kEffects, 0, 127, 24, 20, CR_VMIX, 0, 0);
    t[CR_CHMIX] = cont(kEffects, 0, 80, 24, 40);
    t[CR_CHRATE] = cont(kEffects, 0, 127, 24, 30, CR_CHMIX, 0, 0);
    t[CR_PHMIX] = cont(kEffects, 0, 80, 24, 40);
    t[CR_PHRATE] = cont(kEffects, 0, 127, 24, 30, CR_PHMIX, 0, 0);
    // the arpeggiator
    t[CR_ARP] = pick(kArp, c.onoff, 2, 15);
    t[CR_TEMPO] = cont(kArp, 20, 60, 8, 20, CR_ARP, 0, 63);
    t[CR_ARPRATE] = pick(kArp, c.arprate, 6, 30, CR_ARP, 0, 63);
    (void)off;
    made = true;
    return t;
}

// CRAFTY's own rules, after the moves: what the table alone cannot say
inline void constrain(const uint8_t* in, uint8_t* out)
{
    // SPREAD: a chord (64 and up) is pitch content: a chord stays as it is, unison never turns into a chord
    if (in[CR_SPREAD] >= 64 || out[CR_SPREAD] >= 64)
        out[CR_SPREAD] = in[CR_SPREAD];
    // a destination must suit its source (an LFO does not modulate itself)
    for (int s = 0; s < CR_NSRC; s++)
        if (!cr_dest_ok(static_cast<uint32_t>(s), out[CR_DST0 + s]))
            out[CR_DST0 + s] = in[CR_DST0 + s];
    // DC (see above): the modifiers' amounts, and what an active modifier shapes
    const int om = static_cast<int>(cr_om_of(in[CR_OMMODE]));
    if (in[CR_OMAMT] == 0 || !risingDc(om) || out[CR_OMAMT] > in[CR_OMAMT])
        out[CR_OMAMT] = in[CR_OMAMT];
    const int bm = static_cast<int>(cr_band(in[CR_BMODE], 5));
    if (in[CR_BAMT] == 0 || bm != BM_RING || out[CR_BAMT] > in[CR_BAMT])
        out[CR_BAMT] = in[CR_BAMT];
    bool active = in[CR_OMAMT] > 0 || in[CR_BAMT] > 0;
    for (int s = 0; s < CR_NSRC; s++)
        active = active || (modifierDest(in[CR_DST0 + s]) && in[CR_DEP0 + s] != 64);
    for (int s = 0; s < CR_NSRC; s++)
    {
        const int d = in[CR_DST0 + s];
        if (modifierDest(out[CR_DST0 + s]) || active)
            out[CR_DST0 + s] = static_cast<uint8_t>(d); // with a modifier active, the routings stay
        if (modifierDest(d) || (active && !postOscDest(d)))
            out[CR_DEP0 + s] = in[CR_DEP0 + s];         // and only depths after the oscillators move
    }
    if (active)
    {
        for (int id : { CR_W1POS, CR_W2POS, CR_W1BANK, CR_W2BANK, CR_MIX, CR_SPREAD, CR_TUNE, CR_FINE, CR_FTYPE, CR_MORPH })
            out[id] = in[id];
        // a source shaping the modifier's input keeps its timing too
        static const int lfo1[] = { CR_L1RATE, CR_L1SHAPE, CR_L1MODE, CR_L1SYNC };
        static const int lfo2[] = { CR_L2RATE, CR_L2SHAPE, CR_L2MODE, CR_L2SYNC };
        static const int meg[] = { CR_MA, CR_MD, CR_MS, CR_MR };
        const int* timing[3] = { lfo1, lfo2, meg };
        for (int s = 0; s < 3; s++)
        {
            const int d = in[CR_DST0 + s];
            if (modifierDest(d) || dcSensitiveDest(d))
                for (int k = 0; k < 4; k++)
                    out[timing[s][k]] = in[timing[s][k]];
        }
    }
    // gain: distortion and OTT together are kept from both going hard
    if (out[CR_DIST] > 80 && out[CR_OTT] > 70 && (out[CR_DIST] > in[CR_DIST] || out[CR_OTT] > in[CR_OTT]))
        out[CR_OTT] = in[CR_OTT] > 70 ? in[CR_OTT] : 70;
}

// the session the Mutate page keeps, on one part
class Session
{
  public:
    static constexpr int kHistory = 16;

    // start (or start again) from the part as it is now: its preset and knobs
    // (seed: the same seed gives the same results; the firmware gives the timer, so each session differs)
    void begin(const cr_patch_t& presetPatch, const float* knobs, uint32_t seed0 = 0x5EED0000u)
    {
        preset = presetPatch;
        std::memcpy(original, knobs, sizeof original);
        std::memcpy(current, knobs, sizeof current);
        depth = 0;
        seed = seed0;
        startDcKnown = false;
    }

    // a new result: from the original (or, cumulative, from the current result). Returns the knobs to apply.
    const float* mutate(int amount, uint32_t groups, bool cumulative)
    {
        float k[CR_NP];
        cr_patch_t r;
        draw(amount, groups, cumulative, k, r);
        return take(k);
    }

    // Twisted (review of f6e931a): Mutate never makes DC worse. A result is taken only if its DC (CraftyDc.h, `dcOf`:
    // false when it cannot be measured) is at most the larger of the starting point's and kDcLimit, the preset
    // library's own limit; a refused result is followed by the next draw, up to kDcTries, and then nothing changes.
    // The starting point's DC is measured once (again after Keep).
    static constexpr float kDcLimit = 0.02f;
    static constexpr int kDcTries = 4;
    enum class Guarded
    {
        kTaken,     // knobs() is the new result
        kRefused,   // every draw would have raised the DC: nothing changed
        kUnmeasured // the DC could not be measured: nothing changed
    };
    template <class DcOf> Guarded mutateGuarded(int amount, uint32_t groups, bool cumulative, DcOf&& dcOf)
    {
        if (amount <= 0) // 0 %: no value moves, nothing to measure
        {
            mutate(amount, groups, cumulative);
            return Guarded::kTaken;
        }
        if (!startDcKnown)
        {
            cr_patch_t s;
            effectivePatch(preset, original, s);
            if (!dcOf(s, startDc))
                return Guarded::kUnmeasured;
            startDcKnown = true;
        }
        const float allowed = startDc < 0.0f ? -startDc : startDc;
        const float limit = allowed > kDcLimit ? allowed : kDcLimit;
        for (int t = 0; t < kDcTries; t++)
        {
            float k[CR_NP];
            cr_patch_t r;
            draw(amount, groups, cumulative, k, r);
            float dc = 0.0f;
            if (!dcOf(r, dc))
                return Guarded::kUnmeasured;
            if ((dc < 0.0f ? -dc : dc) > limit)
                continue;
            take(k);
            lastDc = dc;
            return Guarded::kTaken;
        }
        return Guarded::kRefused;
    }
    float startingDc() const { return startDcKnown ? startDc : 0.0f; } // for the tests
    float resultDc() const { return lastDc; }                         // the last taken result's (for the tests)

    // the next draw, not taken yet: its knobs (for the same PRESET) and the patch they make
    void draw(int amount, uint32_t groups, bool cumulative, float* knobs, cr_patch_t& result)
    {
        const float* base = cumulative ? current : original;
        effectivePatch(preset, base, result);
        cr_patch_t from = result;
        seed = seed * 1664525u + 1013904223u;
        twisted::mutate::mutate(defs(), CR_NP, from.p, result.p, groups, amount, seed, constrain);
        for (int id = 0; id < CR_NP; id++)
        {
            float k;
            knobs[id] = base[id]; // unchanged: its knob stays exactly as it was
            if (result.p[id] != from.p[id] && knobFor(id, preset.p[id], result.p[id], k))
                knobs[id] = k;
        }
    }
    // take `knobs` (from draw) as the new result
    const float* take(const float* knobs)
    {
        push();
        std::memcpy(current, knobs, sizeof current);
        return current;
    }
    const float* revert()       // the snapshot, exactly
    {
        push();
        std::memcpy(current, original, sizeof current);
        return current;
    }
    const float* undo()         // the result before the last action
    {
        if (depth > 0)
            std::memcpy(current, history[--depth], sizeof current);
        return current;
    }
    void keep() // the result becomes the new starting point (its DC is measured at the next guarded Mutate)
    {
        std::memcpy(original, current, sizeof original);
        startDcKnown = false;
    }
    void effective(cr_patch_t& out) const { effectivePatch(preset, current, out); } // for Save As
    const float* knobs() const { return current; }
    const float* snapshot() const { return original; }

  private:
    void push()
    {
        if (depth == kHistory)
        {
            std::memmove(history[0], history[1], sizeof(history[0]) * (kHistory - 1));
            depth--;
        }
        std::memcpy(history[depth++], current, sizeof current);
    }
    cr_patch_t preset{};
    float original[CR_NP]{}, current[CR_NP]{};
    float history[kHistory][CR_NP]{};
    int depth = 0;
    uint32_t seed = 0;
    bool startDcKnown = false;
    float startDc = 0.0f, lastDc = 0.0f;
};

} // namespace
} // namespace polysynth::crafty_mutate
