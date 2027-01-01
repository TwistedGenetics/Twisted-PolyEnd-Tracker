// Twisted: stand-ins for the parts of the firmware that Break Lab's screen uses (test_break_lab.py).
#pragma once
#include <tuple>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <optional>
#include <string>
#include <vector>
#define __NOINIT(x)
typedef int8_t hControl;
constexpr int MAX_16BIT = 65535, MAX_SLICE_NUMBER = 64, SAMPLE_NAME_SIZE = 32, kSampleInstrumentsCount = 48, kSampleTracks = 8, kAllTracks = 16, SAMPLE_CHANNELS = 2, kC5Note = 60, DEFAULT_INSTRUMENT_VOLUME = 50;
static int maxTracks = 16; inline uint8_t getProjectMaxTracks() { return (uint8_t)maxTracks; } // CE-047
constexpr uint8_t FIRST_BEAT_SLICE_NOTE = 24, INTERFACE_BUTTON_PREVIEW = 96;
constexpr uint32_t EDIT_BUFF_SIZE = 15 * 256 * 1024;
constexpr float AUDIO_SAMPLE_RATE_EXACT = 44100.0f;
enum { mtSampleTypeWaveFile, mtSampleTypeWavetable };
enum { playModeSingleShot, playModeSlice, playModeBeatSlice };
enum { buttonRelease, buttonPress, buttonHold };
enum { interfaceButton0, interfaceButton7 = 7, interfaceButtonParams, interfaceButtonSong = 17, interfaceButtonPattern = 22, interfaceButtonPlay, interfaceButtonInsert, interfaceButtonDelete, interfaceButtonLeft, interfaceButtonRight, interfaceButtonMiniMiddle, interfaceButtonMiniMenu, interfaceButtonShift, buttonsN };
enum { interfacePot0 };
enum { eventSwitchModule };
enum Fm { fmIdle, fmNoOperation = 0, fmWorking, fmImportSampleFromSampleEditorEnd, fmReloadSamplesEnd, fmError, fmImportSampleFromSampleEditorError };
struct strZoomParams { uint16_t zoomPosition = 0, zoomWidth = 65535; int32_t zoomStart = 0, zoomEnd = 65535; float zoomValue = 1; int32_t zoomResolution = 0; uint8_t lastChangedPoint = 0; };
struct strSpectrumParams { int16_t* address = nullptr; uint32_t length = 0; uint8_t recordInProgressFlag = 0; };
struct strSlicePoints { uint8_t sliceCount = 0; int16_t slice[64] = { 0 }; bool isSliceZerocrossed[64]; uint8_t selected = 0; const uint8_t* kinds = nullptr; };
struct strFrameData { uint8_t startPlace; uint16_t placesCount; const uint16_t* places[12]; };
struct strLabelData { struct { uint8_t count, current; } dotIndicator; };
struct strTrackerSpectrum { enum { k300 }; int pointsLimit; void init() {} };
struct strControlProperties { int style = 0, value = 0, x = 0, y = 0, w = 0, h = 0; const uint32_t* colors = nullptr; void* data = nullptr; const char* text = nullptr; };
enum { controlStyleCenterX = 1, controlStyleCenterY = 2, controlStyleFont3 = 4, controlStyleFont4 = 8, controlStyleNoTransparency = 16, controlStyleShow = 32, controlStyleSpecialFx2 = 64 };
struct strInstrument { uint8_t isActive = 0; struct { uint8_t type = 0; uint32_t length = 0; char file_name[32] = ""; } sample; uint16_t slices[64] = {}; uint8_t sliceNumber = 0, selectedSlice = 0, playMode = 0; int8_t tuneResample = 0; };
struct strSampleMemory { enum Channel { kLeft, kRight, kCount }; int16_t* address[2] = {}; bool isStreamed = true, isStereo = false; uint32_t ramFrames = 0, sampleHash = 0; };
inline uint16_t& sliceAt(strInstrument& i, int k) { if (k < 0 || k > 63) abort(); return i.slices[k]; } inline const uint16_t& sliceAt(const strInstrument& i, int k) { return sliceAt(const_cast<strInstrument&>(i), k); }
struct { struct { uint8_t lastUsedInstrument = 0, actualPattern = 1; } values; strInstrument instrument[48]; strSampleMemory sampleMemory[48]; uint32_t used_memory = 0, max_memory = 60000000; } mtProject;
struct { struct { uint8_t padsLightFront = 1; } values; } mtConfig;
struct Theme { uint32_t activeLabelsColors[4], moreButtonColors[4]; } theme;
struct cFrame {}; struct cLabel {}; struct cBgLabel {}; struct cSlicePoints {}; struct cSpectrum {};
struct Display { // draws at synchronizeRefresh, from the pointers it was given
    const char *text[40] = {}, *text2[40] = {}; int value[40] = {}; void* data[40] = {}; int n = 0, frames = 0;
    template<class T> hControl createControl(strControlProperties* p) { data[n] = p->data; if (n >= 40) abort(); return (hControl)n++; }
    Theme& getTheme() { return theme; }
    void setControlText(hControl c, const char* t) { text[ck(c)] = t; } void setControlText2(hControl c, const char* t) { text2[ck(c)] = t; }
    void setControlValue(hControl c, int v) { value[ck(c)] = v; } void setControlData(hControl c, void* d) { data[ck(c)] = d; }
    void setControlStyle2(hControl c, int) { ck(c); } void setAddControlStyle(hControl c, int) { ck(c); } void setControlColors(hControl c, const uint32_t*) { ck(c); } void setControlShow(hControl c) { ck(c); } void refreshControl(hControl c) { ck(c); }
    int ck(hControl c) { if (c < 0 || c >= n) { printf("FAIL  a control that does not exist\n"); abort(); } return c; }
    void synchronizeRefresh() { frames++; for (int i = 0; i < n; i++) { if (text[i] && strlen(text[i]) > 23) abort(); if (text2[i] && strlen(text2[i]) > 15) abort(); } }
} display;
struct Popups { std::string last; void show(int, const char* a) { last = a; } void show(int, const char* a, const char* b) { last = std::string(a) + " / " + b; } void hideInfoPopup() {} } mtPopups;
struct ModuleBase;
struct MenuPopup { void showModulePopup(ModuleBase*) {} void hideModulePopup(ModuleBase*) {} } mtMenuPopup;
struct InputProcessor { bool blocked = false; std::map<int, void (*)(uint8_t, uint8_t)> b2; std::map<int, void (*)()> b0; std::map<int, void (*)(uint8_t)> b1; void (*pot)(int16_t) = nullptr; void (*pads)(uint8_t, uint8_t, int16_t) = nullptr;
    void unblockAllInputs() { blocked = false; } void blockAllInputs() { blocked = true; }
    void setButtonObj(int b, uint8_t, void (*f)()) { b0[b] = f; } void setButtonObj(int b, uint8_t, void (*f)(uint8_t)) { b1[b] = f; } void setButtonObj(int b, void (*f)(uint8_t)) { b1[b] = f; } void setButtonObj(int b, void (*f)(uint8_t, uint8_t)) { b2[b] = f; }
    void setPotObj(int, void (*f)(int16_t)) { pot = f; } void setPadsGlobal(void (*f)(uint8_t, uint8_t, int16_t)) { pads = f; } } inputs;
