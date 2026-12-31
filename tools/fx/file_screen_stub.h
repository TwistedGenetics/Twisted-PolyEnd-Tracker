#pragma once
// Twisted: stand-ins for the parts of the firmware that the file manager's screen uses (test_file_screen.py)
#include "file_card_stub.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <strings.h>
#include <vector>
#include <cassert>
#include "../../core/source/util_string.h"
#define __NOINIT(x)
#define SHARED_SCRATCH_MEMORY_SIZE (768u * 1024u)
typedef int8_t hControl;
constexpr int MAX_16BIT = 65535, PREVIEW_VOLUME_MAX = 100, PROJECT_NAME_SIZE = 33, SAMPLE_NAME_SIZE = 31;
constexpr char cProjectFileName[] = "project.mt";
constexpr uint8_t displayDoubleArrowL = 1, displayDoubleArrowR = 2;
inline float mixAmpLogValues[101];
template<class T> T clamp(T v, T a, T b) { return std::min(std::max(v, a), b); }
enum { buttonRelease, buttonPress, buttonHold }; enum { interfacePot0 }; enum { eventSwitchModule };
enum { interfaceButton0, interfaceButton1, interfaceButton2, interfaceButton3, interfaceButton4, interfaceButton5, interfaceButton6, interfaceButton7, interfaceButtonLeft, interfaceButtonRight, interfaceButtonUp, interfaceButtonDown, interfaceButtonInsert, interfaceButtonMiniMiddle,
       interfaceButtonShift, interfaceButtonCopy, interfaceButtonDelete, interfaceButtonMiniMenu, interfaceButtonParams, interfaceButtonPerformance, interfaceButtonFile, interfaceButtonConfig, interfaceButtonMaster, interfaceButtonSamplePlay, interfaceButtonSampleEdit, interfaceButtonSampleRec, interfaceButtonSampleLoad, interfaceButtonSong, interfaceButtonPattern, interfaceButtonGame, buttonsN };
enum { controlStyleCenterX = 1, controlStyleCenterY = 2, controlStyleFont3 = 4, controlStyleFont4 = 8, controlStyleNoTransparency = 16, controlStyleShow = 32, controlStyleBackground = 64, controlStyleBottomShadow = 128, controlStyleShowBitmap = 256 };
struct strFrameData { uint8_t startPlace; uint16_t placesCount; const uint16_t* places[12]; };
struct strLabelData { struct { uint8_t bitmapIndex; uint16_t xValue, yValue; } bitmaps[2]; };
struct strList { int16_t start; uint16_t length, linesCount; char** data; uint8_t selectionActive; uint8_t* selectTab; uint16_t lineWidthMax, lineTextLenMax; };
struct strControlProperties { int style = 0, value = 0, x = 0, y = 0, w = 0, h = 0; const uint32_t* colors = nullptr; void* data = nullptr; const char* text = nullptr; };
struct Theme { uint32_t activeButtonLabelsColors[4], inactiveButtonLabelsColors[4], highlightedButtonLabelsColors[4], topBarLabelColors[4], projectActiveListColors[4], projectInactiveListColors[4]; int bottomScreenShadow; };
inline Theme theme;
struct cFrame {}; struct cLabel {}; struct cBgLabel {}; struct cList {};
struct Display { // draws at synchronizeRefresh, from the pointers it was given
    const char *text[40] = {}, *text2[40] = {}; void* data[40] = {}; bool list[40] = {}, shown[40] = {}; int value[40] = {}, n = 0;
    template<class T> hControl createControl(strControlProperties* p) { if (n >= 40) abort(); data[n] = p->data; text[n] = p->text; list[n] = std::is_same_v<T, cList>; return (hControl)n++; }
    Theme& getTheme() { return theme; }
    int ck(hControl c) { if (c < 0 || c >= n) { printf("FAIL  a control that does not exist\n"); abort(); } return c; }
    void setControlText(hControl c, const char* t) { text[ck(c)] = t; } void setControlText2(hControl c, const char* t) { text2[ck(c)] = t; }
    void setControlValue(hControl c, int v) { value[ck(c)] = v; } void setControlData(hControl c, void* d) { data[ck(c)] = d; }
    void setControlStyle(hControl c, int) { ck(c); } void setControlColors(hControl c, const uint32_t*) { ck(c); } void setControlShow(hControl c) { shown[ck(c)] = true; } void setControlHide(hControl c) { shown[ck(c)] = false; } void refreshControl(hControl c) { ck(c); }
    void synchronizeRefresh() { for (int i = 0; i < n; i++) { if (text[i] && strlen(text[i]) > 60) abort(); if (text2[i] && strlen(text2[i]) > 60) abort();
        if (list[i] && shown[i]) { auto* l = (strList*)data[i]; if (l->length && (value[i] < 0 || value[i] >= l->length)) { printf("FAIL  list position %d of %d\n", value[i], l->length); abort(); } for (int k = std::max(0, value[i] - 13); k < std::min<int>(l->length, value[i] + 13); k++) if (strlen(l->data[k]) > 64) abort(); } } }
};
inline Display display;
struct Popups { std::string last; const char *lines[2] = {}; bool info = false, progress = false; void show(int, const char* a, const char* = nullptr) { last = a; } void showInfoPopup(const char* a, const char* b) { lines[0] = a; lines[1] = b; if (strlen(a) + strlen(b) > 120) abort(); info = true; } void hideInfoPopup() { info = false; } void showProgressPopup(const char* t) { if (strlen(t) > 60) abort(); progress = true; }
    void setProgressPopupText(const char* t) { if (strlen(t) > 60) abort(); } void changePopupProgress(int8_t v) { if (v < 0 || v > 100) abort(); } void hideProgressPopup() { progress = false; } };
