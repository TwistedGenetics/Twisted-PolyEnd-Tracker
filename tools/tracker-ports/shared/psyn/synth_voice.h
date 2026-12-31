// What is around the oscillator in the synth ports: mono and legato notes, glide, velocity, bend, amp envelope, filter with its
// own envelope, two LFOs, a drawn LFO, six matrix slots, output limiter. Follows the MPC Sample's shared/sxl_synth.h step
// for step (test/test_synths.py compares them), without its screens, knob recorder and own preset store: the Tracker has those.
//
// An engine E gives: kParams, kDests, kPoly (more than 1: Play has Poly, one Voice object for each note), table[], destName(), format(), and reset / trigger / render / bus.
// Parameter numbers are saved in presets and projects: never move one, add new ones at the end.
#pragma once

#include <math.h>
#include <new>
#include <string.h>
#include "psyn_plugin.h"
#include "sxl_mod.h"
#include "dsp/adsr.h"
#include "dsp/svf.h"

namespace tw {

constexpr float kRate = 44100.f;
constexpr int kChunk = 16, kBlock = 128;
static const PsynHostApi* host = nullptr;

inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline int whole(float x) { return (int)(x < 0.f ? x - 0.5f : x + 0.5f); }

struct ParamInfo { const char* name; float def, lo, hi; uint8_t curve, choice; };
enum { kLin = 0, kExp = 1, kPow = 3 };

enum CommonParam {  // counted from E::kParams
  cFilter = 0, cCutoff, cReso, cEnvAmt, cEnvVel, cKeyTrack, cFAttack, cFDecay, cFSustain, cFRelease, cFTrig,
  cAttack, cDecay, cSustain, cRelease, cVelocity, cVolume,
  cPlay, cGlide, cOctave, cFine, cBend,
  cL1Shape, cL1Rate, cL1Run, cL1Phase, cL2Shape, cL2Rate, cL2Run, cL2Phase, cFadeIn,
  cTemplate, cSteps, cSmooth, cDRate, cDRun, cDPhase,
  cSlot0, kNumCommon = cSlot0 + 3 * sxl::kSlots
};
static const ParamInfo kCommon[kNumCommon] = {
    {"Filter", 0, 0, 3, kLin, 1}, {"Cutoff", 3200, 40, 18000, kExp, 0}, {"Resonance", 10, 0, 100, kLin, 0}, {"Env Amount", 15, -100, 100, kLin, 0},
    {"Env Velocity", 28, 0, 100, kLin, 0}, {"Key Track", 0, 0, 100, kLin, 0}, {"Filter Attack", 0, 0, 2000, kPow, 0}, {"Filter Decay", 220, 10, 4000, kExp, 0},
    {"Filter Sustain", 0, 0, 100, kLin, 0}, {"Filter Release", 220, 10, 4000, kExp, 0}, {"Filter Trigger", 0, 0, 1, kLin, 1},
    {"Attack", 2, 1, 4000, kExp, 0}, {"Decay", 400, 5, 8000, kExp, 0}, {"Sustain", 85, 0, 100, kLin, 0}, {"Release", 70, 4, 8000, kExp, 0},
    {"Velocity", 40, 0, 100, kLin, 0}, {"Volume", 52, 0, 100, kLin, 0},
    {"Play Mode", 0, 0, 1, kLin, 1}, {"Glide", 0, 0, 1000, kPow, 0}, {"Octave", 0, -3, 3, kLin, 1}, {"Fine Tune", 0, -100, 100, kLin, 0}, {"Bend Range", 2, 0, 24, kLin, 1},
    {"LFO 1 Shape", 0, 0, 7, kLin, 1}, {"LFO 1 Rate", .5f, 0, 1, kLin, 0}, {"LFO 1 Run", 0, 0, 5, kLin, 1}, {"LFO 1 Phase", 0, 0, 100, kLin, 0},
    {"LFO 2 Shape", 0, 0, 7, kLin, 1}, {"LFO 2 Rate", .5f, 0, 1, kLin, 0}, {"LFO 2 Run", 0, 0, 5, kLin, 1}, {"LFO 2 Phase", 0, 0, 100, kLin, 0},
    {"LFO Fade In", 0, 0, 4000, kPow, 0},
    {"Step LFO", 1, 1, 11, kLin, 1}, {"Step LFO Steps", 16, 2, 32, kLin, 1}, {"Step LFO Smooth", 0, 0, 100, kLin, 0}, {"Step LFO Rate", .194445f, 0, 1, kLin, 0},
    {"Step LFO Run", 3, 0, 5, kLin, 1}, {"Step LFO Phase", 0, 0, 100, kLin, 0},
#define TW_SLOT(n) {"Mod " n " Source", 0, 0, 10, kLin, 1}, {"Mod " n " Dest", 0, 0, 0, kLin, 1}, {"Mod " n " Amount", 0, -100, 100, kLin, 0}
    TW_SLOT("1"), TW_SLOT("2"), TW_SLOT("3"), TW_SLOT("4"), TW_SLOT("5"), TW_SLOT("6")
#undef TW_SLOT
};

// ---- value texts
struct Text {
  char* p; int left, n = 0;
  Text(char* b, int size) : p(b), left(size - 1) { if (size > 0) *b = 0; }
  Text& s(const char* t) { while (*t && left > 0) { *p++ = *t++; --left; ++n; } *p = 0; return *this; }
  Text& i(int v) {
    char d[12]; int k = 0;
    if (v < 0) { s("-"); v = -v; }
    do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (k) { const char c[2] = {d[--k], 0}; s(c); }
    return *this;
  }
  Text& dec(float v, int places) {
    const int m = places == 2 ? 100 : 10, x = whole(v * (float)m);
    i(x / m).s(".");
    if (places == 2 && x % 100 < 10) s("0");
    return i(x % m);
  }
  Text& plus(float v) { const int k = whole(v); if (k > 0) s("+"); return i(k); }
  Text& pick(int k, const char* list) {  // "A|B|C"
    while (k > 0 && *list) if (*list++ == '|') --k;
    char c[2] = {0, 0};
    for (; *list && *list != '|'; ++list) { c[0] = *list; s(c); }
    return *this;
  }
};

inline float volumeGain(float v) { const float x = v * 0.01f; return x * x * 1.6f; }
inline float limit(float x) {
  if (!(x > -1e6f && x < 1e6f)) return 0.f;
  const float a = fabsf(x);
  if (a <= 0.8f) return x;
  const float s = 0.8f + 0.17f * tanhf((a - 0.8f) * (1.f / 0.17f));
  return x < 0.f ? -s : s;
}

template <class E> class Voice {
 public:
  static constexpr int kParams = E::kParams + kNumCommon;
  static ParamInfo info(int i) {
    if (i < E::kParams) return E::table[i];
    ParamInfo p = kCommon[i - E::kParams];
    if (i == E::kParams + cPlay && E::kPoly > 1) p.hi = 2;
    const int k = i - E::kParams - cSlot0;
    if (k >= 0 && k % 3 == 1) p.hi = (float)(sxl::kDstEngine + E::kDests - 1);
    return p;
  }

  const void* patch = nullptr;

  Voice() { for (int i = 0; i < kParams; ++i) k_[i] = info(i).def; amp_.setSampleRate(kRate); f1_.setSampleRate(kRate); f2_.setSampleRate(kRate); }

  void silence() { amp_.reset(); key_ = -1; n_ = 0; sustained_ = pedal_ = false; started_ = false; }

  void midi(const PsynVoiceContext* ctx, const PsynMidiEvent& e) {
    begin(ctx);
    switch (e.type) {
      case PSYN_MIDI_NOTE_ON: if (e.data2) noteOn(e.data1, e.data2); else noteOff(e.data1); break;
      case PSYN_MIDI_NOTE_OFF: noteOff(e.data1); break;
      case PSYN_MIDI_PITCH_BEND: bend_ = clampf(e.pitch_bend * (1.f / 8191.f), -1.f, 1.f); break;
      case PSYN_MIDI_POLY_AFTERTOUCH: pressure_ = e.data2 * (1.f / 127.f); break;
      case PSYN_MIDI_CHANNEL_AFTERTOUCH: pressure_ = e.data1 * (1.f / 127.f); break;
      case PSYN_MIDI_CONTROL_CHANGE:
        if (e.data1 == 1) wheel_ = e.data2 * (1.f / 127.f);
        else if (e.data1 == 64) { pedal_ = e.data2 >= 64; if (!pedal_ && sustained_) release(); }
        else if (e.data1 == 120 || e.data1 == 123) {
          release(); n_ = 0;
          if (e.data1 == 120) { kill_ = true; amp_.setRelease(4.f); }
        }
        break;
      default: break;
    }
  }

  void render(const PsynVoiceContext* ctx, float* out) {
    begin(ctx);
    for (int p = 0; p < kBlock; p += kChunk) { moveLfos(kChunk); chunk(out + p, kChunk); }
  }
  void idle(const PsynVoiceContext* ctx) { begin(ctx); for (int p = 0; p < kBlock; p += kChunk) moveLfos(kChunk); }

  bool active() const { return amp_.isActive(); }
  bool plays(int note) const { if (!active()) return false; for (int i = 0; i < n_; ++i) if (note_[i] == note) return true; return key_ < 0 && last_ == note; }
  bool holds() const { return key_ >= 0 || sustained_; }
  int last() const { return last_; }
  float velocity() const { return vel_; }
  void forgetOthers() { if (n_ > 1) { note_[0] = note_[n_ - 1]; n_ = 1; } }

 private:
  float c(int i) const { return k_[E::kParams + i]; }
  int ci(int i) const { return whole(c(i)); }

  // Knobs as they are now; on the very first call everything starts from them.
  void begin(const PsynVoiceContext* ctx) {
    if (ctx && ctx->tempo > 10.f && ctx->tempo < 1000.f) bpm_ = ctx->tempo;
    if (patch)
      for (int i = 0; i < kParams; ++i) {
        const ParamInfo p = info(i);
        float v = p.def;
        host->patch_get_param_final_value(patch, i, &v);
        if (!(v >= p.lo)) v = p.lo;
        if (v > p.hi) v = p.hi;
        k_[i] = p.choice ? (float)whole(v) : v;
      }
    const int play = ci(cPlay);
    if (play != play_) { if (play_ >= 0) { release(); n_ = 0; } play_ = play; }
    if (kill_) kill_ = active();
    amp_.set(c(cAttack), c(cDecay), c(cSustain) * .01f, kill_ ? 4.f : c(cRelease));
    lfo(l1_, cL1Shape, cL1Rate, cL1Run, cL1Phase); lfo(l2_, cL2Shape, cL2Rate, cL2Run, cL2Phase); lfo(draw_, -1, cDRate, cDRun, cDPhase);
    l1_.id = 1u; l2_.id = 2u;
    if (ci(cTemplate) != template_ || ci(cSteps) != length_) {
      template_ = ci(cTemplate); length_ = ci(cSteps);
      sxl::drawTemplate(template_, length_, 1u, steps_);
      for (float& s : steps_) s *= .01f;
    }
    draw_.steps = steps_; draw_.length = length_; draw_.smooth = c(cSmooth) * .01f;
    any_ = uses_[0] = uses_[1] = uses_[2] = false;
    for (int i = 0; i < sxl::kSlots; ++i) {
      Slot& s = slot_[i];
      s.src = ci(cSlot0 + 3 * i); s.dst = ci(cSlot0 + 3 * i + 1); s.amt = c(cSlot0 + 3 * i + 2) * .01f;
      if (s.src == sxl::kSrcOff || s.dst == sxl::kDstOff) s.amt = 0.f;
      any_ = any_ || s.amt != 0.f;
      if (s.amt != 0.f && s.src >= sxl::kSrcLfo1 && s.src <= sxl::kSrcDraw) uses_[s.src - sxl::kSrcLfo1] = true;
    }
    if (!started_) {
      started_ = true;
      f1_.reset(); f2_.reset(); fenv_ = 0.f; bendNow_ = bend_;
      cutNow_ = log2f(c(cCutoff)); volNow_ = volumeGain(c(cVolume));
      snapLfos_ = true;
      engine_.reset(k_);
    }
    engine_.knobs(k_);
  }
  void lfo(sxl::Lfo& l, int shape, int rate, int run, int phase) { if (shape >= 0) l.shape = ci(shape); l.rate = c(rate); l.run = ci(run); l.phase = c(phase) * .01f; }

  // ---- notes
  void drop(int k) { int j = 0; for (int i = 0; i < n_; ++i) if (note_[i] != k) note_[j++] = note_[i]; n_ = j; }
  void noteOn(int key, int vel) {
    if (kill_) { kill_ = false; amp_.setRelease(c(cRelease)); }
    const bool held = key_ >= 0;
    drop(key);
    if (n_ == 16) { for (int i = 1; i < 16; ++i) note_[i - 1] = note_[i]; n_ = 15; }
    note_[n_++] = (uint8_t)key;
    start(key, vel, play_ != 1 || !held);
  }
  void noteOff(int key) {
    drop(key);
    if (key_ != key) return;
    if (n_ && play_ != 2) start(note_[n_ - 1], 0, false);  // back to the note still held
    else if (pedal_) sustained_ = true;
    else release();
  }
  void release() { key_ = -1; sustained_ = false; amp_.noteOff(); }
  void start(int key, int vel, bool trigger) {
    const bool fresh = !amp_.isActive();
    key_ = last_ = key; sustained_ = false; target_ = (float)key;
    const float frames = c(cGlide) * .001f * kRate;
    if (fresh || play_ == 2 || frames < 1.f) { cur_ = target_; step_ = 0.f; } else step_ = (target_ - cur_) / frames;
    if (!trigger) { if (ci(cFTrig) == 1 && vel > 0) startFilter(false); return; }
    vel_ = vel * (1.f / 127.f);
    if (fresh) { velNow_ = vel_; f1_.reset(); f2_.reset(); }
    startFilter(fresh);
    amp_.noteOn();
    random_ = sxl::noise(++count_, 99u);
    fresh_ = fresh;
    bool restarted = false;
    for (sxl::Lfo* l : {&l1_, &l2_, &draw_}) if (sxl::perNote(l->run)) { l->restart(); restarted = true; }
    if (restarted && fresh) snapLfos_ = true;
    fade_ = 0.f;
    engine_.trigger(fresh);
  }
  void startFilter(bool fresh) {
    if (c(cFAttack) < .5f) { fenv_ = 1.f; rise_ = false; return; }
    if (fresh) fenv_ = 0.f;
    rise_ = true;
  }
  void moveFilter(int n, float decay, float releasing) {
    if (key_ < 0 && !sustained_) { rise_ = false; fenv_ *= releasing; }
    else if (rise_) { fenv_ += (float)n / (c(cFAttack) * .001f * kRate); if (fenv_ >= 1.f) { fenv_ = 1.f; rise_ = false; } }
    else { const float s = c(cFSustain) * .01f; fenv_ = s + (fenv_ - s) * decay; }
  }

  // ---- modulation
  float source(int s) const {
    switch (s) {
      case sxl::kSrcLfo1: return l1_.out * fade_;
      case sxl::kSrcLfo2: return l2_.out * fade_;
      case sxl::kSrcDraw: return draw_.out * fade_;
      case sxl::kSrcFiltEnv: return fenv_;
      case sxl::kSrcAmpEnv: return amp_.level();
      case sxl::kSrcVelocity: return velNow_;
      case sxl::kSrcKey: return clampf((cur_ - 48.f) * (1.f / 24.f), -1.5f, 2.f);
      case sxl::kSrcWheel: return wheel_;
      case sxl::kSrcPressure: return pressure_;
      case sxl::kSrcRandom: return random_;
      default: return 0.f;
    }
  }
  void moveLfos(int n) {
    float r[3] = {1.f, 1.f, 1.f};
    if (any_)
      for (const Slot& s : slot_)
        if (s.amt != 0.f && s.dst >= sxl::kDstL1Rate && s.dst <= sxl::kDstDrawRate) r[s.dst - sxl::kDstL1Rate] *= exp2f(3.f * s.amt * source(s.src));
    // an LFO that no slot listens to stands still: it costs nothing and nothing hears it
    if (uses_[0]) l1_.advance(n, kRate, bpm_, -1.0, r[0], snapLfos_);
    if (uses_[1]) l2_.advance(n, kRate, bpm_, -1.0, r[1], snapLfos_);
    if (uses_[2]) draw_.advance(n, kRate, bpm_, -1.0, r[2], snapLfos_);
    snapLfos_ = false;
    const float ms = c(cFadeIn);
    fade_ = ms < 1.f ? 1.f : fminf(1.f, fade_ + (float)n / (ms * .001f * kRate));
  }

  void chunk(float* out, int n) {
    float low[kChunk] = {}, buf[kChunk];
    for (int i = 0; i < n; ++i) out[i] = 0.f;
    const float k = 1.f - expf(-(float)n / (.006f * kRate));
    bendNow_ += (bend_ - bendNow_) * k;
    cutNow_ += (log2f(c(cCutoff)) - cutNow_) * k;
    const float vol0 = volNow_;
    volNow_ += (volumeGain(c(cVolume)) - volNow_) * k;
    if (amp_.isActive()) {
      if (step_ != 0.f) { cur_ += step_ * n; if ((step_ > 0.f) == (cur_ >= target_)) { cur_ = target_; step_ = 0.f; } }
      const bool fresh = fresh_;
      fresh_ = false;
      float mCut = 0.f, mRes = 0.f, mPitch = 0.f, mVol = 1.f, eng[sxl::kMaxEngineDest] = {};
      if (any_)
        for (const Slot& s : slot_) {
          if (s.amt == 0.f) continue;
          const float x = source(s.src), m = s.amt * x;
          switch (s.dst) {
            case sxl::kDstCutoff: mCut += 5.f * m; break;
            case sxl::kDstReso: mRes += m; break;
            case sxl::kDstPitch: mPitch += 24.f * s.amt * fabsf(s.amt) * x; break;
            case sxl::kDstVolume: {
              const float u = sxl::oneSided(s.src) ? x : .5f + .5f * x, a = fabsf(s.amt);
              mVol *= clampf(1.f - a * (s.amt > 0.f ? 1.f - u : u), 0.f, 1.f);
              break;
            }
            default: if (s.dst >= sxl::kDstEngine && s.dst < sxl::kDstEngine + sxl::kMaxEngineDest) eng[s.dst - sxl::kDstEngine] += m; break;
          }
        }
      const float mk = fresh ? 1.f : 1.f - expf(-(float)n / (.002f * kRate));
      for (int i = 0; i < sxl::kMaxEngineDest; ++i) mod_[i] += (eng[i] - mod_[i]) * mk;
      if (fresh) volMod_ = mVol;
      const float dVol = (mVol - volMod_) / (float)n;
      float clean[kChunk];
      engine_.render(k_, cur_ + 12.f * ci(cOctave) + c(cFine) * .01f + bendNow_ * c(cBend) + mPitch, mod_, buf, clean, n);
      velNow_ += (vel_ - velNow_) * k;
      const float soft = 1.f - velNow_, vs = c(cVelocity) * .01f;
      const float level = (1.f - vs * soft) * (1.f - .5f * vs * soft);
      const float oct = c(cEnvAmt) * .01f * 6.f * fenv_ * (1.f - c(cEnvVel) * .01f * soft) + c(cKeyTrack) * .01f * (cur_ - 48.f) * (1.f / 12.f);
      moveFilter(n, expf(-(float)n / (c(cFDecay) * .001f * kRate)), expf(-(float)n / (c(cFRelease) * .001f * kRate)));
      const float hz = clampf(exp2f(cutNow_ + oct + mCut), 20.f, 20000.f), res = clampf(c(cReso) * .01f + mRes, 0.f, 1.f) * .93f;
      const int type = ci(cFilter);
      f1_.set(hz, type == 0 ? res * .35f : res);
      if (type == 0) f2_.set(hz, res);
      float vm = volMod_;
      for (int s = 0; s < n; ++s) {
        float lp, bp, hp, y;
        f1_.processAll(buf[s], lp, bp, hp);
        switch (type) {
          case 1: y = lp; break;
          case 2: y = bp * 1.4f; break;
          case 3: y = hp; break;
          default: y = f2_.process(lp, mpc::dsp::SVF::Mode::Lowpass); break;
        }
        vm += dVol;
        const float g = amp_.process() * level * vm;
        out[s] = y * g;
        low[s] = clean[s] * g;
      }
      volMod_ = mVol;
    }
    engine_.bus(k_, out, low, n);
    const float dv = (volNow_ - vol0) / (float)n;
    for (int i = 0; i < n; ++i) { const float y = out[i] * (vol0 + dv * (float)(i + 1)); out[i] = fabsf(y) < 1e-15f ? 0.f : limit(y); }
  }

  struct Slot { int src = 0, dst = 0; float amt = 0.f; };
  float k_[kParams];
  E engine_;
  mpc::dsp::ADSR amp_;
  mpc::dsp::SVF f1_, f2_;
  sxl::Lfo l1_, l2_, draw_;
  Slot slot_[sxl::kSlots];
  float steps_[sxl::kSteps] = {}, mod_[sxl::kMaxEngineDest] = {};
  uint8_t note_[16] = {};
  int n_ = 0, key_ = -1, last_ = -1, play_ = -1, template_ = -1, length_ = 0;
  float cur_ = 60.f, target_ = 60.f, step_ = 0.f, vel_ = 1.f, velNow_ = 1.f, fenv_ = 0.f, random_ = 0.f, volMod_ = 1.f, fade_ = 1.f;
  float bend_ = 0.f, bendNow_ = 0.f, cutNow_ = 14.f, volNow_ = .5f, wheel_ = 0.f, pressure_ = 0.f, bpm_ = 120.f;
  uint32_t count_ = 0;
  bool sustained_ = false, pedal_ = false, kill_ = false, rise_ = false, fresh_ = false, any_ = false, uses_[3] = {}, snapLfos_ = true, started_ = false;
};

// ---- the plugin around a voice: everything the Tracker calls
template <class E> struct Plugin {
  using V = Voice<E>;
  static V& v(void* p) { return *static_cast<V*>(p); }
  static void metadata(const void* patch, void* b) {
    float play = 0.f;
    if (E::kPoly > 1 && patch) host->patch_get_param_value(patch, E::kParams + cPlay, &play);
    host->meta_set_info(b, 1, true, false, whole(play) == 2 ? E::kPoly : 1);
    host->meta_set_param_count(b, V::kParams);
    for (int i = 0; i < V::kParams; ++i) {
      const ParamInfo p = V::info(i);
      const PsynParamDesc d = {p.name, p.def, p.lo, p.hi, 1, p.curve, 0, p.choice, 0xFF, (uint8_t)(E::kPoly > 1 && i == E::kParams + cPlay), 0};
      host->meta_set_param(b, i, &d);
    }
    E::pages(b);
    page(b, "Filter", "Filter", E::kParams + cFilter, cFTrig - cFilter + 1);
    page(b, "Amplifier", "Amp", E::kParams + cAttack, cVolume - cAttack + 1);
    page(b, "Modulation", "Mod", E::kParams + cL1Shape, kNumCommon - cL1Shape);
    page(b, "Voice", "Voice", E::kParams + cPlay, cBend - cPlay + 1);
    E::macros(b);
  }
  static void page(void* b, const char* name, const char* brief, int first, int count) {
    PsynLayoutElement e[40];
    for (int i = 0; i < count; ++i) e[i] = {1, 0, (int16_t)(first + i)};
    host->meta_add_flat_section(b, name, brief, e, count);
  }
  static void macro(void* b, int i, const char* name, int param, float amount) {
    PsynMacroDesc d = {};
    d.display_name = name; d.modifier_count = 1; d.bipolar = 1;
    for (auto& m : d.modifiers) m.param_id = -1;
    d.modifiers[0].param_id = (int16_t)param; d.modifiers[0].amount = amount;
    host->meta_set_default_macro(b, i, &d);
  }
  static int format(const void* patch, int id, float x, char* out, int size) {
    if (!out || size < 2 || id < 0 || id >= V::kParams) return 0;
    Text t(out, size);
    if (id < E::kParams) { E::format(id, x, t); return t.n; }
    const int c = id - E::kParams, n = whole(x);
    static const char* const runs = "Free|Trig|One Shot|Sync|Sync Trig|Sync One";
    switch (c) {
      case cFilter: t.pick(n, "LP 24|LP 12|Band|High"); break;
      case cCutoff: if (x < 1000.f) t.i(n).s(" Hz"); else t.dec(x * .001f, 1).s(" kHz"); break;
      case cFAttack: case cFDecay: case cFRelease: case cAttack: case cDecay: case cRelease: case cGlide: case cFadeIn:
        if (x < 1000.f) t.i(n).s(" ms"); else t.dec(x * .001f, 1).s(" s"); break;
      case cFTrig: t.pick(n, "As Play|Every"); break;
      case cPlay: t.pick(n, "Mono|Legato|Poly"); break;
      case cOctave: t.plus(x); break;
      case cFine: t.plus(x).s(" ct"); break;
      case cBend: t.i(n).s(" st"); break;
      case cEnvAmt: t.plus(x).s("%"); break;
      case cL1Shape: case cL2Shape: t.pick(n, "Sine|Tri|Saw Up|Saw Down|Square|S+H|Random|Pluck"); break;
      case cL1Run: case cL2Run: case cDRun: t.pick(n, runs); break;
      case cL1Rate: case cL2Rate: case cDRate: {
        float run = kCommon[c + 1].def;
        if (patch) host->patch_get_param_value(patch, id + 1, &run);
        const float hz = sxl::hzOf(x);
        if (sxl::inBeats(whole(run))) t.s(sxl::kDivs[sxl::divOf(x)].name);
        else if (hz < 9.95f) t.dec(hz, hz < 1.f ? 2 : 1).s(" Hz"); else t.i(whole(hz)).s(" Hz");
        break;
      }
      case cTemplate: t.pick(n, "Custom|Flat|Ramp Up|Ramp Down|Triangle|Sine|Stairs|Gate|Wub|Growl|Zigzag|Random"); break;
      case cSteps: t.i(n); break;
      default:
        if (c >= cSlot0) {
          const int k = (c - cSlot0) % 3;
          if (k == 0) t.pick(n, "Off|LFO 1|LFO 2|Step LFO|Filter Env|Amp Env|Velocity|Key|Wheel|Pressure|Random");
          else if (k == 1) { if (n < sxl::kDstEngine) t.pick(n, "Off|Cutoff|Resonance|Pitch|Volume|LFO 1 Rate|LFO 2 Rate|Step Rate"); else t.pick(n - sxl::kDstEngine, E::kDestNames); }
          else t.plus(x).s("%");
        } else t.i(n).s("%");
    }
    return t.n;
  }
  static const PsynPluginApi* api(const PsynHostApi* h) {
    host = h;
    static PsynPluginApi a;
    a = {};
    a.create_metadata = metadata;
    a.format_param = format;
    a.create_voice = [](int) -> void* { void* m = host->slot_alloc(sizeof(V), 8); return m ? new (m) V() : nullptr; };
    a.destroy_voice = [](void* p) { if (p) host->slot_free(p); };
    a.voice_set_patch = [](void* p, void* patch) { v(p).patch = patch; };
    a.voice_on_midi_event = [](void* p, const PsynVoiceContext* c, const PsynMidiEvent* e) { v(p).midi(c, *e); };
    a.voice_on_param_change = [](void*, int, bool, float) {};  // read once a block
    a.voice_render_audio = [](void* p, const PsynVoiceContext* c, float* l, float* r, float* const*, int) {
      v(p).render(c, l);
      if (r && r != l) memcpy(r, l, sizeof(float) * kBlock);
    };
    a.voice_render_post_process = [](void*, const PsynVoiceContext*, float*, float*) {};
    a.voice_render_graph = [](void*, float* o, int n) { for (int i = 0; i < n; ++i) { const float x = (float)i / (float)n; o[i] = .55f * sinf(6.2831853f * x) + .45f * (2.f * x - 1.f); } };
    a.voice_is_active = [](void* p) { return v(p).active(); };
    a.voice_handles_note = [](void* p, uint8_t n) { return v(p).plays(n); };
    a.voice_handles_any_note = [](void* p) { return v(p).holds(); };
    a.voice_get_last_note = [](void* p) { return v(p).last(); };
    a.voice_get_current_velocity = [](void* p, float* o) { if (!v(p).active()) return false; *o = v(p).velocity(); return true; };
    a.voice_clear_previous_notes = [](void* p) { v(p).forgetOthers(); };
    a.voice_reset = [](void* p) { v(p).silence(); };
    a.voice_tick_idle = [](void* p, const PsynVoiceContext* c) { v(p).idle(c); };
    return &a;
  }
};
}  // namespace tw

#if defined(__arm__)
// The compiler's own maths helpers name these; without them the whole exception unwinder comes along. Nothing here throws.
extern "C" { void __aeabi_unwind_cpp_pr0() {} void __aeabi_unwind_cpp_pr1() {} void __aeabi_unwind_cpp_pr2() {} }
#endif
