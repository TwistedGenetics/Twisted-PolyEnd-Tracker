// Prints rollers/presets.json from the MPC Sample version's own preset tables. Built with its source and the MPC kit:
//   g++ -std=c++17 -w -I<mpc kit>/framework -I<Rollers_Bass>/mpc-sample/Rollers/src tools/rollers_presets.cpp <mpc kit>/framework/*.cpp
#include "Rollers.cpp"
#include <cstdio>
int main() {
  printf("{\n");
  for (int p = 0; p < kNumPresets; ++p) {
    const std::vector<float> s = soundOf(p), f = filterOf(p), m = modOf(p).values(); const float* x = kPresets[p].x;
    std::vector<float> v = {s[kBlend], s[kDetune], s[kMode], s[kVoices], s[kDrift], s[kSubShape], x[xSubLevel], x[xSubDirt], s[kDrop], s[kDropTime], x[xType], s[kDrive], s[kCrunch], x[xBite], x[xGrowl], x[xSquash],
      s[kFiltType], s[kCutoff], s[kReso], s[kEnvAmt], s[kEnvVel], f[4], f[0], f[1], f[2], f[3], f[5], s[kAttack], s[kDecay], s[kSustain], s[kRelease], s[kVelocity], s[kVolume], s[kPlay], s[kGlide], 0, 0, 2,
      m[sxl::kL1Shape], m[sxl::kL1Rate], m[sxl::kL1Run], m[sxl::kL1Phase], m[sxl::kL2Shape], m[sxl::kL2Rate], m[sxl::kL2Run], m[sxl::kL2Phase], m[sxl::kFadeIn], m[sxl::kTemplate], m[sxl::kDLength], m[sxl::kDSmooth], m[sxl::kDRate], m[sxl::kDRun], m[sxl::kDPhase]};
    for (int i = 0; i < 18; ++i) v.push_back(m[sxl::kSlot0 + i]);
    printf("\"%s\": [", kPresets[p].name); for (size_t i = 0; i < v.size(); ++i) printf("%s%.7g", i ? ", " : "", v[i]); printf("]%s\n", p + 1 < kNumPresets ? "," : "");
  }
  printf("}\n");
}
