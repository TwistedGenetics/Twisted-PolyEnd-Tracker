// Twisted (Phase 2, TWP-F04): SUB2 - the redesigned mono bass, a separate engine appended after DX7. Classic SUB
// (SubSynthVoice.cpp) is unchanged, so every project that uses it sounds as before.
//
// One master phase drives two layers:
//   SUB LAYER   sine / triangle / square, 0 / -1 / -2 octaves, with EVEN and ODD harmonics (Chebyshev T2 and T3 of the
//               sine: exactly the 2nd and 3rd harmonic, nothing above them) -> amp envelope -> output.
//               No filter and no drive: the low end is clean by construction, no crossover takes it out again.
//   UPPER LAYER saw, pulse (PW, PWM), triangle, noise, at the note or an octave up -> SPLIT high-pass (2 x 12 dB,
//               40-300 Hz, or off) -> the ladder low-pass with its envelope -> drive (Soft, Warm, Hard, Fold, Rect;
//               ADAA1 on Hard and Fold) before the VCA (or after it: Drive Position) -> crush -> tone -> DC blocker.
// Pitch: transpose, glide (Off / Auto / On), a pitch envelope (+-48 st, 1-500 ms); the oscillators' increment moves
// smoothly across each 32-sample control tick. Phase: Free / Every Note / From Silence, from START PHASE. A new note on
// a sounding voice that needs a fresh start (Retrigger Hard, or a phase reset) first ramps the level to zero over
// 1.45 ms, so neither clicks. Punch: a short lift on the amp envelope; Click: a 0.73 ms attack from 90 degrees.
// No noise floor: the ladder is seeded once at each fresh start, which is enough for it to self-oscillate.

#include "TwistedVoiceTimer.h"
#include "config.h"
#ifdef FEATURE_SYNTH

#include "Sub2SynthVoice.h"
#include "TwistedPresetVoice.h"

#include <array>
#include <cstdio>