struct TitleBar { void show(bool) {} void setTitle(const char*) {} void showCurrentInstrumentOnRightLabel() {} } title;
inline int switchedTo = -1;
inline bool shiftHeld = false; struct Buttons { bool isButtonPressed(int b) { return b == interfaceButtonShift && shiftHeld; } }; inline Buttons theButtons;
struct PadToBeatNoteConverter { static uint8_t firstSlice(uint8_t before, int selected, int count); };
struct ModuleBase { static inline Buttons* buttons = &theButtons; virtual void update() = 0; virtual void start(uint32_t) = 0; virtual void stop() = 0; virtual void initDisplayControls() = 0; virtual void destroyDisplayControls() = 0; virtual ~ModuleBase() {}
    static inline InputProcessor* ip = &inputs; static inline TitleBar* titleBar = &title; static void eventFunct(uint8_t, void*, void* b, void*) { switchedTo = *(uint8_t*)b; } uint8_t moduleRefresh = 0; };
struct cSamplePlayback { static inline strTrackerSpectrum spectrum[2]; };
struct cPatternEditor { struct T { int actualTrack; }; static inline T trackerPattern = { 0 }; };
namespace PatternTools { constexpr int kTicks = 48; struct Groove { static constexpr int kPlaces = 16; static constexpr uint8_t kNothing = 255; uint8_t late[16], accent[16]; }; }
struct Voice { const int16_t* playing = nullptr; uint32_t n = 0; const int16_t* getWaveStartAddressIfPlaying(int) { return playing; } } instrumentPlayer[8];
struct Engine { bool delayBlocked = false; void blockDelayRefresh() { delayBlocked = true; } void unblockDelayRefresh() { delayBlocked = false; } void disableLineInImpact() {} void enableLineInImpact() {} void resetLimiter() {} } engine;
struct PadBoard { int v[8] = { -1, -1, -1, -1, -1, -1, -1, -1 }; void startNoteWithoutInstrument(int, std::vector<int16_t*> a, uint32_t n, int, int s) { for (int i = 0; i < 8; i++) if (v[i] < 0) { v[i] = s; instrumentPlayer[i] = { a[0], n }; volatile int sum = a[0][0] + a[1][n - 1]; (void)sum; return; } }
    void stopInstrument(int s) { for (int i = 0; i < 8; i++) if (v[i] == s) { v[i] = -1; instrumentPlayer[i].playing = nullptr; } } int getVoiceTakenByPad(int s) { for (int i = 0; i < 8; i++) if (v[i] == s) return i; return -1; } void releaseAllInstruments() { for (int i = 0; i < 8; i++) { v[i] = -1; instrumentPlayer[i].playing = nullptr; } } } mtPadBoard;
