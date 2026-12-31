// Rollers as a playable Tracker+ synth (.psyn). The oscillator (upstream/rollers.h), the squash stage and the LFOs are the MPC
// Sample version's own files, unchanged; what is around them is shared/psyn/synth_voice.h.
#define ROLLERS_SAMPLE_RATE 44100.f
#include "synth_voice.h"
#include "rollers.h"
#include "squash.h"

namespace {
struct RollersEngine {
  // Numbers are saved in presets and projects: add at the end of the engine's list only with a new plugin name.
  enum { kBlend = 0, kDetune, kMode, kVoices, kDrift, kSub, kSubLevel, kSubDirt, kDrop, kDropTime, kType, kDrive, kCrunch, kBite, kGrowl, kSquash, kParams };
  static constexpr int kDests = 7, kPoly = 1;
  static constexpr const char* kDestNames = "Blend|Detune|Drive|Crunch|Bite|Growl|Sub Level";
  static const tw::ParamInfo table[kParams];

  static void format(int i, float x, tw::Text& t) {
    const int n = tw::whole(x);
    switch (i) {
      case kMode: t.pick(n, "Sub|Reese|Sub+Reese|Hoover"); break;
      case kVoices: t.i(n); break;
      case kSub: t.pick(n, "Sine|Triangle|Fold"); break;
      case kType: t.pick(n, "Warm|Hard|Fold|Fuzz"); break;
      default: t.i(n).s("%");
    }
  }
  static void pages(void* b) {
    tw::Plugin<RollersEngine>::page(b, "Oscillator", "Osc", kBlend, kDropTime + 1);
    tw::Plugin<RollersEngine>::page(b, "Shaper", "Dirt", kType, kSquash - kType + 1);
  }
  static void macros(void* b) {
    using P = tw::Plugin<RollersEngine>;
    P::macro(b, 0, "Cutoff", kParams + tw::cCutoff, .5f);
    P::macro(b, 1, "Blend", kBlend, .5f);
    P::macro(b, 2, "Drive", kDrive, .5f);
    P::macro(b, 3, "Detune", kDetune, .5f);
    P::macro(b, 4, "Squash", kSquash, .5f);
    P::macro(b, 5, "Growl", kGrowl, .5f);
  }

  void reset(const float* k) { osc_ = Rollers(); osc_.init(); knobs(k); squash_ = Squash(); squash_.amount = k[kSquash] * .01f; }
  void knobs(const float* k) {
    using tw::whole;
    osc_.setParam(Rollers::kBlend, whole(k[kBlend] * 10.23f));
    osc_.setParam(Rollers::kDetune, whole(k[kDetune] * 10.23f));
    osc_.setParam(Rollers::kSubShape, whole(k[kSub]));
    osc_.setParam(Rollers::kDrop, whole(k[kDrop]));
    osc_.setParam(Rollers::kDropTime, whole(k[kDropTime]));
    osc_.setParam(Rollers::kVoices, whole(k[kVoices]));
    osc_.setParam(Rollers::kDrift, whole(k[kDrift]));
    osc_.setParam(Rollers::kDrive, whole(k[kDrive]));
    osc_.setParam(Rollers::kCrunch, whole(k[kCrunch]));
    osc_.setParam(Rollers::kMode, whole(k[kMode]));
  }
  void trigger(bool) { osc_.noteOn(); }
  void render(const float* k, float note, const float* m, float* out, float* clean, int n) {
    osc_.setMod(m[0], m[1], m[2], m[3]);
    osc_.setPitch(440.f * exp2f((note - 69.f) * (1.f / 12.f)) * (1.f / tw::kRate));
    osc_.setGrit(tw::whole(k[kType]), k[kBite] * .01f + m[4], k[kGrowl] * .01f + m[5], k[kSubLevel] * .02f + 2.f * m[6], k[kSubDirt] * .01f, (uint32_t)n);
    osc_.process(out, clean, (uint32_t)n);
  }
  void bus(const float* k, float* out, const float* low, int n) { squash_.process(out, low, n, k[kSquash] * .01f); }

 private:
  Rollers osc_;
  Squash squash_;
};
const tw::ParamInfo RollersEngine::table[] = {
    {"Blend", 55, 0, 100, tw::kLin, 0}, {"Detune", 38, 0, 100, tw::kLin, 0}, {"Mode", 2, 0, 3, tw::kLin, 1}, {"Saws", 3, 2, 4, tw::kLin, 1},
    {"Drift", 30, 0, 100, tw::kLin, 0}, {"Sub Shape", 0, 0, 2, tw::kLin, 1}, {"Sub Level", 50, 0, 100, tw::kLin, 0}, {"Sub Dirt", 15, 0, 100, tw::kLin, 0},
    {"Pitch Drop", 10, 0, 100, tw::kLin, 0}, {"Drop Time", 20, 0, 100, tw::kLin, 0}, {"Drive Type", 0, 0, 3, tw::kLin, 1}, {"Drive", 30, 0, 100, tw::kLin, 0},
    {"Crunch", 0, 0, 100, tw::kLin, 0}, {"Bite", 20, 0, 100, tw::kLin, 0}, {"Growl", 0, 0, 100, tw::kLin, 0}, {"Squash", 45, 0, 100, tw::kLin, 0}};
}  // namespace

extern "C" const PsynPluginApi* psyn_plugin_entry(const PsynHostApi* h) { return tw::Plugin<RollersEngine>::api(h); }
