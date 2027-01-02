#!/usr/bin/env python3
"""Twisted (TG-120): the recording itself (autoSampler.cpp) against a synthesiser, a cable, a card and a file manager that are played
here: what is sent, what is saved, where it lands, and that the project's samples are always read back."""
import os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src = open(ROOT + "/core/interface/instrumentEditor/autoSampler.cpp").read()
head = open(ROOT + "/core/interface/instrumentEditor/autoSampler.h").read().replace("  private:\n", "  public:\n")
strip = lambda t: re.sub(r'^#include "(?!autoSample\.h|autoSampler\.h|KeyZones\.h).*\n|^#include <cr_.*\n', "", t, flags=re.M)
STUB = r"""
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>
#define __NOINIT(x)
#define AUDIO_CORE_RAM
#define AudioNoInterrupts()
#define AudioInterrupts()
constexpr int kSampleInstrumentsCount = 48, SAMPLE_NAME_SIZE = 31, MAX_16BIT = 65535; constexpr uint32_t SAMPLE_MEMORY_SIZE = 24000000; enum { playModeLoopForward = 1, envAmp = 0 };
enum { fmIdle, fmSavingImportingRecordedSound, fmReloadingSamples, fmSaveRecordedSoundEnd, fmReloadSamplesEnd, fmError, fmSaveRecordedError, fmNoOperation = 0 };
extern double now; struct elapsedMillis { double at = 0; operator uint32_t() const { return uint32_t(now - at); } elapsedMillis& operator=(int) { at = now; return *this; } };
struct strInstrument { int isActive = 0, playMode = 0, startPoint = 0, loopPoint1 = 0, loopPoint2 = 0, endPoint = 0; struct { int release = 1000; } envelope[1]; std::string name; uint32_t length = 0; }; struct Project { strInstrument instrument[48]; struct { uint8_t lastUsedInstrument = 0; } values; }; extern Project mtProject;
struct FileSystem { std::map<std::string, size_t> files; bool dirsFail = false; bool exists(const char* p) { return files.count(p); } void mkdir(int, const char* p) { if (!dirsFail) files[p] = 0; } size_t getFileSize(const char* p) { return files[p]; } void removeDirWithFiles(const char* p) { files.erase(p); } };
struct Manager { FileSystem fs; int status = fmIdle; double until = 0; int after = 0, reloads = 0, saves = 0; bool full = false; uint32_t used = 1000000; FileSystem* getFileSystem() { return &fs; } int getStatus() { if (after && now >= until) { status = after; after = 0; } return status; } int getCurrentOperation() { return 0; } void clearStatus() { status = fmIdle; } uint32_t getSampleMemorySize(int, int) { return used; } void setInstrumentStructChanged(uint8_t) {}
  bool saveRecordedSound(char* dir, char* name, int8_t slot, int16_t* l, int16_t* r, uint32_t n) { if (getStatus() != fmIdle) return false; fs.files[std::string(dir) + "/" + name + ".wav"] = full ? 100 : n * (l != r ? 4 : 2) + 44; auto& i = mtProject.instrument[slot]; i = strInstrument(); i.isActive = 1; i.name = name; i.length = n; status = fmSavingImportingRecordedSound; after = fmSaveRecordedSoundEnd; until = now + 300; saves++; return true; }
  bool reloadSamplesFromWorkspace() { if (getStatus() != fmIdle) return false; reloads++; status = fmReloadingSamples; after = fmReloadSamplesEnd; until = now + 700; return true; } }; extern Manager newFileManager;
struct AudioInput { enum InputChannels { kLeft, kRight }; };
struct Recorder { struct Config { enum Source { kUsb, kI2s }; int16_t* destinationBufferAddress; uint32_t destinationBufferSize; int destinationChannels, sourceChannels; Source source; }; Config c; bool active = false; uint32_t n = 0, from = 0, most = 0; void setConfig(Config x) { c = x; most = c.destinationBufferSize / 2 / c.destinationChannels; n = from = 0; } void record() { active = true; } void stop() { active = false; } bool isRecordingActive() { return active; } uint32_t getLength() { return n; } void setFullMemoryCallback(std::function<void()>) {}
  int16_t* getAddress(int ch) { return c.destinationBufferAddress + from + (ch && c.destinationChannels == 2 ? most : 0); } void crop(uint16_t a, uint16_t b) { const uint32_t x = uint32_t(uint32_t(a) * (float)n / MAX_16BIT), y = n - uint32_t(uint32_t(b) * (float)n / MAX_16BIT); from += x; n -= x + y; } }; extern Recorder recorder; extern int16_t externalRamSampleMemory[];
struct Sgtl5000 { enum class InputType { kLineIn }; void setInputType(InputType) {} void setLineInLevel(int) {} }; struct Radio { void enableLineInput(bool) {} }; struct Platform { Sgtl5000 c; Radio r; Sgtl5000* getCodecAudio() { return &c; } Radio* getRadio() { return &r; } }; struct TrackerImpl { Platform p; static TrackerImpl* getInstance() { static TrackerImpl t; return &t; } Platform* getPlatform() { return &p; } };
struct cSampleRecorder { enum { sourceTypeLineIn, sourceTypeMic, sourceTypeUsb }; struct { int source = 0, gainLineIn = 50; } recorderConfig; }; extern cSampleRecorder sampleRecorder;
struct Engine { int blocked = 0; void blockAllNoteOn() { blocked++; } void unblockAllNoteOn() { blocked--; } void blockDelayRefresh() {} void unblockDelayRefresh() {} void clearDelay() {} void clearReverb() {} void setLimiterSidechain(int) {} void resetLimiter() {} void setInputConfigOutsideRecorderInterfaceModule() {} }; extern Engine engine;
struct Sequencer { enum { SEQ_STATE_STOP }; enum class MuteState { kMuted, kUnmuted }; bool muted = false; int getSeqState() { return 0; } void stop() {} void setSynthMute(MuteState m) { muted = m == MuteState::kMuted; } }; extern Sequencer sequencer;
extern std::string said[2]; struct Popups { void show(int, const char* a, const char* b = "") { said[0] = a; said[1] = b; if (said[0].size() > 42 || said[1].size() > 46) { printf("too long: %s | %s\n", a, b); exit(1); } } }; extern Popups mtPopups;
void sendMidiNoteOn(uint8_t, uint8_t, uint8_t, bool); void sendMidiNoteOff(uint8_t, uint8_t, uint8_t, bool); inline const char* mtNotes[128]; namespace key_zone_store { inline void changed() {} }
using hControl = int; struct strFrameData { int placesCount; const uint16_t* places[8]; }; struct strLabelData { struct { int count, current; } dotIndicator; }; struct strControlProperties { int style, value, x, y, w, h; const uint32_t* colors; void* data; const char* text; }; struct cFrame {}; struct cLabel {}; struct cBgLabel {};
struct Display { struct Theme { const uint32_t *activeLabelsColors = nullptr, *moreButtonColors = nullptr; }; Theme getTheme() { return {}; } template <class T> int createControl(strControlProperties*) { return 0; } void setControlText(int, const char* t) { if (t && strlen(t) > 48) { printf("long: %s\n", t); exit(1); } } void setControlText2(int, const char*) {} void setControlStyle2(int, int) {} void setControlValue(int, int) {} void setControlShow(int) {} void setAddControlStyle(int, int) {} void setControlData(int, void*) {} void setControlColors(int, const uint32_t*) {} void refreshControl(int) {} void synchronizeRefresh() {} }; extern Display display;
enum { controlStyleCenterX = 1, controlStyleCenterY = 2, controlStyleFont3 = 4, controlStyleFont4 = 8, controlStyleNoTransparency = 16, controlStyleShow = 32, controlStyleSpecialFx2 = 64 }; enum { buttonPress, buttonHold, buttonRelease, interfaceButton0 = 0, interfaceButton5 = 5, interfaceButtonParams = 20, interfaceButtonSong = 25, interfaceButtonPattern, interfaceButtonLeft, interfaceButtonRight, interfaceButtonUp, interfaceButtonDown, interfacePot0, eventSwitchModule, eventActivateZones }; extern int opened;
struct Ip { template <class... A> void setButtonObj(A...) {} template <class... A> void setPotObj(A...) {} }; struct Title { void show(bool) {} void setTitle(const char*) {} };
struct ModuleBase { virtual ~ModuleBase() {} virtual void update() = 0; virtual void start(uint32_t) = 0; virtual void stop() = 0; virtual void initDisplayControls() = 0; virtual void destroyDisplayControls() = 0; int moduleRefresh = 0; Ip* ip; Title* titleBar; static void eventFunct(int e, void*, void*, void*) { opened = e; } static void eventFunct(int e, void*, int, int) { opened = e; } };
"""
TEST = r"""
double now = 0; Project mtProject; Manager newFileManager; Recorder recorder; cSampleRecorder sampleRecorder; Engine engine; Sequencer sequencer; std::string said[2]; Popups mtPopups; Display display; int opened = 0; int16_t externalRamSampleMemory[SAMPLE_MEMORY_SIZE / 2]; static Ip ip0; static Title title0;
#define CHECK(x) do { if (!(x)) { printf("line %d: %s (%s | %s)\n", __LINE__, #x, said[0].c_str(), said[1].c_str()); exit(1); } } while (0)
struct Sent { int note, velo; double on, off; }; static std::vector<Sent> sent; static int held = -1, mute = 0, channelSeen = 0; static double phase = 0, level = 0; static float loud = 1;
void sendMidiNoteOn(uint8_t n, uint8_t v, uint8_t c, bool s) { CHECK(!s && held < 0); channelSeen = c; held = n; sent.push_back({ n, v, now, -1 }); } void sendMidiNoteOff(uint8_t n, uint8_t, uint8_t, bool) { CHECK(held == n); held = -1; sent.back().off = now; }
static void tick() // a few ms: 2 blocks of 128
{
    for (int k = 0; k < 256; k++) { const bool on = held >= 0 && !mute && !(held == 48 && mute < 0); static int last = 60; if (held >= 0) last = held; level += ((on ? sent.back().velo / 127.0 : 0) - level) * (on ? 0.01 : 0.0008); phase += 440 * std::pow(2, (last - 69) / 12.0) / 44100; const float v = float(std::sin(6.2831853 * phase) * level * 20000 * loud) + (rand() % 9 - 4);
        if (recorder.active) { if (recorder.n >= recorder.most - 128) recorder.active = false; else { const int i = recorder.n++; externalRamSampleMemory[i] = int16_t(std::clamp(v, -32768.f, 32767.f)); if (recorder.c.destinationChannels == 2) externalRamSampleMemory[recorder.most + i] = int16_t(std::clamp(v * 0.5f, -32768.f, 32767.f)); } } }
    now += 256 / 44.1; autoSampler.update();
}
static void fresh() { mtProject = Project(); newFileManager = Manager(); sent.clear(); held = -1; mute = 0; loud = 1; opened = 0; autoSampler.ip = &ip0; autoSampler.titleBar = &title0; autoSampler.plan = Plan(); autoSampler.plan.hold = 10; autoSampler.initDisplayControls(); sampleRecorder = cSampleRecorder(); key_zones::clearAll(); autoSampler.start(0); CHECK(engine.blocked == 1 && sequencer.muted); }
static double run() { const double t = now; int k = 0; while (autoSampler.isBusy()) { tick(); CHECK(++k < 400000); } CHECK(held < 0 && !recorder.active); return (now - t) / 1000; }
static void leave() { autoSampler.stop(); CHECK(engine.blocked == 0 && !sequencer.muted && held < 0); }
int main()
{
    for (auto& n : mtNotes) n = "C5";
    fresh(); autoSampler.plan.low = 36; autoSampler.plan.high = 60; autoSampler.plan.every = 12; autoSampler.plan.layers = 2; autoSampler.plan.channel = 7; for (int i = 0; i < 5; i++) mtProject.instrument[i].isActive = 1; mtProject.values.lastUsedInstrument = 2; const int promised = autoSampler.plan.seconds(); autoSampler.press(6); CHECK(autoSampler.isBusy()); const double took = run(); CHECK(took < promised + 8); CHECK(sent.size() == 6 && channelSeen == 7);
    for (int i = 0; i < 6; i++) { CHECK(sent[i].note == 36 + i / 2 * 12 && sent[i].velo == (i % 2 ? 127 : 63) && std::fabs(sent[i].off - sent[i].on - 1000) < 20); if (i) CHECK(sent[i].on - sent[i - 1].off > 250); auto& in = mtProject.instrument[5 + i]; CHECK(in.isActive && in.playMode == playModeLoopForward && in.loopPoint1 > 0 && in.loopPoint2 > in.loopPoint1 && in.length > 30000 && in.length < 50000); }
    CHECK(mtProject.instrument[5].name == "Synth 1 C2 v1" && mtProject.instrument[10].name == "Synth 1 C4 v2" && mtProject.values.lastUsedInstrument == 5 && opened == eventActivateZones && newFileManager.reloads == 1); { const auto& m = key_zones::get(5); CHECK(m.count == 6 && m.zone[0].root == 36 && m.zone[0].instrument == 5 && m.zone[0].loud == 50 && m.zone[1].soft == 51 && m.zone[5].root == 60 && m.zone[5].high == 127); } CHECK(key_zones::noteInName("Synth 1 C2 v1") == 36 && key_zones::levelInName("Synth 1 C2 v2") == 3); leave();
    autoSampler.start(0); opened = 0; autoSampler.press(6); run(); CHECK(mtProject.instrument[11].name == "Synth 2 C2 v1"); leave(); // never over the first one
    // without loops: the tail is there, and it ends when the sound has ended
    fresh(); autoSampler.plan.loop = 0; autoSampler.plan.stereo = 0; autoSampler.plan.tail = 50; autoSampler.plan.low = autoSampler.plan.high = 60; autoSampler.press(6); const double once = run(); CHECK(mtProject.instrument[0].playMode == 0 && mtProject.instrument[0].length > 50000 && mtProject.instrument[0].length < 80000 && once < 5 && key_zones::get(0).count == 0); leave();
    // no cable: two tries, then it says so, and the project is as it was
    fresh(); mute = 1; autoSampler.press(6); run(); CHECK(sent.size() == 2 && said[0] == "Nothing was recorded" && newFileManager.reloads == 1 && newFileManager.saves == 0 && opened == 0 && newFileManager.fs.files.size() == 2); for (auto& i : mtProject.instrument) CHECK(!i.isActive); leave();
    // stop: what is there is kept and mapped
    fresh(); autoSampler.press(6); while (sent.size() < 3) tick(); autoSampler.press(6); run(); CHECK(sent.size() == 3 && mtProject.instrument[2].isActive && !mtProject.instrument[3].isActive && key_zones::get(0).count == 3 && newFileManager.reloads == 1); leave();
    // the card is full: no half sample stays
    fresh(); newFileManager.full = true; autoSampler.press(6); run(); CHECK(said[1] == "The card is full" && !mtProject.instrument[0].isActive && newFileManager.reloads == 1); leave();
    fresh(); newFileManager.fs.dirsFail = true; autoSampler.press(6); CHECK(!autoSampler.isBusy() && sent.empty()); leave();
    fresh(); loud = 3; autoSampler.plan.low = autoSampler.plan.high = 60; autoSampler.press(6); run(); CHECK(said[1].find("too loud") != std::string::npos); leave();
    // refused before anything is touched
    const auto refused = [&](auto change) { fresh(); change(); autoSampler.press(6); CHECK(!autoSampler.isBusy() && said[0] == "Can't record yet" && newFileManager.reloads == 0 && newFileManager.fs.files.empty()); leave(); CHECK(newFileManager.reloads == 0); };
    refused([] { autoSampler.plan.every = 1; }); refused([] { newFileManager.used = SAMPLE_MEMORY_SIZE - 1000; }); refused([] { for (int i = 0; i < 48; i += 8) mtProject.instrument[i].isActive = 1; }); refused([] { sampleRecorder.recorderConfig.source = 1; }); refused([] { newFileManager.status = fmReloadingSamples; });
    // taken off the screen in the middle: key up, recorder stopped, samples back
    fresh(); autoSampler.press(6); while (sent.size() < 2) tick(); leave(); CHECK(!recorder.active && newFileManager.reloads == 1);
    fresh(); autoSampler.tryNote(true); CHECK(held == 36); autoSampler.tryNote(false); CHECK(held < 0); autoSampler.tryNote(true); leave();
    printf("recording a synthesiser: all passed, 6 takes in %.0f s\n", took);
}
"""
with tempfile.TemporaryDirectory() as d:
    w = lambda n, t: open(d + "/" + n, "w").write(t)
    w("stub.h", STUB); w("autoSampler.h", '#include "stub.h"\n' + strip(head)); w("KeyZones.h", open(ROOT + "/core/AudioEngine/KeyZones.h").read())
    w("t.cpp", '#define PLATFORM_IMX\n#include "stub.h"\n#include "%s/core/effector/autoSample.cpp"\n' % ROOT + strip(open(ROOT + "/core/AudioEngine/KeyZones.cpp").read()).replace("__NOINIT(EXTERNAL_RAM)", "static") + strip(src).replace("__NOINIT(EXTERNAL_RAM)", "") + TEST)
    w("autoSample.h", '#include "%s/core/effector/autoSample.h"\n' % ROOT)
    subprocess.check_call(["g++", "-std=gnu++20", "-O2", "-g", "-w", "-fsanitize=address,undefined", "-I" + d, d + "/t.cpp", "-o", d + "/t"])
    sys.exit(subprocess.call([d + "/t"]))