namespace polysynth
{
namespace
{
using namespace twisted;
using namespace twisted::dsp;

enum : int
{
    S2_SWAVE, S2_SOCT, S2_SLEVEL, S2_EVEN, S2_ODD,
    S2_SAW, S2_PULSE, S2_PW, S2_PWM, S2_PWMR, S2_TRI, S2_NOISE, S2_UOCT,
    S2_PENV, S2_PDEC, S2_PHRST, S2_PHASE, S2_GLIDE, S2_PORTA, S2_LEGATO, S2_TRANS,
    S2_PUNCH, S2_PTIME, S2_CLICK, S2_RETRIG,
    S2_SPLIT, S2_CUT, S2_RES, S2_ENV, S2_KEY, S2_ACC,
    S2_FA, S2_FD, S2_FS, S2_FR,
    S2_DRIVE, S2_DTYPE, S2_DPOS, S2_CRUSH, S2_TONE,
    S2_ATK, S2_DEC, S2_SUS, S2_REL, S2_VCA, S2_VEL, S2_LEVEL,
    S2_LSHAPE, S2_LRATE, S2_LDEPTH, S2_LKEY,
    S2_COUNT
};

enum class Sub2ParamId : int
{
    kPreset = 0,
    kSubWave, kSubOct, kSubLevel, kEven, kOdd,
    kSaw, kPulse, kPw, kPwm, kPwmRate, kTri, kNoise, kUpperOct,
    kPitchEnv, kPitchDecay, kPhaseReset, kStartPhase, kGlide, kPorta, kLegato, kTrans,
    kPunch, kPunchTime, kClick, kRetrig,
    kSplit, kCut, kRes, kEnv, kKey, kAccent,
    kFiltAtk, kFiltDec, kFiltSus, kFiltRel,
    kDrive, kDriveType, kDrivePos, kCrush, kTone,
    kAtk, kDec, kSus, kRel, kVca, kVelocity, kLevel,
    kLfoShape, kLfoRate, kLfoDepth, kLfoKey,
};
static_assert(static_cast<int>(Sub2ParamId::kLfoKey) == S2_COUNT, "one parameter per value");

constexpr const char* kNames[S2_COUNT] = {
    "Sub Wave", "Sub Octave", "Sub Level", "Even", "Odd",
    "Saw", "Pulse", "Pulse Width", "PWM", "PWM Rate", "Triangle", "Noise", "Upper Octave",
    "Pitch Env", "Pitch Decay", "Phase Reset", "Start Phase", "Glide", "Portamento", "Legato", "Transpose",
    "Punch", "Punch Time", "Click", "Retrigger",
    "Split", "Cutoff", "Resonance", "Env Amount", "Key Track", "Accent",
    "Filter Attack", "Filter Decay", "Filter Sustain", "Filter Release",
    "Drive", "Drive Type", "Drive Position", "Crush", "Tone",
    "Attack", "Decay", "Sustain", "Release", "VCA", "Velocity", "Level",
    "LFO Shape", "LFO Rate", "LFO > Cutoff", "LFO Key Reset",
};
//                                  SWV SOC SLV EVN ODD  SAW PUL PW PWM PWR TRI NOI UOC  PEN PDE PHR PHA GLI POR LEG TRN
constexpr int kMin[S2_COUNT] = { 0, 0, 0, 0, 0,  0, 0, 0, 0, 0, 0, 0, 0,  -48, 0, 0, 0, 0, 0, 0, -36,
                                 0, 0, 0, 0,  0, 0, 0, -64, 0, 0,  0, 0, 0, 0,  0, 0, 0, 0, 0,
                                 0, 0, 0, 0, 0, 0, 0,  0, 0, -64, 0 };
constexpr int kMax[S2_COUNT] = { 2, 2, 127, 127, 127,  127, 127, 127, 127, 127, 127, 127, 1,  48, 127, 2, 127, 127, 2, 1, 36,
                                 127, 127, 1, 1,  127, 127, 127, 63, 127, 127,  127, 127, 127, 127,  127, 4, 1, 127, 127,
                                 127, 127, 127, 127, 1, 127, 127,  5, 127, 63, 1 };

#include "Sub2Presets.inc" // kPresets: the factory sounds (tools/sub2_presets)

class Sub2SynthVoice : public PresetVoice<Sub2SynthVoice, Sub2ParamId>
{
  public:
    static constexpr int kValues = S2_COUNT;
    static const char* valueName(int k) { return kNames[k]; }
    static int valueMin(int k) { return kMin[k]; }
    static int valueMax(int k) { return kMax[k]; }
    static int presetCount() { return static_cast<int>(kPresets.size()); }
    static const char* presetName(int i) { return kPresets[i].name; }
    static int presetValue(int i, int k) { return kPresets[i].v[k]; }
    static std::string valueText(int k, int v)
    {
        static const char* const kWaves[3] = { "Sine", "Triangle", "Square" };
        static const char* const kSubOct[3] = { "0 Oct", "-1 Oct", "-2 Oct" };
        static const char* const kTypes[5] = { "Soft", "Warm", "Hard", "Fold", "Rect" };
        static const char* const kPorta[3] = { "Off", "Auto", "On" };
        static const char* const kReset[3] = { "Free", "Every Note", "From Silence" };
        static const char* const kShapes[6] = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "S&H" };
        switch (k)
        {
            case S2_SWAVE: return kWaves[std::clamp(v, 0, 2)];
            case S2_SOCT: return kSubOct[std::clamp(v, 0, 2)];
            case S2_UOCT: return v ? "+1 Oct" : "0 Oct";
            case S2_PHRST: return kReset[std::clamp(v, 0, 2)];
            case S2_PHASE: return intText(v * 360 / 128) + " deg";
            case S2_PORTA: return kPorta[std::clamp(v, 0, 2)];
            case S2_LEGATO:
            case S2_CLICK:
            case S2_LKEY: return v ? "On" : "Off";
            case S2_RETRIG: return v ? "Hard" : "Smooth";
            case S2_DTYPE: return kTypes[std::clamp(v, 0, 4)];
            case S2_DPOS: return v ? "Post VCA" : "Pre VCA";
            case S2_VCA: return v ? "Gate" : "Envelope";
            case S2_LSHAPE: return kShapes[std::clamp(v, 0, 5)];
            case S2_PW: return intText(50 - v * 45 / 127) + " %";
            case S2_CUT: return hzText(cutoffHz(static_cast<float>(v)));
            case S2_PENV: return intText(v, true) + " st";
            case S2_TRANS: return intText(v + 24, true) + " st"; // as SUB: 0 plays the note entered (presets sit 2 octaves down)
            case S2_PDEC: return msText2(pitchDecayMs(v));
            case S2_PTIME: return msText2(punchMs(v));
            case S2_ATK:
            case S2_DEC:
            case S2_REL:
            case S2_FA:
            case S2_FD:
            case S2_FR: return msText(v);
            case S2_GLIDE: return v ? msText(v) : "Off";
            case S2_CRUSH: return v ? intText(v * 100 / 127) + " %" : "Off";
            case S2_SPLIT: return v ? intText(static_cast<int>(splitHz(v))) + " Hz" : "Off";
            case S2_PWMR:
            case S2_LRATE:
            {
                char b[16];
                snprintf(b, sizeof(b), "%.2f Hz", static_cast<double>(lfoHz(v)));
                return b;
            }
            case S2_ENV:
            case S2_LDEPTH: return intText(v, true);
            default: return intText(v * 100 / 127) + " %";
        }
    }

