// Twisted (CE-001): the firmware's own display code and controls on an emulated Cortex-M7, against a model of the FT812 screen
// chip. Time = instructions executed (at 720 MHz, kCpi cycles each) + modelled bus time + the rest of the main loop, all
// stretched by the share the audio interrupt takes. Nothing here is a hardware measurement except the constants marked so.
//   DISPLAY_C: a tree that builds display lists in the processor. BACKGROUND: the older display code, commands sent by DMA.
#define private public
#define protected public
#include "display.h"
#undef private
#undef protected
#include "FT812.h"
#include "barControl.h"
#include "commonControls.h"
#include "displayControls.h"
#include "horizotnalTrackerControl.h"
#include "list.h"
#include "songPlayerControl.h"
#include "trackerControl.h"
#include "DisplayList.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
extern "C" void tw_timer_start(void); extern "C" uint32_t tw_timer_now(void);

// ---- constants
static const double kCpi = 2.0;           // assumption: external RAM and flash included
static const double kReg = 11.6;          // us, one 32-bit register read. HARDWARE: two of them are the idle display pass, 23.5 us net
static const double kWordPolled = 2.0;    // us, one 32-bit word sent by the older code. HARDWARE: longest pass 2.02 ms
static const double kWordBurst = 1.15;    // us, 32 bits at 28.8 MHz in long frames
static const double kStart = 5.5;         // us, chip select, address, chip select
static const double kOtherLoop = 23.0;    // us, the rest of a main-loop pass, net. HARDWARE: 59.4 - 30.5 us at 20 % audio
static const double kPanel = 1056.0 * 525 * 2 / 60.0; // us, one panel frame: 18,480 (FT81x_Config.h, 60 MHz)
static double kCopro = 0;                 // us per word the coprocessor works on. Unknown; 0 is in favour of the older code
static double load = 0.2;                 // share of the audio interrupt

// ---- time
static double extra = 0; static double cpuBase = 0; static uint32_t lastTick = 0;
static double dispCpu = 0, dispBus = 0, wall = 0; static bool inDisplay = false;
static int quiet = 0; // > 0: the model itself is at work, which takes no time
static void sync() { if (quiet) return; const uint32_t t = tw_timer_now(); const double us = (uint32_t)(t - lastTick) * 40.0 * kCpi / 720.0; lastTick = t; wall += us / (1 - load); if (inDisplay) dispCpu += us; lastTick = tw_timer_now(); }
static void bus(double us) { sync(); quiet++; wall += us / (1 - load); if (inDisplay) dispBus += us; if (--quiet == 0) lastTick = tw_timer_now(); }
static double now() { sync(); return wall; }
struct Model { Model() { sync(); quiet++; } ~Model() { if (--quiet == 0) lastTick = tw_timer_now(); } };
struct FakeTimer final : Timer { uint32_t micros() override { Model m; return (uint32_t)now(); } uint32_t millis() override { Model m; return (uint32_t)(now() / 1000); } void delay(int) override {} uint32_t clockCycles() override { return 0; } uint32_t clockCyclesPerUs() override { return 720; } void scheduleMidiClockUs(uint32_t, void (*)()) override {} void cancelMidiClock() override {} } timerObject;