inline Popups mtPopups;
struct ModuleBase; struct MenuPopup { void showModulePopup(ModuleBase*, void (*)(uint8_t)) {} void hideModulePopup(ModuleBase*) {} }; inline MenuPopup mtMenuPopup;
struct InputProcessor { std::map<int, void (*)()> b0; std::map<int, void (*)(uint8_t)> b1, both; void (*pot)(int16_t) = nullptr; void (*pads)(uint8_t, uint8_t, int16_t) = nullptr; void clearAll() { b0.clear(); b1.clear(); both.clear(); }
    void setButtonObj(int b, uint8_t, void (*f)()) { b0[b] = f; } void setButtonObj(int b, uint8_t, void (*f)(uint8_t)) { b1[b] = f; } void setButtonObj(int b, void (*f)(uint8_t)) { both[b] = f; } void setPotObj(int, void (*f)(int16_t)) { pot = f; } void setPadsGlobal(void (*f)(uint8_t, uint8_t, int16_t)) { pads = f; } }; inline InputProcessor inputs;
struct TitleBar { void show(bool) {} void setTitle(const char*) {} void showRightLabel(bool) {} void setRightLabel(const char* t) { if (strlen(t) > 31) abort(); } }; inline TitleBar title;
struct Buttons { bool shift = false; bool isButtonPressed(int) { return shift; } }; inline Buttons buttonState;
struct Keyboard { std::string name; int limit = 0; void activateKeyboard(int l) { limit = l; } void deactivateKeyboard() { limit = 0; } int getState() { return limit > 0; } void fillName(const char* n) { name = n; } const char* getName() { return name.c_str(); }
    void confirmKey() { if ((int)name.size() < limit) name += "ab c.x"[rand() % 6]; } void makeBackspace() { if (!name.empty()) name.pop_back(); } void makeMove(char) {} void onPadChange(uint8_t, uint8_t) {} void setRandomName() { name = "Night " + std::to_string(rand() % 9); } };
inline int switchedTo = -1;
struct ModuleBase { virtual void update() = 0; virtual void start(uint32_t) = 0; virtual void stop() = 0; virtual void initDisplayControls() = 0; virtual void destroyDisplayControls() = 0; virtual ~ModuleBase() {}
    static inline InputProcessor* ip = &inputs; static inline TitleBar* titleBar = &title; static inline Buttons* buttons = &buttonState; static inline Keyboard keyboardManager; static void eventFunct(uint8_t, void*, void* b, void*) { switchedTo = *(uint8_t*)b; } uint8_t moduleRefresh = 0; };
struct Project : ModuleBase { void update() override {} void start(uint32_t) override {} void stop() override {} void initDisplayControls() override {} void destroyDisplayControls() override {} }; inline Project projectEditor;
struct Interface { void deactivateModule(ModuleBase*) { switchedTo = 1000; } void activateModule(ModuleBase*, uint32_t) {} }; inline Interface mtInterface;
struct Seq { bool playing = false; bool isPlay() const { return playing; } }; inline Seq sequencer;
struct Player { int playing = 0; void stop() { playing = 0; } void play(const char* p, int, int) { FileSystem fs; if (!fs.exists(p)) { printf("FAIL  plays %s\n", p); abort(); } playing = 1; } };
struct Engine { Player p; Player* getSdPlayer() { return &p; } }; inline Engine engine;
struct { struct { uint8_t previewVolume = 50; } general; } inline mtConfig; inline void saveConfig() {}
struct { bool invertValForList = false; } inline interfaceGlobals;
inline bool twSafeBoot = false;
#define FW_VER_MAJOR 1
#define FW_VER_MINOR 25
#define FW_VER_PATCH 0
struct Viewer { void openFile(const char* dir, const char* name, ModuleBase*) { FileSystem fs; if (!fs.exists((std::string(dir) + name).c_str())) { printf("FAIL  no report %s%s\n", dir, name); abort(); } switchedTo = 1001; } }; inline Viewer infoViewer; // leaves the screen
