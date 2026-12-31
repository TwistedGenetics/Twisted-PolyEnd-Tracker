// PTFX_NAME: Horizon
// PTFX_AUTHOR: Twisted
// PTFX_FLAGS: EFFECT, STEREO, IMX_ONLY
// PTFX_SCRATCH: 655360

// Horizon (Super-Massive) for the Tracker's Sample Editor: the same engine as the microKORG 2 and MPC Sample versions, at 44.1 kHz.
// upstream/ holds unchanged copies. One line is altered while building (tools/build.py): the length of the delay lines,
// because an effect has 640 KB here and the original takes 1 MB. Longest delay 800 ms instead of 1250.

#include "../shared/tracker_math.h"

#define HORIZON_SAMPLE_RATE 44100.f
#define HORIZON_SMOOTH
#define HORIZON_LINE_LEN 36864
#include "horizon_engine.h"

const PluginParam PLUGIN_PARAMS[11] = {
    PTFX_PARAM_LIST("Mode", 1, "Room|Hall|Halo|Swell|Abyss|EchoVerb|Orbit|Prism|Pong|Dub"),
    PTFX_PARAM_INT("Time", 10.0f, 800.0f, 400.0f, 5.0f, "ms"),
    PTFX_PARAM_LIST("Sync", 0, "Off|1/32|1/16T|1/16|1/8T|1/16D|1/8|1/4T|1/8D|1/4|1/2T|1/4D|1/2|1/2D"),
    PTFX_PARAM_INT("BPM", 60.0f, 220.0f, 174.0f, 1.0f, ""),
    PTFX_PARAM_INT("Fdback", 0.0f, 100.0f, 70.0f, 1.0f, "%"),
    PTFX_PARAM_INT("Warp", 0.0f, 100.0f, 60.0f, 1.0f, "%"),
    PTFX_PARAM_INT("Density", 0.0f, 100.0f, 70.0f, 1.0f, "%"),
    PTFX_PARAM_INT("Mod", 0.0f, 100.0f, 30.0f, 1.0f, "%"),
    PTFX_PARAM_INT("Tone", -100.0f, 100.0f, 0.0f, 1.0f, ""),
    PTFX_PARAM_INT("Mix", -100.0f, 100.0f, 35.0f, 1.0f, "%"),
    PTFX_PARAM_LIST("Tail", 3, "Cut|0.5 s|1 s|2 s|4 s|8 s")
};

static_assert(horizon::kMemBytes <= 655360, "delay memory over the effect's working memory");
static const int kChunk = 64;  // as the MPC version, so the two can be compared sample for sample

static horizon::Engine s_engine;
static float s_time, s_bpm;
static int s_sync;
static uint32_t s_tail, s_tail_done;
static uint8_t s_ready, s_primed;

static void set_time(void) {
  static const float beats[14] = {0.f, .125f, 1.f / 6.f, .25f, 1.f / 3.f, .375f, .5f, 2.f / 3.f, .75f, 1.f, 4.f / 3.f, 1.5f, 2.f, 3.f};
  float ms = s_sync ? beats[s_sync] * 60000.f / s_bpm : s_time;
  while (ms > 800.f) ms *= .5f;  // halve until it fits: stays on the beat
  s_engine.setTimeMs(ms);
}

extern "C" void plugin_init(void* mem, uint32_t size, const PtfxHostApi* host) {
  s_host = host;
  s_ready = mem && size >= horizon::kMemBytes;
  s_primed = 0; s_tail = s_tail_done = 0;
  s_time = 400.f; s_bpm = 174.f; s_sync = 0;
  if (!s_ready) return;
  s_engine = horizon::Engine();
  s_engine.init((int16_t*)mem);
  s_engine.clearMemory();
}

extern "C" void plugin_set_param(uint8_t index, float v) {
  if (!s_ready) return;
  const int n = (int)(v + .5f);
  switch (index) {
    case 0: s_engine.setMode(n); break;
    case 1: s_time = v; set_time(); break;
    case 2: s_sync = n < 0 ? 0 : (n > 13 ? 13 : n); set_time(); break;
    case 3: s_bpm = v < 60.f ? 60.f : v; set_time(); break;
    case 4: s_engine.setFeedback(v * .01f); break;
    case 5: s_engine.setWarp(v * .01f); break;
    case 6: s_engine.setDensity(v * .01f); break;
    case 7: s_engine.setMod(v * .01f); break;
    case 8: s_engine.setTone(v * .01f); break;
    case 9: s_engine.setMix(v * .01f); break;
    case 10: {
      static const uint32_t len[6] = {0u, 22050u, 44100u, 88200u, 176400u, 352800u};
      s_tail = len[n < 0 ? 0 : (n > 5 ? 5 : n)];
      if (s_host->set_extra_samples) s_host->set_extra_samples(0, s_tail);
      break;
    }
  }
}

extern "C" int32_t plugin_process_block(const int16_t** in, int16_t** out, uint32_t samples, uint8_t channels) {
  if (!out || !out[0] || !s_ready) return 0;
  if (!s_primed) { s_engine.prime(); s_primed = 1; }
  const int16_t* l = in ? in[0] : 0;
  const int16_t* r = in && channels > 1 && in[1] ? in[1] : l;
  const float fade = s_tail ? 1.f / (.25f * (float)s_tail) : 0.f;  // the last quarter of the tail fades out: no cut at the end
  float x[2 * kChunk], y[2 * kChunk];
  for (uint32_t p = 0; p < samples;) {
    const uint32_t n = samples - p < (uint32_t)kChunk ? samples - p : (uint32_t)kChunk;
    for (uint32_t i = 0; i < n; i++) {
      x[2 * i] = l ? (float)l[p + i] * (1.f / 32768.f) : 0.f;
      x[2 * i + 1] = r ? (float)r[p + i] * (1.f / 32768.f) : 0.f;
    }
    s_engine.process(x, y, n);
    for (uint32_t i = 0; i < n; i++) {
      float g = 1.f;
      if (!l) {
        const uint32_t left = s_tail > s_tail_done ? s_tail - s_tail_done : 0u;
        s_tail_done++;
        g = (float)left * fade;
        if (g > 1.f) g = 1.f;
      }
      if (channels > 1 && out[1]) {
        out[0][p + i] = to_pcm(y[2 * i] * g);
        out[1][p + i] = to_pcm(y[2 * i + 1] * g);
      } else {
        out[0][p + i] = to_pcm(.5f * (y[2 * i] + y[2 * i + 1]) * g);
      }
    }
    p += n;
  }
  return (int32_t)samples;
}