    Sub2SynthVoice()
    {
        playMode = PlayMode::kLegato;
        recompute();
    }

    void onValuesChanged() {}

    bool isActive() final { return active || ampNow > 0.0f || ampNext > 0.0f; }

    void onNoteOn(const InstrumentVoiceContext&, note_t note, float velocity, bool isLegatoStep) final
    {
        vel = velocity;
        acc = velocity > 100.0f / 127.0f; // a loud note is an accent
        noteNum = static_cast<int>(note);
        target = static_cast<float>(note) + static_cast<float>(p[S2_TRANS]);
        const bool legatoStep = isLegatoStep && gate && active && stage && p[S2_LEGATO];
        const bool glide = p[S2_GLIDE] && (p[S2_PORTA] == 2 || (p[S2_PORTA] == 1 && isLegatoStep && gate));
        if (!glide || !active)
            pitch = target;
        if (p[S2_LKEY])
        {
            lfoPh = 0.0f;
            lfoHold = randBipolar();
        }
        if (legatoStep)
        {
            gate = true; // legato: no new attack, the pitch glides or steps
            return;
        }
        gate = true;
        const bool sounding = active || ampNext > 0.0f;
        if (!sounding)
        {
            freshStart(true);
            return;
        }
        // a sounding voice: a fresh start (phase reset, or Retrigger Hard) waits one tick for the level to reach zero
        if (p[S2_PHRST] == 1 || p[S2_RETRIG] == 1)
        {
            pending = true;
            fadeLeft = kFadeTicks;
            return;
        }
        stage = fstage = 1; // Smooth (as SUB): the envelopes rise again from where they are
        penv = 1.0f;
        punchEnv = 1.0f;
    }

    void onNoteOff(const InstrumentVoiceContext&, note_t) final
    {
        gate = false;
        if (stage)
            stage = 3;
        if (fstage)
            fstage = 3;
    }

    void renderVoiceAudio(const InstrumentVoiceContext&,
                          [[maybe_unused]] std::optional<AudioBufferStereoRef> inputBuffer,
                          AudioBufferStereoRef outputBuffer,
                          std::span<AudioBufferRef>) final
    {
        TW_VOICE_TIMER(InstrumentTypeId::kSub2Synth); // Twisted: developer builds only
        auto out = outputBuffer[0];
        if (!isActive() && !pending)
        {
            std::fill(out.begin(), out.end(), 0.0f);
            return;
        }
        size_t i = 0;
        while (i < out.size())
        {
            if (ctl == 0)
            {
                control();
                ctl = kCtl;
            }
            const size_t len = std::min<size_t>(out.size() - i, static_cast<size_t>(ctl));
            if (!active && ampNow <= 0.0f && ampNext <= 0.0f)
                std::fill(out.begin() + i, out.begin() + i + len, 0.0f);
            else
                renderBlock(&out[i], static_cast<int>(len));
            ctl -= static_cast<int>(len);
            i += len;
        }
    }

    static void createMetadata(const Patch& patch, Patch::Metadata& metadata);