// ---- the chip
static uint32_t ramG[262144], dl[2][2048]; static uint32_t dlWords = 0; static int back = 0;
static double coproFree = 0, swapAt = -1; static uint32_t frames = 0, bytesSent = 0, lastLoop = 0; static uint32_t shownWords = 0;
static std::vector<double> swaps;
static uint32_t* seen = nullptr; // set by a test: the frame that is on screen
static double panelAfter(double t) { return (floor(t / kPanel) + 1) * kPanel; }
static void swapDone(double t) { swapAt = panelAfter(t); back ^= 1; frames++; swaps.push_back(swapAt); }
#ifndef DISPLAY_C
static const uint8_t* oldFont(uint8_t handle)
{
    static uint8_t rom[displayList::kFontMetricsSize]; memset(rom, 8, sizeof(rom)); // ROM font: as readDataRAMG() gives version C
    for (int i = 0; i < displayFontCount; i++) if (fonts[i].handle == handle) return fonts[i].data;
    return rom;
}
#endif
static double copro(double t, const uint32_t* w, uint32_t n) // runs a command list; returns when it is finished
{
    uint32_t i = 0;
    auto emit = [&](uint32_t v) { if (dlWords < 2048) dl[back][dlWords++] = v; };
    auto expand = [&](auto f) { static uint32_t tmp[2048]; displayList::capture(tmp, 2048); f(); const uint32_t c = displayList::finish(); for (uint32_t k = 0; k < c; k++) emit(tmp[k]); t += c * kCopro; };
    while (i < n)
    {
        const uint32_t c = w[i++]; t += kCopro;
        if (c < 0xFFFFFF00u) { emit(c); continue; }
        if (c == CMD_DLSTART) { if (t < swapAt) t = swapAt; dlWords = 0; }
        else if (c == CMD_SWAP) swapDone(t);
        else if (c == CMD_TEXT) { const uint32_t a = w[i], b = w[i + 1]; const char* s = (const char*)&w[i + 2]; expand([&] { displayList::text((int16_t)a, (int16_t)(a >> 16), (int16_t)b, (uint16_t)(b >> 16), s, 0); }); i += 2 + strlen(s) / 4 + 1; }
        else if (c == CMD_NUMBER) { const uint32_t a = w[i], b = w[i + 1], v = w[i + 2]; expand([&] { displayList::number((int16_t)a, (int16_t)(a >> 16), (int16_t)b, (uint16_t)(b >> 16), (int32_t)v); }); i += 3; }
        else if (c == CMD_SETBASE) displayList::setBase(w[i++]);
        else if (c == CMD_GRADIENT) { const uint32_t a = w[i], r0 = w[i + 1], b = w[i + 2], r1 = w[i + 3]; expand([&] { displayList::gradient((int16_t)a, (int16_t)(a >> 16), r0, (int16_t)b, (int16_t)(b >> 16), r1); }); i += 4; }
        else if (c == CMD_SETBITMAP) { const uint32_t a = w[i], b = w[i + 1], h = w[i + 2]; expand([&] { displayList::setBitmap(a, (uint16_t)b, (uint16_t)(b >> 16), (uint16_t)h); }); i += 3; }
        else if (c == CMD_MEMCPY) { const uint32_t to = w[i], len = w[i + 2]; memcpy(&ramG[to / 4], dl[back], len); t += len / 4 * kCopro; i += 3; }
        else if (c == CMD_APPEND) { const uint32_t from = w[i], len = w[i + 1]; for (uint32_t k = 0; k < len / 4; k++) emit(ramG[from / 4 + k]); t += len / 4 * kCopro; i += 2; }
        else if (c == CMD_LOADIDENTITY || c == CMD_SETMATRIX) {}
        else if (c == CMD_SETFONT2) i += 3; else if (c == CMD_ROMFONT) i += 2; // the metrics come from the tree's own font table, oldFont()
        else if (c == CMD_TRANSLATE) i += 2; else if (c == CMD_ROTATE) i += 1;
        else { printf("unknown command %08lx\n", (unsigned long)c); exit(3); }
    }
    return t;
}
struct Chip final : DisplayDriver
{
    uint32_t cmd[4096]; uint32_t n = 0; uint32_t pendingBytes = 0; bool known = true; double dmaEnd = -1, polled = -1; const uint32_t* dmaFrom = nullptr; uint32_t dmaCopy[2048], dmaTo = 0, dmaWords = 0;
    void setPowerState(bool) override {} void setBrightness(int) override {} void setRotation(int) override {} void getImgProps(uint32_t&, uint32_t&, uint32_t&) override {}
    uint32_t getDisplayListOffset() override { Model m; bus(kReg); return dlWords * 4; }
    void IncCMDOffset(uint16_t) override {}
    void put(uint32_t v) { Model m; if (n >= 1024) { printf("a stage of more than 4 KB\n"); exit(4); } cmd[n++] = v; bytesSent += 4;
#ifndef BACKGROUND
        bus(kWordPolled);
#endif
    }
    void WriteData32(uint32_t v) override { Model m; put(v); }
    uint8_t sendString(const char* s, uint32_t len) override { Model m; char b[256] = {}; uint32_t l = strlen(s); if (len && len < l) l = len; memcpy(b, s, l); const uint32_t w = l / 4 + 1; for (uint32_t k = 0; k < w; k++) { uint32_t v; memcpy(&v, b + 4 * k, 4); put(v); } return (uint8_t)(w * 4); }
    void beginCoProList() override { awaitCoProEmpty(); beginCoProListNoCheck(); }
    void beginCoProListNoCheck() override { Model m; n = 0;
#ifndef BACKGROUND
        bus(kStart);
#endif
    }
    void endCoProList() override
    { Model m;
        known = false;
#ifdef BACKGROUND
        bus(kStart + 3); double t = now() + n * kWordBurst; dmaEnd = t; polled = t; // the write pointer is moved when the transfer has ended
#else
        bus(kStart + 5); double t = now();
#endif
        coproFree = copro(std::max(t, coproFree), cmd, n);
    }
    void awaitCoProEmpty() override { while (!isCoProEmpty()) {} }
    uint8_t isCoProEmpty() override
    { Model m;
#ifdef BACKGROUND
        if (known) return 1;                         // nothing sent since it was last found empty
        if (now() < dmaEnd) return 0;
        if (now() - polled < 100) return 0;          // ask ten times a millisecond at most
        polled = now();
#endif
        bus(2 * kReg); known = now() >= coproFree; return known;
    }
    void writeDataRAMG(const uint8_t*, uint32_t, uint32_t) override {} void writeFontRAMG(const uint8_t*, uint32_t, uint32_t) override {}
    void readDataRAMG(uint8_t* d, uint32_t c, uint32_t) override { memset(d, 8, c); } void readBackDataRAMG(uint8_t*, uint32_t, uint32_t) override {} void writeDataToCMD(const uint8_t*, uint32_t) override {}
#ifdef DISPLAY_C
    void check() { if (now() < swapAt) { printf("the list was written before the swap: %.0f %.0f frame %lu\n", now(), swapAt, (unsigned long)frames); exit(5); } }
    void finish() { if (dmaFrom && now() >= dmaEnd) { if (memcmp(dmaCopy, dmaFrom, dmaWords * 4)) { printf("the list changed while it was sent\n"); exit(6); } 
#ifdef TW_FAIL // every 7th background transfer fails half way
        static int nth = 0; if (++nth % 7 == 0) { dmaWords /= 2; failed = true; }
#endif
        memcpy(&dl[back][dmaTo], dmaFrom, dmaWords * 4); dmaFrom = nullptr; } }
    void writeDisplayList(uint32_t o, const uint32_t* w, uint32_t c) override { Model m; while (dmaFrom) finish(); check(); bus(kStart + c * kWordBurst); memcpy(&dl[back][o / 4], w, c * 4); bytesSent += c * 4; }
    bool failed = false; bool takeDisplayListWriteFailure() override { const bool f = failed; failed = false; return f; }
    bool writesDisplayListInBackground() override { return true; }
    void startDisplayListWrite(uint32_t o, const uint32_t* w, uint32_t c) override { Model m; while (dmaFrom) finish(); check(); bus(kStart + 3); dmaEnd = now() + c * kWordBurst; dmaFrom = w; dmaTo = o / 4; dmaWords = c; memcpy(dmaCopy, w, c * 4); bytesSent += c * 4; }
    bool isDisplayListWriteDone() override { Model m; finish(); return dmaFrom == nullptr; }
    void swapDisplayList() override { Model m; if (dmaFrom) { printf("swapped while sending\n"); exit(7); } bus(kStart + 2); swapDone(now()); }
    bool isDisplayListSwapPending() override { Model m; bus(kReg - 2); return now() < swapAt; }
#else
    void initStreamDma(uint16_t, uint16_t, uint16_t, uint8_t*, uint32_t) override {} void stopStreamDma() override {} bool updateStreamDma(bool) override { return true; }
#endif
} chip;

