// Hoover as a playable Tracker+ synth (.psyn). The oscillator (upstream/hoover_dsp.h) and the LFOs are the MPC Sample version's own
// files, unchanged; what is around them is shared/psyn/synth_voice.h. In REESE the sub goes round Drive and the filter.
#define HOOVER_SAMPLE_RATE 44100.f
#include "synth_voice.h"
#include "hoover_dsp.h"

namespace {
struct HooverEngine {
  enum { kCharacter = 0, kDetune, kDive, kDiveTime, kPwm, kPwmRate, kChorus, kSub, kDrive, kDrift, kParams };
  static constexpr int kDests = 6, kPoly = 4;
  static constexpr const char* kDestNames = "Detune|Dive|PWM|Chorus|Sub|Drive";
  static const tw::ParamInfo table[kParams];

  static void format(int i, float x, tw::Text& t) {
    if (i == kCharacter) t.pick(tw::whole(x), "Hoover|Mentasm|Reese|Rave");
    else if (i == kDive) t.plus(x).s(" st");
    else t.i(tw::whole(x)).s("%");
  }
  static void pages(void* b) { tw::Plugin<HooverEngine>::page(b, "Oscillator", "Osc", kCharacter, kParams); }
  static void macros(void* b) {
    using P = tw::Plugin<HooverEngine>;
    P::macro(b, 0, "Cutoff", kParams + tw::cCutoff, .5f);
    P::macro(b, 1, "Detune", kDetune, .5f);
    P::macro(b, 2, "Drive", kDrive, .5f);
    P::macro(b, 3, "Chorus", kChorus, .5f);
    P::macro(b, 4, "PWM", kPwm, .5f);
    P::macro(b, 5, "Sub", kSub, .5f);
  }

  void reset(const float* k) { eng_.reset(); knobs(k); pos_ = kFill; mode_ = want_; fadeIn_ = false; }
  void knobs(const float* k) {
    hoover::Params& p = eng_.params;
    want_ = tw::whole(k[kCharacter]);
    p.detune = k[kDetune] * .01f;
    p.dive = k[kDive] * (1.f / 24.f);
    p.diveTime = k[kDiveTime] * .01f;
    p.pwm = k[kPwm] * .01f;
    p.pwmRate = k[kPwmRate] * .01f;
    p.chorus = k[kChorus] * .01f;
    p.sub = k[kSub] * .01f;
    p.drive = k[kDrive] * .01f;
    p.drift = k[kDrift] * .01f;
    p.transpose = 0.f;
  }
  void trigger(bool fresh) { eng_.trigger(0, fresh); if (fresh) { pos_ = kFill; mode_ = want_; fadeIn_ = false; } }
  // The engine moves its drift once per call, so it always gets 64 samples, as on the synth and the MPC.
  void render(const float*, float note, const float* m, float* out, float* clean, int n) {
    for (int i = 0; i < n; ++i) {
      if (pos_ >= kFill) fill(note, m);
      out[i] = out_[pos_];
      clean[i] = sub_[pos_++];
    }
  }
  void bus(const float*, float* out, const float* low, int n) { for (int i = 0; i < n; ++i) out[i] += low[i]; }

 private:
  static constexpr int kFill = 64;
  void fill(float note, const float* m) {
    eng_.params.mode = mode_;
    for (int d = 0; d < hoover::kNumModDest; ++d) eng_.mod[d][0] = m[d];
    if (mode_ == hoover::kModeReese) eng_.renderSplit(0, note, out_, sub_, kFill);
    else { eng_.render(0, note, out_, kFill); for (float& s : sub_) s = 0.f; }
    const bool swap = want_ != mode_;  // a new Character: this block fades out, the next one in
    if (swap || fadeIn_)
      for (int i = 0; i < kFill; ++i) { const float x = (i + 1) * (1.f / kFill), g = swap ? 1.f - x : x; out_[i] *= g; sub_[i] *= g; }
    fadeIn_ = swap; mode_ = want_; pos_ = 0;
  }
  hoover::Engine eng_;
  float out_[kFill], sub_[kFill];
  int pos_ = kFill, mode_ = 0, want_ = 0;
  bool fadeIn_ = false;
};
const tw::ParamInfo HooverEngine::table[] = {
    {"Character", 1, 0, 3, tw::kLin, 1}, {"Detune", 45, 0, 100, tw::kLin, 0}, {"Dive", 12, -24, 24, tw::kLin, 1}, {"Dive Time", 35, 0, 100, tw::kLin, 0},
    {"PWM", 60, 0, 100, tw::kLin, 0}, {"PWM Rate", 30, 0, 100, tw::kLin, 0}, {"Chorus", 50, 0, 100, tw::kLin, 0}, {"Sub", 25, 0, 100, tw::kLin, 0},
    {"Drive", 12, 0, 100, tw::kLin, 0}, {"Drift", 30, 0, 100, tw::kLin, 0}};
}  // namespace

extern "C" const PsynPluginApi* psyn_plugin_entry(const PsynHostApi* h) { return tw::Plugin<HooverEngine>::api(h); }
