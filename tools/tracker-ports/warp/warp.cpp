// PTFX_NAME: Warp
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO, IMX_ONLY
// PTFX_SCRATCH: 4096

// Warp, the morphing bass filter, for the Tracker's Sample Editor. upstream/WarpFX.cpp is the MPC Sample version's own file,
// unchanged; shared/mpc_plugin.h stands in for the MPC's plugin kit. Motion counts its beats from the start of the selection.
// Only here: "To" and "Over" slide Morph across the sample once (Morph -> To).

#include "../shared/tracker_math.h"
#include "../shared/mpc_plugin.h"
#include "WarpFX.cpp"

const PluginParam PLUGIN_PARAMS[9] = {
    PTFX_PARAM_INT("Morph", 0.0f, 100.0f, 30.0f, 1.0f, "%"),
    PTFX_PARAM_INT("To", 0.0f, 100.0f, 100.0f, 1.0f, "%"),
    PTFX_PARAM_LIST("Over", 0, "Off|1 beat|2 beats|1 bar|2 bars|4 bars|8 bars"),
    PTFX_PARAM_INT("Warp", 0.0f, 100.0f, 75.0f, 1.0f, "%"),
    PTFX_PARAM_LIST("Shape", 0, "TALK|ACID|RIP|COMB|PHASE|METAL|MELT|TWIST"),
    PTFX_PARAM_LIST("Motion", 0, "OFF|ENV|2 BARS|1 BAR|1/2|1/4|1/8|1/8 T|1/16|RANDOM|STEPS"),
    PTFX_PARAM_INT("Freq", -24.0f, 24.0f, 0.0f, 1.0f, "st"),
    PTFX_PARAM_INT("Drive", 0.0f, 100.0f, 25.0f, 1.0f, "%"),
    PTFX_PARAM_INT("BPM", 60.0f, 220.0f, 174.0f, 1.0f, "")
};

struct TwPlace {};
inline void* operator new(size_t, void* p, TwPlace) { return p; }

static WarpFX* s_fx;
static float s_from, s_to, s_over, s_bpm;
static uint32_t s_frames;

extern "C" void plugin_init(void* mem, uint32_t size, const PtfxHostApi* host) {
  static_assert(sizeof(WarpFX) + 16 <= 4096, "working memory too small");
  s_host = host;
  s_from = 30.f; s_to = 100.f; s_over = 0.f; s_bpm = 174.f; s_frames = 0;
  s_fx = 0;
  if (!mem || size < sizeof(WarpFX) + 16) return;
  s_fx = new ((void*)(((uintptr_t)mem + 15u) & ~(uintptr_t)15u), TwPlace()) WarpFX();
  s_fx->reset();
}

extern "C" void plugin_set_param(uint8_t index, float v) {
  if (!s_fx) return;
  switch (index) {
    case 0: s_from = v; s_fx->setValue(kMorph, v); break;
    case 1: s_to = v; break;
    case 2: {
      static const float beats[7] = {0.f, 1.f, 2.f, 4.f, 8.f, 16.f, 32.f};
      const int n = (int)(v + .5f);
      s_over = beats[n < 0 ? 0 : (n > 6 ? 6 : n)];
      break;
    }
    case 3: s_fx->setValue(kWarp, v); break;
    case 4: s_fx->setValue(kShape, v); break;
    case 5: s_fx->setValue(kMotion, v); break;
    case 6: s_fx->setValue(kFreq, v); break;
    case 7: s_fx->setValue(kDrive, v); break;
    case 8: s_bpm = v < 60.f ? 60.f : v; break;
  }
}

extern "C" int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
  if (!in || !out || !in[0] || !out[0] || !s_fx) return 0;
  const int16_t* r = channels > 1 && in[1] ? in[1] : in[0];
  float a[2][64], b[2][64];
  for (uint32_t p = 0; p < samples;) {
    uint32_t n = 64u - (s_frames & 63u);  // always the same steps, wherever the Tracker cuts its blocks
    if (n > samples - p) n = samples - p;
    for (uint32_t i = 0; i < n; i++) {
      a[0][i] = (float)in[0][p + i] * (1.f / 32768.f);
      a[1][i] = (float)r[p + i] * (1.f / 32768.f);
    }
    mpc::ProcessContext c = {};
    c.transport.valid = c.transport.tempoValid = c.transport.playing = c.transport.ppqValid = true;
    c.transport.bpm = s_bpm;
    c.transport.ppqPos = (float)s_frames * (1.f / 44100.f) * (s_bpm * (1.f / 60.f));
    c.inputs[0] = a[0]; c.inputs[1] = a[1];
    c.outputs[0] = b[0]; c.outputs[1] = b[1];
    c.numFrames = (int)n;
    if (s_over > 0.f) {
      const float x = (float)c.transport.ppqPos / s_over;
      s_fx->setValue(kMorph, s_from + (s_to - s_from) * (x > 1.f ? 1.f : x));
    }
    s_fx->process(c);
    for (uint32_t i = 0; i < n; i++) {
      if (channels > 1 && out[1]) { out[0][p + i] = to_pcm(b[0][i]); out[1][p + i] = to_pcm(b[1][i]); }
      else out[0][p + i] = to_pcm(.5f * (b[0][i] + b[1][i]));
    }
    p += n; s_frames += n;
  }
  return (int32_t)samples;
}
