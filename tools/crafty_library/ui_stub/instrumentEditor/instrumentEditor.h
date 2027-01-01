#pragma once
// Twisted: stand-ins for the screen around CraftyLibraryUi.cpp (library_ui_test.cpp)
#define GUI_HANDLE_SYNTH 1
#include "BrowseStep.h"
#include "Platform.h"
#include "PolySynth/Patch.h"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
using hControl = int;
struct Theme { int *activeButtonLabelsColors{}, *inactiveButtonLabelsColors{}, *highlightedButtonLabelsColors{}, *activeListColors{}, *inactiveListColors{}; };
struct List { int start = 0, linesCount = 0, length = 0, lineWidthMax = 0; char** data = nullptr; };
struct Display
{
    Theme t; std::map<int, const char*> text, text2; std::map<int, int> value; std::map<int, const List*> list; int draws = 0;
    Theme& getTheme() { return t; }
    void setControlText(int c, const char* s) { text[c] = s; }
    void setControlText2(int c, const char* s) { text2[c] = s; }
    void setControlValue(int c, int v) { value[c] = v; }
    void setControlData(int c, const List* l) { list[c] = l; }
    void refreshControl(int) { draws++; }
#define D(n) template <class... A> void n(A...) {}
    D(setControlColors) D(setControlShow) D(setControlHide) D(synchronizeRefresh) D(setControlPosition) D(setControlSize) D(setRemoveControlStyle)
};
extern Display display;
struct Buttons { bool shift = false, note = false; bool isButtonPressed(int b); };
enum { buttonPress = 1, buttonRelease = 0, interfaceButton0 = 0, interfaceButton1, interfaceButton2, interfaceButton3, interfaceButton4, interfaceButton5,
       interfaceButton6, interfaceButton7, interfaceButtonUp, interfaceButtonDown, interfaceButtonLeft, interfaceButtonRight, interfaceButtonInsert,
       interfaceButtonShift, interfaceButtonMiniMiddle, interfaceButtonDelete, interfaceButtonCount };
enum { interfacePot0, controlStyleShowBitmap };
struct Ip // the buttons as they are set
{
    void (*f0[32])() = {}; void (*f1[32])(uint8_t) = {}; void (*f2[32])(uint8_t, uint8_t) = {}; void (*pot)(int16_t) = nullptr;
    void (*pads)(uint8_t, uint8_t, int16_t) = nullptr; void setPadsGlobal(void (*f)(uint8_t, uint8_t, int16_t)) { pads = f; }
    void clearButton(int b) { f0[b] = nullptr; f1[b] = nullptr; f2[b] = nullptr; }
    void clearButtonsRange(int a, int b) { for (; a <= b; a++) clearButton(a); }
    void setButtonObj(uint8_t b, uint8_t, void (*f)()) { clearButton(b); f0[b] = f; }
    void setButtonObj(uint8_t b, uint8_t, void (*f)(uint8_t)) { clearButton(b); f1[b] = f; }
    void setButtonObj(uint8_t b, void (*f)(uint8_t, uint8_t)) { clearButton(b); f2[b] = f; }
    void setPotObj(uint8_t, void (*f)(int16_t)) { pot = f; }
    void blockAllInputsExcept(int, int) {} void unblockAllInputs() {}
    void press(int b, int state = buttonPress) { if (f0[b]) f0[b](); else if (f1[b]) f1[b](b); else if (f2[b]) f2[b](b, state); }
};
struct Synth
{
    polysynth::Patch* patch = nullptr; int notes = 0; std::string name;
    polysynth::Patch& getPatch(int) { return *patch; }
    void triggerTestNote(int, int, bool on) { notes += on; }
    void setPatchName(int, const char* n) { name = n; }
    template <class T> void initSynthPartMacrosValues(int, T&) {}
    void savePatchToWorkspace(int) {} bool isPatchDirty(int) { return false; } void setPatchDirty(int) {}
};
struct Keyboard { bool on = false; std::string name; int moves = 0; void onPadChange(uint8_t pad, uint8_t state) { if (on && state == buttonPress) name += (char)('a' + pad % 26); } void makeBackspace() { if (!name.empty()) name.pop_back(); } bool getState() { return on; } void confirmKey() {} void setRandomName() {} const char* getName() { return name.c_str(); } void fillName(const char* n) { name = n; }
    void activateKeyboard(int) { on = true; } void deactivateKeyboard() { on = false; } void makeMove(char) { moves++; } };
struct TitleBar { void setTitle(const char*) {} };
struct cInstrumentEditor
{
    static constexpr int kSynthPreviewNote1 = 36, kSynthPreviewNote2 = 60;
    int label[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }, barControl[8] = {}, bgLabel = 20, list1Control = 21, list2Control = 22, modelListControl = 23, waveControl = 25, paramsListControl = 24;
    List list1Data, list2Data; Ip ipObj, *ip = &ipObj; Buttons b, *buttons = &b; Synth synth; TitleBar tb, *titleBar = &tb; Keyboard keyboardManager;
    twisted_browse::Rest twPatchRest; int reverted = 0, closed = 0, padNotes = 0; void playSynthNoteByPad(uint8_t, uint8_t state) { padNotes += state == buttonPress; }
    Synth* getSynth() { return &synth; }
    uint32_t twNowMs() const; void revertPatch() { reverted++; } void showSynthParamsScreen() { closed++; } void setSynthParamsScreenFunct() {}
    void setSynthPatchEditorScreenFunct() {} void showSynthPatchEditorScreen() {} void showSaveAsKeyboard() {} void randomizeCurrentPatch(bool) {}
};
extern cInstrumentEditor instrumentEditor;
int twBrowseSteps(int16_t value);