// ---- the screens
static strTrackerPattern::strTracks trackerTexts[strTrackerPattern::kTrackCount]; strTrackerPattern::strTracks (&strTrackerPattern::track)[strTrackerPattern::kTrackCount] = trackerTexts; // fPatternEdit.cpp
static strTrackerPattern pattern; static hControl title, right, timerLabel, label[8], bg, grid, frame, side, bars[8], lists[7];
static char timeText[16] = "0:00"; static char levelText[8][8];
static int row0 = 0;
static void fillPattern(int first)
{
    static const char* const notes[] = { "C-4", "D#5", "---", "F-3", "A#4", "---", "G-5", "OFF" };
    pattern.middleVisibleStep = (int16_t)first; pattern.actualStep = (int16_t)first; pattern.playheadPosition = (int16_t)first;
    for (int t = 0; t < 16; t++) for (int r = 0; r < 15; r++)
    {
        auto& row = pattern.track[t].row[r]; const unsigned h = ((first + r) * 7919u + t * 104729u) >> 3; const int st = first + r - 7;
        if (st < 0 || st > 127) { memset(&row, 0, sizeof(row)); continue; }
        strcpy(row.note, notes[h & 7]); snprintf(row.instr, 4, "%02u", h % 48); snprintf(row.fx[0], 5, h & 32 ? "V%02u" : "---", h % 100); snprintf(row.fx[1], 5, h & 64 ? "R%02u" : "---", h % 90);
    }
}
static hControl make(int kind, int x, int y, int w, int h, uint32_t style, const char* text = "", void* data = nullptr, const uint32_t* colors = nullptr, int value = 0)
{
    strControlProperties p; p.x = x; p.y = y; p.w = w; p.h = h; p.style = style; p.text = text; p.data = data; p.colors = colors; p.value = value;
    switch (kind) { case 0: return display.createControl<cLabel>(&p); case 1: return display.createControl<cBgLabel>(&p); case 2: return display.createControl<cTracker>(&p); case 3: return display.createControl<cSongPlayer>(&p); case 4: return display.createControl<cBar>(&p); case 5: return display.createControl<cList>(&p); case 6: return display.createControl<cHorizontalTracker>(&p); }
    return -1;
}
static void global()
{
    title = make(0, 0, 0, 799, 27, controlStyleShow | controlStyleCenterY | controlStyleFont4 | controlStyleBackground, "Pattern 1", nullptr, display.getTheme().topBarLabelColors);
    right = make(0, 700, 0, 100, 27, controlStyleShow | controlStyleCenterY | controlStyleFont4, "172.0 BPM", nullptr, display.getTheme().topBarLabelColors);
    timerLabel = make(0, 600, 0, 90, 27, controlStyleShow | controlStyleCenterY | controlStyleFont4, timeText, nullptr, display.getTheme().topBarLabelColors);
    display.setModulesControlDestroyPoint();
    for (hControl h : { title, right, timerLabel }) display.refreshControl(h);
}
static const char* const kPatternLabels[8] = { "Preview", "Fill", "Invert", "Transpose", "Note", "Instrument", "FX 1", "FX 2" };
static const char* const kSongLabels[8] = { "Add Slot", "Delete", "Section", "Loop", "Mute", "Solo", "Tempo", "Length" };
static void labels(const char* const* text)
{
    for (int i = 0; i < 8; i++) label[i] = make(0, 100 * i + 50, 424, 94, 55, controlStyleShow | controlStyleCenterX | controlStyleFont3 | controlStyleCenterY, text[i], nullptr, display.getTheme().activeLabelsColors);
    bg = make(1, 0, 425, 800, 54, controlStyleNoTransparency | controlStyleShow, nullptr, nullptr, nullptr, 255);
    for (auto l : label) display.refreshControl(l);
    display.refreshControl(bg);
}
static strList popup[5]; static char* popupNames[48]; static char popupText[48][24];
static void patternScreen(bool horizontal = false)
{
    display.resetControlQueue(); display.destroyModulesControls(); labels(kPatternLabels);
    for (int i = 0; i < 5; i++) { popup[i].length = 48; popup[i].linesCount = 13; popup[i].start = 0; popup[i].data = popupNames; popup[i].selectTab = nullptr; popup[i].selectionActive = 0; lists[i] = make(5, 100 * i + 1, 58, 97, 364, controlStyleBackground, nullptr, &popup[i]); }
    grid = make(horizontal ? 6 : 2, 0, 28, 800, 395, controlStyleShow | controlStyleFont4, nullptr, &pattern, display.getTheme().patternTrackerColors, 1);
    display.refreshControl(grid); display.setControlText(title, "Pattern 1"); display.refreshControl(title); display.synchronizeRefresh();
}
static player_data_t song; static uint8_t songList[255], bitmask[255], mutes[8], edit = 0; static char names[21 * 16]; static localList_t slots; static char* slotNames[255];
static void songScreen()
{
    display.resetControlQueue(); display.destroyModulesControls(); labels(kSongLabels);
    memset(&song, 0, sizeof(song)); song.songLength = 60; for (int i = 0; i < 255; i++) { songList[i] = (uint8_t)(1 + i % 20); bitmask[i] = (uint8_t)(i * 37 + 85); slotNames[i] = popupText[i % 48]; }
    song.songData = songList; song.isEditMode = &edit; song.isListActive = 1; song.selection.isActive = 1; song.selection.patternSelectionLength = 1; song.selection.trackSelectionLength = 1;
    slots.length = 60; slots.linesCount = 12; slots.names = slotNames; slots.data = songList; slots.icon.useSpecialIcons = 0; song.list = &slots; song.normalTracksCount = song.midiTracksCount = 8;
    song.normalPatternsBitmask = song.midiPatternsBitmask = bitmask; song.normalTracksMute = song.midiTracksMute = mutes; song.normalTracksNames = song.midiTracksNames = names; song.normalTracksNamesBuffLen = song.midiTracksNamesBuffLen = 21; song.loopStart = song.loopEnd = song.queuedPos = -1;
    for (int i = 0; i < 16; i++) snprintf(names + 21 * i, 21, "Track %d", i + 1);
    side = make(3, 0, 28, 800, 390, controlStyleShow | controlStyleFont4); display.setControlData(side, &song); // as cSongEditor does
    display.refreshControl(side); display.setControlText(title, "Song"); display.refreshControl(title); display.synchronizeRefresh();
}
static void mixerScreen()
{
    display.resetControlQueue(); display.destroyModulesControls(); labels(kSongLabels);
    for (int i = 0; i < 8; i++) { bars[i] = make(4, 100 * i + 1, 58, 97, 364, controlStyleShow | controlStyleValue_0_100 | controlStyleBackground, nullptr, nullptr, nullptr, 50); display.refreshControl(bars[i]); }
    display.setControlText(title, "Mixer"); display.refreshControl(title); display.synchronizeRefresh();
}
// ---- one pass of the main loop
static double longest = 0; static double dispWall = 0; static uint32_t passes = 0;
static void pass()
{
    double a; { Model m; a = now(); } inDisplay = true; display.update(); sync(); inDisplay = false; const double d = now() - a; dispWall += d; longest = std::max(longest, d);
#ifdef DISPLAY_C
    chip.finish();
#endif
    bus(kOtherLoop); passes++;
}
static void reset() { sync(); longest = dispWall = dispCpu = dispBus = 0; passes = 0; bytesSent = 0; swaps.clear(); }
static void settle() { for (int i = 0; i < 1000; i++) { const double end = now() + 5000; while (now() < end) pass(); if (display.isControlsRefreshProcessIdle()) break; } const double end = now() + 40000; while (now() < end) pass(); }
struct Result { double seconds, shown, latency, worst; };
// an action every "every" us; latency: from the action to the first panel frame that shows it
template<class F> static Result play(double every, double seconds, F action)
{
    settle(); reset(); const double start = now(); double next = start; std::vector<double> asked; int n = 0;
    while (now() < start + seconds * 1e6) { if (now() >= next) { asked.push_back(next); action(n++); next += every; } pass(); }
    const double end = now(); std::vector<double> s; for (double x : swaps) if (x <= end) s.push_back(x);
    double sum = 0, worst = 0; int c = 0; for (double a : asked) { auto i = std::upper_bound(s.begin(), s.end(), a + 1); if (i == s.end()) break; sum += *i - a; worst = std::max(worst, *i - a); c++; }
    return { (end - start) / 1e6, s.size() / ((end - start) / 1e6), c ? sum / c / 1000 : 0, worst / 1000 };
}
static void report(const char* what, const Result& r)
{
    printf("%-35s | %5.1f | %6.1f | %6.1f | %5.1f | %6.0f | %5.0f | %6.0f\n", what, r.shown, r.latency, r.worst, dispWall / (r.seconds * 1e6) * 100, longest, dispWall / passes, bytesSent / r.seconds / 1000);
}
static double began = 0;
static double untilQuiet() // from now until the last panel frame that changes something
{
    reset(); const double start = began = now(); int still = 0; uint32_t f = frames;
    while (still < 3000 && now() < start + 3e6) { pass(); if (frames != f || !display.isControlsRefreshProcessIdle()) { still = 0; f = frames; } else still++; }
    return swaps.empty() ? 0 : (swaps.back() - start) / 1000;
}
static uint32_t pictureHash() { uint32_t h = 2166136261u; const int shown = back ^ 1; for (int i = 0; i < 2048; i++) { h = (h ^ dl[shown][i]) * 16777619u; if (dl[shown][i] == 0) break; } return h; }

