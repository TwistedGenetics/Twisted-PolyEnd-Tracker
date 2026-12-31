// Twisted: stand-ins for the screen, buttons and card, for test_info_viewer.cpp
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <strings.h>
#include <tuple>
#include <vector>
#define __NOINIT(x)
#define EXTERNAL_RAM
constexpr int kMaxFilesListLength = 256, kMaxFilePathLen = 255, kMaxFileNameLen = 80;
constexpr uint32_t SHARED_SCRATCH_MEMORY_SIZE = 768 * 1024;
uint8_t* const scratchPlace = new uint8_t[SHARED_SCRATCH_MEMORY_SIZE];
#define externalRamScratchBuff scratchPlace
static std::map<std::string, std::string> card; static int openFiles = 0; static bool readFails = false;
struct FileSystem
{
    struct File { std::string name; }; using FileHandle = File*;
    enum FileOpenMode { kRead }; enum class DirContentType { kFiles };
    std::tuple<bool, FileHandle> openFile(const char* p, FileOpenMode) { while (*p == '/') p++; if (!card.count(p)) return { false, nullptr }; openFiles++; return { true, new File{ p } }; }
    int32_t readFile(void* to, size_t n, FileHandle f) { if (readFails) return -1; n = std::min(n, card[f->name].size()); memcpy(to, card[f->name].data(), n); return (int32_t)n; }
    void closeFile(FileHandle f) { openFiles--; delete f; }
    void listDirContents(const char* dir, DirContentType, std::function<bool(const char*)> want, char* names, int size, int each, int& count, char** list)
    {
        while (*dir == '/') dir++;
        const int most = count; count = 0; std::string d = dir; d += '/';
        for (auto& f : card) { if (f.first.rfind(d, 0) || !want(f.first.c_str() + d.size()) || count == most) continue; if ((count + 1) * each > size) abort(); list[count] = names + count * each; snprintf(list[count++], each, "%s", f.first.c_str() + d.size()); }
    }
} theCard;
struct Driver { std::vector<uint8_t> memory = std::vector<uint8_t>(1024 * 1024); void writeDataRAMG(const uint8_t* from, uint32_t n, uint32_t to) { if (to + n > memory.size()) abort(); memcpy(memory.data() + to, from, n); } } driver;
using DisplayDriver = Driver;
struct Platform { FileSystem* getFileSystem() { return &theCard; } } thePlatform;
struct TrackerImpl { static TrackerImpl* getInstance() { static TrackerImpl t; return &t; } Platform* getPlatform() { return &thePlatform; } };
using hControl = int;
struct strControlProperties { const uint32_t* colors; const char* text; void* data; uint32_t style; int value, x, y, w, h; };
struct strLabelData { struct { int bitmapIndex, xValue, yValue; } bitmaps[2]; }; struct strFrameData {};
struct cLabel {}; struct cBgLabel {}; struct cImg {}; struct cTextBox {};
enum { displayDoubleArrowL, displayDoubleArrowR };
enum { controlStyleShow = 1, controlStyleCenterX = 4, controlStyleCenterY = 8, controlStyleShowBitmap = 32, controlStyleFont2 = 512, controlStyleFont3 = 768, controlStyleNoTransparency = 1 << 15 };
static uint32_t ImageViewerJpegAddress = 350000;
static struct { uint32_t Width, Height, End_Address; } getProps;
struct Theme { const uint32_t *activeLabelsColors{}, *inactiveLabelsColors{}, *activeButtonLabelsColors{}, *configItemEditorTextLabelColors{}; };
struct Screen
{
    std::map<int, const char*> text; std::map<int, bool> visible; std::map<int, void*> data; int count = 0; std::string title, jpeg;
    template <class T> int createControl(strControlProperties*) { return count++; }
    Driver* getDisplayDriver() { return &driver; } int getImgLoadState() { return 0; } bool isImgLoaded() { return true; } const Theme& getTheme() { static Theme t; return t; }
    bool readImgFromSd(const char* p, uint32_t, int, int) { while (*p == '/') p++; jpeg = p; return false; }
    void processDisplayUpdateImmediate() {} void synchronizeRefresh() {} void refreshControl(int) {} void setControlColors(int, const uint32_t*) {} void setControlStyle(int, uint32_t) {}
    void setControlData(int c, void* d) { data[c] = d; } void setControlText(int c, const char* t) { text[c] = t; } void setControlHide(int c) { visible[c] = false; } void setControlShow(int c) { visible[c] = true; }
} display;
struct TitleBar { void show() {} void setTitle(const char* t) { display.title = t; } void showRightLabel(bool) {} void setRightLabel(const char*) {} } theTitleBar, *titleBar = &theTitleBar;
enum { interfaceButton0, interfaceButton1, interfaceButton2, interfaceButton3, interfaceButton4, interfaceButton5, interfaceButton6, interfaceButton7, interfaceButtonPerformance, interfaceButtonParams, interfaceButtonFile, interfaceButtonConfig, interfaceButtonMaster, interfaceButtonSamplePlay, interfaceButtonSampleEdit, interfaceButtonSampleRec, interfaceButtonSampleLoad, interfaceButtonSong, interfaceButtonPattern, interfaceButtonGame, interfaceButtonMiniMenu, interfaceButtonRight, interfaceButtonLeft, interfaceButtonUp, interfaceButtonDown };
enum { interfacePot0 }; enum { buttonRelease, buttonPress }; enum { eventSwitchModule };
struct Input
{
    std::map<int, void (*)(uint8_t, uint8_t)> buttons; void (*pot)(int16_t) = nullptr;
    void setButtonObj(int, int, void (*)()) {} void setButtonObj(int, int, void (*)(uint8_t)) {} void setButtonObj(int, void (*)(uint8_t)) {}
    void setButtonObj(int b, void (*f)(uint8_t, uint8_t)) { buttons[b] = f; } void setPotObj(int, void (*f)(int16_t)) { pot = f; } void clearButtonsRange(int, int) { buttons.clear(); } void clearAllPots() {}
} theInput, *ip = &theInput;
struct ModuleBase { bool moduleRefresh = false; void eventFunct(int, void*, void*, void*) {} virtual void update() {} virtual void start(uint32_t) {} virtual void stop() {} virtual void initDisplayControls() {} virtual void destroyDisplayControls() {} virtual ~ModuleBase() {} } caller;
struct Interface { ModuleBase* active = nullptr; void activateModule(ModuleBase* m, uint32_t o) { active = m; m->start(o); } void deactivateModule(ModuleBase* m) { m->stop(); } ModuleBase* getPreviousModule() { return &caller; } } mtInterface;
struct { bool invertValForList = false; } interfaceGlobals;
struct { void showModulePopup(ModuleBase*) {} void hideModulePopup(ModuleBase*) {} } mtMenuPopup; struct { void hide() {} void show() {} } songTimer;
struct { void releaseAllInstruments() {} } mtPadBoard; struct Backlight { void clearGlobalPads(int, int, int) {} } theBacklight, *padsBacklightPtr = &theBacklight;
#define padsBacklight theBacklight
template <class T> T clamp(T v, T a, T b) { return v < a ? a : v > b ? b : v; }
inline void polystrncpy(char* to, const char* from, size_t n) { snprintf(to, n, "%s", from); }
inline bool hasFileExtension(const char* n, const char* e) { const char* d = strrchr(n, '.'); return d && !strcasecmp(d + 1, e); }
struct FileBrowser { static bool checkFilenameExtension(const char* n, const char* e) { return hasFileExtension(n, e); } };
struct FileOpsWorker
{
    static void normalizePath(const char* in, char* out, int n) { snprintf(out, n, "%s", in); size_t l = strlen(out); if (l > 1 && out[l - 1] == '/') out[l - 1] = 0; }
    static bool joinPath(const char* d, const char* n, char* out, int size) { return snprintf(out, size, "%s/%s", d, n) < size; }
};
