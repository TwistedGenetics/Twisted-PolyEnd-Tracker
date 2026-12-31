// Plays a synth port and the MPC Sample's own plugin side by side, note for note.
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "mpc_vst2_abi.h"
#include "psyn_plugin.h"
static float values[256]; static int count; static PsynParamDesc desc[256]; static int pages, shown[256];
static const PsynHostApi hostApi = [] { PsynHostApi h{}; h.api_version = 1; h.sample_rate = 44100; h.block_size = 128;
  h.slot_alloc = [](size_t n, size_t) -> void* { void* p = malloc(n); memset(p, 0xA5, n); return p; }; h.slot_free = [](void* p) { free(p); };
  h.patch_get_param_value = h.patch_get_param_final_value = [](const void*, int i, float* o) { if (i < 0 || i >= count) return false; *o = values[i]; return true; };
  h.meta_set_info = [](void*, int, bool, bool, int) {}; h.meta_set_param_count = [](void*, int n) { count = n; };
  h.meta_set_param = [](void*, int i, const PsynParamDesc* d) { desc[i] = *d; }; h.meta_set_default_macro = [](void*, int, const PsynMacroDesc*) {};
  h.meta_add_flat_section = [](void*, const char*, const char*, const PsynLayoutElement* e, int n) { ++pages; for (int i = 0; i < n; ++i) ++shown[e[i].id]; }; return h; }();
extern "C" {
static const PsynPluginApi* api; static void* voice; static int patch;
int port_open(const char* so) { void* l = dlopen(so, RTLD_NOW); if (!l) { puts(dlerror()); return 0; } api = ((PsynEntryFn)dlsym(l, "psyn_plugin_entry"))(&hostApi); int b; pages = 0; voice = nullptr; memset(shown, 0, sizeof(shown)); api->create_metadata(nullptr, &b); for (int i = 0; i < count; ++i) if (shown[i] != 1) return -i - 1; return count * 100 + pages; }
void port_new() { if (voice) api->destroy_voice(voice); voice = api->create_voice(0); api->voice_set_patch(voice, &patch); }
void port_set(int i, float v) { values[i] = v; }
void port_desc(int i, float* o) { o[0] = desc[i].default_value; o[1] = desc[i].min_value; o[2] = desc[i].max_value; o[3] = desc[i].is_enum; }
const char* port_name(int i) { return desc[i].display_name; }
const char* port_text(int i, float v) { static char b[32]; memset(b, 0x7E, 32); const int n = api->format_param(&patch, i, v, b, 24); return n == (int)strnlen(b, 32) && n > 0 && n < 24 ? b : "BAD"; }
void port_run(const int* ev, int n, float* out, int blocks, float bpm) {  // ev: block, status, a, b
  PsynVoiceContext c{bpm, 2}; int k = 0;
  for (int b = 0; b < blocks; ++b) {
    for (; k < n && ev[4 * k] == b; ++k) { PsynMidiEvent e{}; e.type = ev[4 * k + 1] == 0x90 ? PSYN_MIDI_NOTE_ON : ev[4 * k + 1] == 0x80 ? PSYN_MIDI_NOTE_OFF : ev[4 * k + 1] == 0xE0 ? PSYN_MIDI_PITCH_BEND : PSYN_MIDI_CONTROL_CHANGE; e.data1 = ev[4 * k + 2]; e.data2 = ev[4 * k + 3]; if (e.type == PSYN_MIDI_PITCH_BEND) e.pitch_bend = (ev[4 * k + 3] << 7 | ev[4 * k + 2]) - 8192; api->voice_on_midi_event(voice, &c, &e); }
    float r[128]; api->voice_render_audio(voice, &c, out + 128 * b, r, nullptr, 0);
  }
}
int port_active() { return api->voice_is_active(voice) | api->voice_handles_any_note(voice) << 1; }
static VstTimeInfo t; static AEffect* e;
static VstIntPtr vstHost(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { return op == audioMasterVersion ? 2400 : op == audioMasterGetTime ? (VstIntPtr)&t : 0; }
int mpc_open(const char* so) { void* l = dlopen(so, RTLD_NOW); if (!l) { puts(dlerror()); return 0; } e = ((AEffect * (*)(audioMasterCallback)) dlsym(l, "VSTPluginMain"))(vstHost); e->dispatcher(e, effOpen, 0, 0, nullptr, 0); e->dispatcher(e, effSetSampleRate, 0, 0, nullptr, 44100); e->dispatcher(e, effSetBlockSize, 0, 128, nullptr, 0); return 1; }
void mpc_run(int program, const int* ev, int n, float* out, int blocks, float bpm) {
  e->dispatcher(e, effMainsChanged, 0, 0, nullptr, 0); e->dispatcher(e, effSetProgram, 0, program, nullptr, 0); e->dispatcher(e, effMainsChanged, 0, 1, nullptr, 0);
  t.tempo = bpm; t.flags = kVstTempoValid; int k = 0;
  for (int b = 0; b < blocks; ++b) {
    for (; k < n && ev[4 * k] == b; ++k) { VstMidiEvent m{}; m.type = kVstMidiType; m.byteSize = sizeof(m); m.midiData[0] = (char)ev[4 * k + 1]; m.midiData[1] = (char)ev[4 * k + 2]; m.midiData[2] = (char)ev[4 * k + 3]; VstEvents v{}; v.numEvents = 1; v.events[0] = (VstEvent*)&m; e->dispatcher(e, effProcessEvents, 0, 0, &v, 0); }
    float l[128] = {}, r[128] = {}; float* o[2] = {l, r}; e->processReplacing(e, nullptr, o, 128); memcpy(out + 128 * b, l, sizeof(l));
  }
}
}