static void everything()
{
    printf("audio load %.0f %%, coprocessor %.2f us per word\n%-35s | shown | delay  | worst  | main  | longest| mean  | sent\n%-35s | per s |   ms   |   ms   | loop %%| pass us| us    | kB/s\n", load * 100, kCopro, "", "");
    patternScreen(); settle();
    report("idle, pattern screen", play(1e9, 1, [](int) {}));
    static int row; row = 7;
    report("playback, 172 BPM 1/16", play(87209, 4, [](int n) { fillPattern(row = (row + 1) % 128); display.refreshControl(grid); (void)n; }));
    report("playback with timer and title", play(87209, 4, [](int n) { fillPattern(row = (row + 1) % 128); display.refreshControl(grid); snprintf(timeText, sizeof(timeText), "0:%02d", n % 60); display.refreshControl(timerLabel); display.refreshControl(title); }));
    report("fast scrolling, 100 steps a second", play(10000, 3, [](int) { fillPattern(row = (row + 1) % 128); display.refreshControl(grid); }));
    mixerScreen(); settle();
    report("encoder, 100 steps/s: bar and label", play(10000, 3, [](int n) { display.setControlValue(bars[2], n % 100); display.refreshControl(bars[2]); display.setControlText(label[2], kPatternLabels[n % 8]); display.refreshControl(label[2]); }));
    report("8 bars redrawn 30 times a second", play(33333, 3, [](int n) { for (int i = 0; i < 8; i++) { display.setControlValue(bars[i], (n * 7 + i * 13) % 100); display.refreshControl(bars[i]); } }));
    // from the action to the last panel frame that belongs to it, at 24 different moments of the panel frame
    auto whole = [](const char* what, auto action, void (*before)() = nullptr) { double sum = 0, worst = 0, first = 0; for (int i = 0; i < 24; i++) { if (before) before(); settle(); const double until = now() + i * kPanel / 24; while (now() < until) pass(); action(i); const double t = untilQuiet(); sum += t; worst = std::max(worst, t); first += (swaps.empty() ? 0 : swaps.front() - began) / 1000; } printf("%-44s | %5.1f | %5.1f | %5.1f\n", what, first / 24, sum / 24, worst); };
    printf("%-44s | first | all   | worst (ms until shown)\n", "");
    whole("one encoder step: bar and its label", [](int n) { display.setControlValue(bars[2], 30 + n); display.refreshControl(bars[2]); display.setControlText(label[2], kPatternLabels[n % 8]); display.refreshControl(label[2]); });
    whole("8 labels", [](int n) { for (int i = 0; i < 8; i++) { display.setControlText(label[i], n % 2 ? kSongLabels[i] : kPatternLabels[i]); display.refreshControl(label[i]); } });
    whole("open the pattern screen", [](int) { patternScreen(); }, songScreen);
    whole("open the song screen", [](int) { songScreen(); }, mixerScreen);
    whole("open the mixer", [](int) { mixerScreen(); }, songScreen);
    whole("open the pattern screen, steps in columns", [](int) { patternScreen(true); }, mixerScreen);
    whole("a list moves by 1 entry", [](int n) { display.setControlValue(lists[0], n % 2); display.refreshControl(lists[0]); }, [] { patternScreen(); display.setControlShow(lists[0]); display.refreshControl(lists[0]); });
    whole("a list moves by 20 entries", [](int n) { display.setControlValue(lists[0], 20); display.refreshControl(lists[0]); }, [] { patternScreen(); popup[0].start = 0; display.setControlShow(lists[0]); display.refreshControl(lists[0]); });
    whole("playback step: pattern, timer, title", [](int n) { if (n == 0) { patternScreen(); settle(); } fillPattern(row = (row + 1) % 128); display.refreshControl(grid); snprintf(timeText, sizeof(timeText), "0:%02d", n % 60); display.refreshControl(timerLabel); display.refreshControl(title); });
}
// The same 400 random actions in every version, at random moments of a refresh; the picture is taken every tenth action
static uint32_t stress()
{
    uint32_t seed = 12345, h = 0; auto rnd = [&](uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % n; };
    int screen = 0; bool popups = false; patternScreen();
    for (int i = 0; i < 400; i++)
    {
        const uint32_t a = rnd(12), n = rnd(100);
        if (a == 0) { screen = (int)rnd(4); popups = false; if (screen == 0) patternScreen(); else if (screen == 1) songScreen(); else if (screen == 2) mixerScreen(); else patternScreen(true); }
        else if (a < 4) { const int l = (int)rnd(8); display.setControlText(label[l], n & 1 ? kSongLabels[n % 8] : kPatternLabels[n % 8]); display.refreshControl(label[l]); }
        else if (a < 6) { display.setControlText(title, n & 1 ? "Kick" : "Snare"); display.refreshControl(title); }
        else if (a < 7) { popupText[0][0] = 'A' + n % 26; }
        else if (screen == 2) { const int b = (int)rnd(8); display.setControlValue(bars[b], (int)n); display.refreshControl(bars[b]); }
        else if (screen == 1) { display.refreshControl(side); }
        else if (a < 9) { fillPattern((int)n); display.refreshControl(grid); }
        else { popups = !popups; for (int l = 0; l < 1; l++) { if (popups) { display.setControlShow(lists[l]); display.setControlValue(lists[l], (int)(n + l) % 48); } else display.setControlHide(lists[l]); display.refreshControl(lists[l]); } display.refreshControl(bg); display.synchronizeRefresh(); settle(); } // a list that is stopped on its way ends in another scroll position
        if (n & 1) display.synchronizeRefresh();
        for (uint32_t k = rnd(400); k > 0; k--) pass();
        if (i % 10 == 9) { settle(); settle(); h = (h ^ pictureHash()) * 16777619u;
#ifdef TW_TRACE
            printf("\n#%d screen %d popups %d list %d %08lx", i, screen, popups, display.isControlsRefreshProcessIdle(), (unsigned long)pictureHash());
            if (i == TW_TRACE) for (int k = 0; dl[back ^ 1][k]; k++) printf("\nw%d %08lx", k, (unsigned long)dl[back ^ 1][k]);
#endif
        }
    }
    return h;
}
int main()
{
    extern Timer* simTimer; simTimer = &timerObject; tw_timer_start(); for (int i = 0; i < 48; i++) { snprintf(popupText[i], 24, "%d. Kick", i + 1); popupNames[i] = popupText[i]; }
    pattern.init(); pattern.showTrackNames = false; pattern.patternLength = 128; pattern.selectState = 1; fillPattern(7);
#ifndef DISPLAY_C
    displayList::setFontMetrics(oldFont);
#endif
    display.begin(&chip, &timerObject); global(); songScreen(); settle(); patternScreen(); settle(); 
    // the same picture from both ways of drawing: compared between the versions by the script
    printf("pictures:"); patternScreen(); settle(); printf(" %08lx", (unsigned long)pictureHash()); songScreen(); settle(); printf(" %08lx", (unsigned long)pictureHash()); mixerScreen(); settle(); printf(" %08lx", (unsigned long)pictureHash()); patternScreen(true); settle(); printf(" %08lx", (unsigned long)pictureHash()); printf("; after 400 random actions %08lx\n", (unsigned long)stress());
#ifdef TW_PICTURES_ONLY
    printf("dropped commands %lu, overflows %lu\n", (unsigned long)displayList::droppedCommands, (unsigned long)displayList::overflows); return 0;
#endif
    for (double l : { 0.2, 0.8 }) { load = l; kCopro = 0; everything(); }
    load = 0.2; kCopro = 0.1; everything();
#ifdef DISPLAY_C
    printf("display list memory used: %lu bytes; dropped commands %lu, overflows %lu\n", (unsigned long)cDisplay::displayListMemory(), (unsigned long)displayList::droppedCommands, (unsigned long)displayList::overflows);
#endif
    return 0;
}