  private:
    static constexpr int kCtl = 32;
    static constexpr float kSubGain = 1.0f;    // a full sine sub (Sub Level 127), Level 100: -6 dBFS
    static constexpr float kUpperGain = 0.8f;  // the upper layer, as SUB's chain
    static constexpr int kFadeTicks = 2; // a fresh start on a sounding voice: the level falls to zero over 1.45 ms first
    bool gate = false, active = false, acc = false, pending = false;
    int fadeLeft = 0;
    float accS = 0.0f, velS = 1.0f, vel = 1.0f;
    int noteNum = 60;
    float pitch = 48.0f, target = 48.0f;
    uint8_t stage = 0, fstage = 0;
    float env = 0.0f, fenv = 0.0f, gamp = 0.0f, penv = 0.0f, punchEnv = 0.0f;
    float ampNow = 0.0f, ampNext = 0.0f;
    float incNow = 0.0f, incNext = 0.0f; // the master phase's increment, across the tick
    int ctl = 0;
    float mph = 0.0f, pwPh = 0.0f;
    float lfoPh = 0.0f, lfoHold = 0.0f, lfoVal = 0.0f;
    Ladder ladder;
    float hp1[2] = {}, hp2[2] = {};     // the split's two high-pass stages
    float tone = 0.0f, hold = 0.0f, crPh = 0.0f, rectDc = 0.0f, dcX = 0.0f, dcY = 0.0f;
    float adaaX = 0.0f, adaaF = 0.0f;   // ADAA1: the previous drive input and its antiderivative
    int adaaType = -1;
    uint32_t rng = 0x5B25B2u;
    // per tick
    float pw = 0.5f, comp = 1.0f;
    float hpG = 0.0f, hpD = 1.0f;

    static float pitchDecayMs(int v) { return std::pow(500.0f, static_cast<float>(v) / 127.0f); } // 1 .. 500 ms
    static float punchMs(int v) { return 2.0f + 38.0f * static_cast<float>(v) / 127.0f; }         // 2 .. 40 ms
    static float splitHz(int v) { return 40.0f + static_cast<float>(v) * 260.0f / 127.0f; }       // 40 .. 300 Hz
    static std::string msText2(float ms)
    {
        char b[16];
        snprintf(b, sizeof(b), ms < 10.0f ? "%.1f ms" : "%.0f ms", static_cast<double>(ms));
        return b;
    }

    float randBipolar()
    {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return static_cast<float>(static_cast<int32_t>(rng)) / 2147483648.0f;
    }

    // a note from zero level: phase, envelopes, filter seed (`fromSilence`: the voice was silent)
    void freshStart(bool fromSilence)
    {
        if (p[S2_CLICK] || p[S2_PHRST] == 1 || (fromSilence && p[S2_PHRST] == 2)) // Free: the phase runs on
            mph = p[S2_CLICK] ? 0.25f : static_cast<float>(p[S2_PHASE]) / 128.0f;
        env = fenv = gamp = 0.0f;
        stage = fstage = gate ? 1 : 3; // a note released before it started: nothing sounds (as SUB)
        penv = 1.0f;
        punchEnv = 1.0f;
        accS = acc ? 1.0f : 0.0f;
        velS = vel;
        ladder.reset(0.002f); // the seed a self-oscillating filter starts from
        hp1[0] = hp1[1] = hp2[0] = hp2[1] = 0.0f;
        active = true;
        pending = false;
    }

    static void stepEnv(float& e, uint8_t& st, int a, int minA, int d, float s, int r)
    {
        switch (st)
        {
            case 1:
                e += (1.25f - e) * tickCoef(std::max(a, minA), kCtl);
                if (e >= 1.0f)
                {
                    e = 1.0f;
                    st = 2;
                }
                break;
            case 2: e += (s - e) * tickCoef(d, kCtl); break;
            case 3:
                e -= e * tickCoef(r, kCtl);
                if (e < 1.0f / 4096.0f)
                {
                    e = 0.0f;
                    st = 0;
                }
                break;
            default: break;
        }
    }

