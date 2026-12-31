// Stands in for the MPC plugin kit, so an MPC effect's own source file builds unchanged as a Tracker effect.
// Holds the knob values and nothing else: names and value texts are the Tracker's business.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace std {
struct tw_string { tw_string() {} tw_string(const char*) {} };
static inline tw_string operator+(const char*, const tw_string&) { return tw_string(); }
static inline tw_string operator+(const tw_string&, const char*) { return tw_string(); }
static inline tw_string tw_to_string(int) { return tw_string(); }
template <class T> struct tw_vector { template <class U> void push_back(const U&) {} };
}
#define string tw_string
#define to_string tw_to_string
#define vector tw_vector
#ifndef TW_REFERENCE  // the reference build for the tests keeps the original's double precision
#define double float
#define int64_t int32_t
#endif
#define override  // no virtual calls: a plugin file can't hold their tables

#define MPC_FOURCC(a, b, c, d) 0
#define MPC_PLUGIN_ENTRY(x)

namespace mpc {
struct PluginInfo { const char *name, *vendor; int uniqueId, version, numInputs, numOutputs, tailSamples; bool isInstrument; };
struct Transport { bool valid, tempoValid, playing, ppqValid; double bpm, ppqPos; };
struct ProcessContext { Transport transport; const float* inputs[2]; float* outputs[2]; int numFrames; };
struct Param { float lo, hi, def; };
static inline Param floatParam(const char*, const char*, float lo, float hi, float def, const char*, int) { return Param{lo, hi, def}; }
template <class V> static inline Param choiceParam(const char*, const char*, const V&, int def) { return Param{0.f, 1000.f, (float)def}; }
class Plugin {
 public:
  explicit Plugin(const PluginInfo&) : count_(0) {}
  void addParam(const Param& p) { if (count_ < 16) { range_[count_] = p; value_[count_++] = p.def; } }
  void setValue(int i, float v) { if (i >= 0 && i < count_) value_[i] = v < range_[i].lo ? range_[i].lo : (v > range_[i].hi ? range_[i].hi : v); }
  int numParams() const { return count_; }
 protected:
  float get(int i) const { return value_[i]; }
  int getInt(int i) const { return (int)(value_[i] + (value_[i] < 0.f ? -.5f : .5f)); }
 private:
  Param range_[16];
  float value_[16];
  int count_;
};
}