struct Pads { void setFrontLayer(int, int, int) {} void clearGlobalPads(int, int, int) {} } padsBacklight;
struct Sequencer { static constexpr int8_t STEP_NOTE_EMPTY = -1, STEP_VELO_DEFAULT = -1; enum { SEQ_STATE_STOP, MAXSTEP = 127 }; int state = 0; int getSeqState() { return state; }
    struct strPattern { struct strTrack { uint8_t length = 63; struct strStep { int8_t note = -1; uint8_t instrument = 0; int8_t volume = -1; int8_t micromove = -1; bool isNoteEmpty() { return note == -1; } } step[128]; } track[16]; } pattern; strPattern* getActualPattern() { return &pattern; } } sequencer;
struct Graphics { void processSpectrum(strSpectrumParams*, strZoomParams* z, strTrackerSpectrum*) { z->zoomWidth = 65535 / z->zoomValue; z->zoomStart = std::max(0, z->zoomPosition - z->zoomWidth / 2); z->zoomEnd = std::min(65535, z->zoomStart + z->zoomWidth); } void spectrumChangeZoom(int16_t v, uint32_t, strZoomParams* z) { z->zoomValue = std::clamp(z->zoomValue + v, 1.0f, 50.0f); } } GP;
inline std::vector<int16_t> card[48][2];
struct Streams { bool broken = false; bool readInstrumentFramesBlocking(int i, int c, uint32_t from, uint32_t n, int16_t* d) { if (broken) return false; memcpy(d, card[i][c].data() + from, n * 2); return true; } void refreshInstrumentSliceCache(int) {} } voiceStreamManager;
inline std::vector<int16_t> edit(4 * EDIT_BUFF_SIZE / 2);
int16_t* externalRamEffectsBuff = edit.data();
// one card, files by name
inline std::map<std::string, std::vector<uint8_t>> files;
inline int cardErrors = 0, filesOpen = 0;
struct FileSystem {
    enum FileOpenMode { kRead, kWriteOpen, kWriteAppend, kWriteCreateNew };
    struct Open { std::string name; size_t at; bool used; } open[4] = {};
    bool exists(const char* n) { return files.count(n) > 0; } bool remove(const char* n) { return files.erase(n) > 0; }
    std::tuple<bool, int> openFile(const char* n, FileOpenMode m = kRead) { if (cardErrors > 0 && --cardErrors == 0) return { false, 0 }; if (m == kRead && !exists(n)) return { false, 0 }; if (m == kWriteCreateNew) files[n].clear(); files[n]; for (int i = 0; i < 4; i++) if (!open[i].used) { open[i] = { n, 0, true }; filesOpen++; return { true, i }; } abort(); }
    size_t getFileSize(int f) { return files[open[f].name].size(); } bool seekFile(uint32_t p, int f) { auto& d = files[open[f].name]; if (p > d.size()) d.resize(p, 0xA5); open[f].at = p; return true; }
    int32_t readFile(void* to, size_t n, int f) { auto& d = files[open[f].name]; n = std::min(n, d.size() - open[f].at); memcpy(to, d.data() + open[f].at, n); open[f].at += n; return (int32_t)n; }
    int32_t writeFile(const void* from, size_t n, int f) { if (cardErrors > 0 && --cardErrors == 0) n /= 2; auto& d = files[open[f].name]; if (d.size() < open[f].at + n) d.resize(open[f].at + n); memcpy(d.data() + open[f].at, from, n); open[f].at += n; return (int32_t)n; }
    void closeFile(int f) { open[f].used = false; filesOpen--; } };