    void control()
    {
        ampNow = ampNext;
        incNow = incNext;
        if (pending && ampNow <= 0.0f) // the level reached zero: the new note starts from here
            freshStart(false);

        const int minA = p[S2_CLICK] ? 0 : 14; // Click: as fast as a tick; else never quicker than ~3 ms
        stepEnv(env, stage, p[S2_ATK], minA, p[S2_DEC], p[S2_SUS] / 127.0f, p[S2_REL]);
        stepEnv(fenv, fstage, p[S2_FA], 0, p[S2_FD], p[S2_FS] / 127.0f, p[S2_FR]);
        gamp += ((gate ? 1.0f : 0.0f) - gamp) * tickCoef(p[S2_CLICK] ? 0 : 14, kCtl); // GATE: declicked
        const float a = p[S2_VCA] ? gamp : env;
        if (!pending && !stage && (!p[S2_VCA] || gamp < 1.0f / 4096.0f))
            active = false;

        if (pitch != target)
        {
            const float d = target - pitch;
            if (!p[S2_GLIDE] || std::fabs(d) < 0.008f)
                pitch = target;
            else
                pitch += d * tickCoef(p[S2_GLIDE], kCtl);
        }
        // the pitch envelope and Punch fall exponentially: their times are time constants (to 37 %)
        penv *= std::exp(-static_cast<float>(kCtl) / (pitchDecayMs(p[S2_PDEC]) * 0.001f * kSr));
        punchEnv *= std::exp(-static_cast<float>(kCtl) / (punchMs(p[S2_PTIME]) * 0.001f * kSr));

        accS += ((acc ? 1.0f : 0.0f) - accS) * 0.15f;
        velS += (vel - velS) * 0.15f;

        float an = a * (1.0f + punchEnv * p[S2_PUNCH] * (0.6f / 127.0f)); // Punch: up to +4 dB at the start
        an += an * accS * p[S2_ACC] / 254.0f;                               // accent: louder by up to half again
        an *= 1.0f - (p[S2_VEL] / 127.0f) * (1.0f - velS);
        if (pending) // a straight line from the level now to zero over kFadeTicks ticks
        {
            ampNext = fadeLeft > 0 ? ampNow * static_cast<float>(fadeLeft - 1) / static_cast<float>(fadeLeft) : 0.0f;
            fadeLeft = std::max(0, fadeLeft - 1);
        }
        else
            ampNext = active ? an : 0.0f;

        // the master phase runs at the lowest layer's pitch: the sub's
        const float subNote = pitch + penv * static_cast<float>(p[S2_PENV]) - 12.0f * static_cast<float>(p[S2_SOCT]);
        incNext = std::min(noteToInc(subNote), 0.45f);
        if (incNow <= 0.0f)
            incNow = incNext;

        pwPh = wrap01(pwPh + lfoHz(p[S2_PWMR]) * kCtl / kSr);
        const float tri = pwPh < 0.5f ? 4.0f * pwPh - 1.0f : 3.0f - 4.0f * pwPh;
        pw = std::clamp(0.5f - 0.45f * p[S2_PW] / 127.0f + 0.248f * tri * p[S2_PWM] / 127.0f, 0.03f, 0.97f);

        const float nextPh = lfoPh + lfoHz(p[S2_LRATE]) * kCtl / kSr;
        if (nextPh >= 1.0f)
            lfoHold = randBipolar();
        lfoPh = wrap01(nextPh);
        switch (p[S2_LSHAPE])
        {
            case 1: lfoVal = lfoPh < 0.5f ? 4.0f * lfoPh - 1.0f : 3.0f - 4.0f * lfoPh; break;
            case 2: lfoVal = 2.0f * lfoPh - 1.0f; break;
            case 3: lfoVal = 1.0f - 2.0f * lfoPh; break;
            case 4: lfoVal = lfoPh < 0.5f ? 1.0f : -1.0f; break;
            case 5: lfoVal = lfoHold; break;
            default: lfoVal = sdk::fastSine(lfoPh); break;
        }

        const float steps = static_cast<float>(p[S2_CUT]) +
                            fenv * (static_cast<float>(p[S2_ENV]) + accS * p[S2_ACC] / 6.0f) +
                            (noteNum - 60) * 1.168f * p[S2_KEY] / 127.0f + accS * p[S2_ACC] * 8.0f / 256.0f +
                            lfoVal * p[S2_LDEPTH];
        const float k = p[S2_RES] * 4.25f / 127.0f;
        ladder.set(cutoffHz(steps), k);
        comp = 1.0f + k * 0.25f;

        if (p[S2_SPLIT]) // the split: two 2-pole high-pass stages (TPT state-variable, Q 0.707)
        {
            hpG = std::tan(3.14159265f * splitHz(p[S2_SPLIT]) / kSr);
            hpD = 1.0f / (1.0f + 1.41421356f * hpG + hpG * hpG);
        }
    }

    static inline float hpTick(float x, float* s, float g, float dInv)
    {
        const float h = (x - (1.41421356f + g) * s[0] - s[1]) * dInv;
        const float b = g * h + s[0];
        s[0] = g * h + b;
        const float l = g * b + s[1];
        s[1] = g * b + l;
        return h;
    }

    // a triangle (-1 .. 1, -1 at phase 0) with its two corners band-limited (polyBLAMP)
    static inline float triangle(float t, float dt)
    {
        float y = t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t;
        auto blamp = [dt](float x)
        {
            if (x < dt)
            {
                const float u = x / dt - 1.0f;
                return -u * u * u / 3.0f;
            }
            if (x > 1.0f - dt)
            {
                const float u = (x - 1.0f) / dt + 1.0f;
                return u * u * u / 3.0f;
            }
            return 0.0f;
        };
        float th = t + 0.5f;
        if (th >= 1.0f)
            th -= 1.0f;
        y += 4.0f * dt * (blamp(t) - blamp(th));
        return y;
    }

    // the drives' curves (d: the input after the drive gain) and, for ADAA1, the antiderivatives of Hard and Fold
    static constexpr float kHardC = 0.671f, kFoldT = 0.61f;
    static inline float foldWrap(float d) // d within one period (4T): 0 .. 4T, by floor (no library call)
    {
        constexpr float P = 4.0f * kFoldT, invP = 1.0f / (4.0f * kFoldT);
        const float u = d - P * std::floor(d * invP);
        return u < P ? u : 0.0f;
    }
    static inline float curve(float d, int type)
    {
        switch (type)
        {
            case 2: return std::clamp(d, -kHardC, kHardC) * 1.5f;
            case 3:
            {
                const float u = foldWrap(d);
                constexpr float T = kFoldT;
                return (u < T ? u : (u < 3.0f * T ? 2.0f * T - u : u - 4.0f * T)) * 1.5f;
            }
            default: return softClip(d);
        }
    }
    static inline float antideriv(float d, int type)
    {
        if (type == 2)
        {
            const float a = std::fabs(d);
            return 1.5f * (a <= kHardC ? 0.5f * d * d : kHardC * a - 0.5f * kHardC * kHardC);
        }
        // Fold: periodic (4T), even, F(0) = 0
        const float u = foldWrap(d);
        constexpr float T = kFoldT;
        float F;
        if (u < T)
            F = 0.5f * u * u;
        else if (u < 3.0f * T)
            F = 0.5f * T * T + 2.0f * T * (u - T) - 0.5f * (u * u - T * T);
        else
            F = 0.5f * T * T + 0.5f * (u * u - 9.0f * T * T) - 4.0f * T * (u - 3.0f * T);
        return 1.5f * F;
    }

    inline float drive(float x, float gain, int type)
    {
        const float d = x * gain;
        switch (type)
        {
            case 1: // Warm: the soft curve with a little 2nd harmonic (its DC goes in the blocker)
            {
                const float s = softClip(d * 0.8f);
                return s + 0.15f * s * s;
            }
#if defined(TWISTED_HOST_TEST) && defined(SUB2_NO_ADAA) // the measurements' comparison: the plain curves
            case 2:
            case 3: return curve(d, type);
#else
            case 2:
            case 3: // ADAA1: the mean of the curve between this input and the last (first-order antiderivative)
            {
                if (type != adaaType)
                {
                    adaaType = type;
                    adaaF = antideriv(adaaX, type);
                }
                const float F = antideriv(d, type);
                const float dx = d - adaaX;
                const float y = std::fabs(dx) > 1.0e-4f ? (F - adaaF) / dx : curve(0.5f * (d + adaaX), type);
                adaaX = d;
                adaaF = F;
                return y;
            }
#endif
            case 4: // full-wave: an octave up and rasp, its DC taken out
            {
                const float r = std::fabs(softClip(d));
                rectDc += (r - rectDc) * (1.0f / 1024.0f);
                return (r - rectDc) * 2.0f;
            }
            default: return softClip(d);
        }
    }