inline const char* cWorkspaceBreakLabFilePath = "Workspace/patterns/breakLab"; inline const char* cWorkspaceBreakLab64FilePath = "Workspace/patterns/breakLab64";
namespace MoreSlices { inline int warned = 0; inline void warn(int a, int b) { warned += a <= 48 && b > 48; } }
struct FileManager { FileSystem fs; FileSystem* getFileSystem() { return &fs; } void setProjectStructChanged() {} int status = 0, undo = 0; bool reach = false, fail = false; int16_t *l, *r; uint32_t n; int slot;
    int getStatus() { return status; } int getCurrentOperation() { return 0; } void clearStatus() { status = 0; } bool isInstrumentStereo(int i) { return mtProject.sampleMemory[i].isStereo; } bool samplesReachEditBuffers() { return reach; }
    void setInstrumentStructChanged(int) {} void setPatternStructChanged(int) {} void storePatternUndoRevision() { undo++; } void setDefaultActiveInstrument(strInstrument* i) { *i = strInstrument(); }
    bool importSampleFromSampleEditor(int16_t* a, int16_t* b, uint32_t len, uint8_t s) { if (fail) { status = fmError; return true; } card[s][0].assign(a, a + len); card[s][1].assign(b, b + len); mtProject.instrument[s].sample.length = len; mtProject.sampleMemory[s].isStereo = a != b; mtProject.sampleMemory[s].sampleHash = rand(); status = fmImportSampleFromSampleEditorEnd; return true; }
    bool reloadSamplesFromWorkspace() { if (status) return false; status = fmReloadSamplesEnd; return true; } } newFileManager;
#include "breakCore.h"
 inline int twBrowseSteps(int16_t v) { return (v > 0) - (v < 0) == 0 ? 0 : (v > 0 ? 1 : -1) * (shiftHeld ? 10 : 1); }
inline breaklab::HitFinder finder;
inline breaklab::HitFinder& twistedHitFinder = finder;