    void renderBlock(float* out, int len)
    {
        const float lsub = p[S2_SLEVEL] * kSubGain / 127.0f;
        const float leven = p[S2_EVEN] * 0.5f / 127.0f, lodd = p[S2_ODD] * 0.5f / 127.0f;
        const int swave = p[S2_SWAVE];
        const bool subOn = lsub > 0.0f || leven > 0.0f || lodd > 0.0f;
        const float lsaw = p[S2_SAW] * 100.0f / 16384.0f, lpul = p[S2_PULSE] * 100.0f / 16384.0f;
        const float ltri = p[S2_TRI] * 100.0f / 16384.0f, lnoi = p[S2_NOISE] * 90.0f / 16384.0f;
        const bool upperOn = lsaw > 0.0f || lpul > 0.0f || ltri > 0.0f || lnoi > 0.0f || p[S2_RES] >= 96;
        const float mult = static_cast<float>(1 << (p[S2_SOCT] + p[S2_UOCT])); // upper phase = master x 1, 2, 4, 8
        const int dtype = p[S2_DTYPE];
        const bool driveOn = p[S2_DRIVE] || dtype == 4;
        const bool post = p[S2_DPOS];
        const float gain = 1.0f + p[S2_DRIVE] * p[S2_DRIVE] * 2.0f / 4096.0f;
        const int crush = p[S2_CRUSH];
        const bool split = p[S2_SPLIT] != 0;
        const float level = p[S2_LEVEL] / 100.0f * 0.5f;
        float ta = 1.0f;
        if (p[S2_TONE] < 127)
        {
            const float g = std::tan(3.14159265f * cutoffHz(24.0f + p[S2_TONE] * 103.0f / 127.0f) / kSr);
            ta = std::min(1.0f, 2.0f * g / (1.0f + g));
        }
        const int pos0 = kCtl - ctl;
        const float da = (ampNext - ampNow) / kCtl;
        const float dinc = (incNext - incNow) / kCtl;
        const float crushStep = crush ? std::exp2(static_cast<float>(crush * 11 / 127)) / 32768.0f : 0.0f;
        constexpr float kDcR = 1.0f - 6.2831853f * 5.0f / kSr; // the DC blocker: 5 Hz

        for (int i = 0; i < len; i++)
        {
            const float t = static_cast<float>(pos0 + i);
            const float amp = ampNow + da * t;
            const float inc = incNow + dinc * t;

            float sub = 0.0f;
            if (subOn)
            {
                const float s = sdk::fastSine(mph);
                float v = s;
                if (swave == 1)
                    v = triangle(mph, inc);
                else if (swave == 2)
                    v = pulse(mph, inc, 0.5f);
                sub = v * lsub + leven * (1.0f - 2.0f * s * s) + lodd * (s * (3.0f - 4.0f * s * s));
            }

            float y = 0.0f;
            if (upperOn)
            {
                float u = mph * mult;
                u -= static_cast<float>(static_cast<int>(u));
                const float udt = inc * mult;
                float x = 0.0f;
                if (lsaw > 0.0f)
                    x += saw(u, udt) * lsaw;
                if (lpul > 0.0f)
                    x += pulse(u, udt, pw) * lpul;
                if (ltri > 0.0f)
                    x += triangle(u, udt) * ltri;
                if (lnoi > 0.0f)
                    x += randBipolar() * lnoi;
                if (split)
                    x = hpTick(hpTick(x, hp1, hpG, hpD), hp2, hpG, hpD);
                y = std::clamp(ladder.tick(x, comp), -2.44f, 2.44f);
                if (post)
                    y *= amp;
                if (driveOn)
                    y = drive(y, gain, dtype);
                if (crush)
                {
                    crPh += 1.0f / (1.0f + crush / 8);
                    if (crPh >= 1.0f)
                    {
                        crPh -= 1.0f;
                        hold = y;
                    }
                    y = std::floor(hold / crushStep) * crushStep;
                }
                if (ta < 1.0f)
                {
                    tone += (y - tone) * ta;
                    y = tone;
                }
                const float dcIn = y;
                y = y - dcX + kDcR * dcY;
                dcX = dcIn;
                dcY = y;
                if (!post)
                    y *= amp;
                y = std::clamp(y, -1.373f, 1.373f) * kUpperGain;
            }

            mph += inc;
            if (mph >= 1.0f)
                mph -= 1.0f;
            out[i] = std::clamp((y + sub * amp) * level, -1.0f, 1.0f);
        }
    }
};

} // namespace

void Sub2SynthVoice::createMetadata(const Patch& /*patch*/, Patch::Metadata& metadata)
{
    using namespace polysynth::sdk;
    using P = Sub2ParamId;
    metadata.params.resize(enumutil::EnumMax<Sub2ParamId>::value + 1);
    metadata.params.shrink_to_fit();
    if (paramHandlers.empty())
        paramHandlers.resize(enumutil::EnumMax<Sub2ParamId>::value + 1);
    ParamHelper<Sub2SynthVoice> helper(metadata, paramHandlers);
    addPresetParams(metadata, helper);

    using EditorElement = Patch::Metadata::EditorLayout::EditorElement;
    auto e = [](P id) { return EditorElement{ .type = EditorElement::Type::kParam, .id = *id }; };
    metadata.layoutFlat = Patch::Metadata::EditorLayout{
        .sections = {
          { .name = "Sub", .shortName = "Sub",
            .elements = { e(P::kPreset), e(P::kSubWave), e(P::kSubOct), e(P::kSubLevel), e(P::kEven), e(P::kOdd) } },
          { .name = "Upper", .shortName = "Upper",
            .elements = { e(P::kSaw), e(P::kPulse), e(P::kPw), e(P::kPwm), e(P::kPwmRate), e(P::kTri), e(P::kNoise),
                          e(P::kUpperOct) } },
          { .name = "Pitch", .shortName = "Pitch",
            .elements = { e(P::kPitchEnv), e(P::kPitchDecay), e(P::kPhaseReset), e(P::kStartPhase), e(P::kGlide),
                          e(P::kPorta), e(P::kLegato), e(P::kTrans) } },
          { .name = "Punch", .shortName = "Punch",
            .elements = { e(P::kPunch), e(P::kPunchTime), e(P::kClick), e(P::kRetrig) } },
          { .name = "Filter", .shortName = "Filter",
            .elements = { e(P::kSplit), e(P::kCut), e(P::kRes), e(P::kEnv), e(P::kKey), e(P::kAccent) } },
          { .name = "Filter Envelope", .shortName = "Filt Env",
            .elements = { e(P::kFiltAtk), e(P::kFiltDec), e(P::kFiltSus), e(P::kFiltRel) } },
          { .name = "Drive", .shortName = "Drive",
            .elements = { e(P::kDrive), e(P::kDriveType), e(P::kDrivePos), e(P::kCrush), e(P::kTone) } },
          { .name = "Amp", .shortName = "Amp",
            .elements = { e(P::kAtk), e(P::kDec), e(P::kSus), e(P::kRel), e(P::kVca), e(P::kVelocity), e(P::kLevel) } },
          { .name = "LFO", .shortName = "LFO",
            .elements = { e(P::kLfoShape), e(P::kLfoRate), e(P::kLfoDepth), e(P::kLfoKey) } },
        },
    };
    metadata.layout23 = metadata.layoutFlat;
    metadata.initDefaultMacros = [](auto& macros)
    {
        macros[0] = Patch::Metadata::Macro{ .displayName = "Cutoff", .modifiers = { { *P::kCut, 0.5f } },
                                            .bipolar = true };
        macros[1] = Patch::Metadata::Macro{ .displayName = "Resonance", .modifiers = { { *P::kRes, 0.4f } } };
        macros[2] = Patch::Metadata::Macro{ .displayName = "Sub Level", .modifiers = { { *P::kSubLevel, 0.5f } },
                                            .bipolar = true };
        macros[3] = Patch::Metadata::Macro{ .displayName = "Drive", .modifiers = { { *P::kDrive, 0.5f } } };
        macros[4] = Patch::Metadata::Macro{ .displayName = "Decay", .modifiers = { { *P::kDec, 0.4f },
                                                                                   { *P::kFiltDec, 0.4f } },
                                            .bipolar = true };
        macros[5] = Patch::Metadata::Macro{ .displayName = "Pitch Env", .modifiers = { { *P::kPitchEnv, 0.3f } },
                                            .bipolar = true };
    };
    metadata.instrumentTypeId = static_cast<int>(InstrumentTypeId::kSub2Synth);
    metadata.outputChannels = Patch::Metadata::OutputChannels::kMono;
    metadata.maxVoices = 1;
}

std::unique_ptr<InstrumentType> createSub2Synth()
{
    return std::make_unique<InstrumentType>(
      InstrumentType{ .name = "SUB2",
                      .createMetadata = &Sub2SynthVoice::createMetadata,
                      .createVoice = [](int) -> std::unique_ptr<InstrumentVoice>
                      { return std::make_unique<Sub2SynthVoice>(); } });
}

} // namespace polysynth

bool twisted_offsets::ofSub2(int preset, int param, Base& to) { return polysynth::Sub2SynthVoice::offsetBase(preset, param, to); }

#endif
