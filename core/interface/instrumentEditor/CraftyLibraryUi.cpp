// Twisted (Phase 2, TWP-F02 / TWP-F03): CRAFTY's preset library (Load screen) and the Mutate page (CraftyLibraryUi.h).
#include "instrumentEditor/instrumentEditor.h"
#if GUI_HANDLE_SYNTH && !defined(TRACKER_MINI)

#include "instrumentEditor/CraftyLibraryUi.h"

#include "PolySynth/Patch.h"
#include "core/interfacePopups.h"
#include "engines/CraftyBanks.h"
#include "engines/CraftyLibrary.h"
#include "engines/CraftyMutate.h"
#include "engines/CraftySynthVoice.h"
#include "cr_section_macros.h"
#include "fileManager.h"
#include "mtAudioEngine.h"
#include "util_string.h"
#include "Platform.h"
#include "Tracker.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>

extern uint8_t externalRamScratchBuff[];

namespace
{
cInstrumentEditor* IE = &instrumentEditor;
using namespace crafty_banks;
namespace lib = crafty_library;

FileSystem* fs()
{
    return Tracker::getInstance()->getPlatform()->getFileSystem();
}
uint32_t now()
{
    return Tracker::getInstance()->getPlatform()->getTimer()->micros();
}
int partIdx()
{
    return mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
}
polysynth::Patch& partPatch()
{
    return IE->getSynth()->getPatch(partIdx());
}
bool partIsCrafty()
{
    const int p = partIdx();
    return p >= 0 && p < kSynthInstrumentsCount && lib::isCrafty(partPatch());
}
void refreshLabel(int i, const char* text, const char* text2, bool active = true)
{
    display.setControlText(IE->label[i], text);
    display.setControlText2(IE->label[i], text2);
    display.setControlValue(IE->label[i], text2[0] ? 1 : 0); // 1: two lines (text2 shown)
    display.setControlColors(IE->label[i], active ? display.getTheme().activeButtonLabelsColors
                                                  : display.getTheme().inactiveButtonLabelsColors);
    display.setControlShow(IE->label[i]);
    display.refreshControl(IE->label[i]);
}

// A popup keeps the pointers it is given and is drawn later, so its text lives here, not on the stack (TWP-072).
// The screen has one popup: a newer one replaces both its lines and this text, before the next draw.
constexpr size_t kPopupLen = 48;
__NOINIT(EXTERNAL_RAM) char popupText[2][kPopupLen]; // always written before it is shown
void showPopup(const char* line1)
{
    std::snprintf(popupText[0], kPopupLen, "%s", line1);
    mtPopups.show(0, popupText[0]);
}
void showPopup(const char* line1, const char* line2)
{
    std::snprintf(popupText[0], kPopupLen, "%s", line1);
    std::snprintf(popupText[1], kPopupLen, "%s", line2);
    mtPopups.show(0, popupText[0], popupText[1]);
}

// a yes / cancel question over the current screen: `yes` runs on Yes, `after` on either
void (*askYes)() = nullptr;
void (*askAfter)() = nullptr;
void askDone(bool yes)
{
    IE->ip->unblockAllInputs();
    mtPopups.hideInfoPopup();
    if (yes && askYes) // then `after` draws its screen again
        askYes();
    if (askAfter)
        askAfter();
}
void ask(const char* line1, const char* line2, void (*yes)(), void (*after)())
{
    askYes = yes;
    askAfter = after;
    for (uint8_t i = 0; i < 8; i++)
        refreshLabel(i, "", "");
    display.setControlColors(IE->label[6], display.getTheme().highlightedButtonLabelsColors);
    display.setControlColors(IE->label[7], display.getTheme().highlightedButtonLabelsColors);
    display.setControlText(IE->label[6], "Cancel");
    display.setControlText(IE->label[7], "Yes");
    display.refreshControl(IE->label[6]);
    display.refreshControl(IE->label[7]);
    mtPopups.showInfoPopup(line1, line2);
    display.setControlValue(IE->bgLabel, 255);
    display.setControlShow(IE->bgLabel);
    display.refreshControl(IE->bgLabel);
    display.synchronizeRefresh();
    IE->ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    IE->ip->blockAllInputsExcept(interfaceButton6, interfaceButton7);
    IE->ip->setButtonObj(interfaceButton6, buttonPress, []() { askDone(false); });
    IE->ip->setButtonObj(interfaceButton7, buttonPress, []() { askDone(true); });
}

// what a load or Save As cannot keep: the values and the arp pattern ("" when they are exact)
void valuesText(const lib::Fit& f, char* out, size_t n)
{
    if (f.missed > 1 && f.patternDiffers)
        std::snprintf(out, n, "%d values and the arp pattern can't be kept", f.missed);
    else if (f.missed == 1 && f.patternDiffers)
        std::snprintf(out, n, "%.9s and the arp pattern can't be kept", CR_P[f.missedId].name);
    else if (f.missed > 1)
        std::snprintf(out, n, "%d values can't be kept", f.missed);
    else if (f.missed == 1)
        std::snprintf(out, n, "%.9s can't be kept", CR_P[f.missedId].name);
    else if (f.patternDiffers)
        std::snprintf(out, n, "Its arp pattern can't be kept");
    else
        out[0] = 0;
}
// and the wavetable files ("" when both are there, unchanged; a moved file is named, though it plays exactly)
void tablesText(const lib::Fit& f, char* out, size_t n)
{
    static constexpr const char* kWhat[] = { "",        "",          "moved",       "changed",
                                             "in several folders", "not on the card", "not read yet", "path too long" };
    const char* w[2] = { kWhat[static_cast<int>(f.tables[0])], kWhat[static_cast<int>(f.tables[1])] };
    if (w[0][0] && w[0] == w[1])
        std::snprintf(out, n, "Table files 1 and 2: %s", w[0]);
    else if (w[0][0] && w[1][0])
        std::snprintf(out, n, "Table 1: %s, 2: %s", w[0], w[1]);
    else if (w[0][0] || w[1][0])
        std::snprintf(out, n, "Table %d File: %s", w[0][0] ? 1 : 2, w[0][0] ? w[0] : w[1]);
    else
        out[0] = 0;
}
// the question before a load or Save As that is not exact: what is lost, then `end`
void fitQuestion(const lib::Fit& f, const char* end, char* line1, size_t n1, char* line2, size_t n2)
{
    char values[48];
    valuesText(f, values, sizeof values);
    if (!f.tablesExact())
    {
        tablesText(f, line1, n1);
        std::snprintf(line2, n2, "%s%s%s", values, values[0] ? ". " : "", end);
        return;
    }
    std::snprintf(line1, n1, "%s", values);
    std::snprintf(line2, n2, "%s", end);
}

// a file name from a preset or bank name (FAT's forbidden characters become '_')
void fileNameOf(const char* name, char* out, size_t n)
{
    size_t k = 0;
    for (const char* c = name; *c && k + 1 < n; c++)
        out[k++] = std::strchr("\\/:*?\"<>|", *c) ? '_' : *c;
    while (k > 0 && out[k - 1] == ' ')
        k--;
    out[k] = 0;
    if (k == 0)
        std::snprintf(out, n, "Preset");
}
// <folder>/<name>.crbank, or "<name> 2" ... when that is taken
void freePath(const char* folder, const char* name, char* out, size_t n)
{
    char base[48];
    fileNameOf(name, base, sizeof base);
    std::snprintf(out, n, "%s/%s.crbank", folder, base);
    for (int k = 2; k < 1000 && fs()->exists(out); k++)
        std::snprintf(out, n, "%s/%s %d.crbank", folder, base, k);
}

// ================================================================== the library (Load screen)
// The lists live in the shared scratch buffer above the stock patch list (the browser owns it while it is open).
constexpr uint32_t kScratchOffset = 32 * 1024;
constexpr int kMaxBanks = 64;
constexpr int kNameLen = 16; // "= " + 12 + terminator, rounded
struct LibLists
{
    char bankPathBuf[8 * 1024];
    char* bankPath[kMaxBanks];
    char bankLabel[kMaxBanks][40];
    char* bankLabelPtr[kMaxBanks];
    char name[kMaxEntries][kNameLen];
    char* namePtr[kMaxEntries];
};
static_assert(kScratchOffset + sizeof(LibLists) < 128 * 1024, "the library lists stay in the scratch buffer's first 128 KB");
LibLists& L()
{
    return *reinterpret_cast<LibLists*>(externalRamScratchBuff + kScratchOffset);
}

struct LibState
{
    bool open;
    int banks, libraryBanks; // all the banks; the first `libraryBanks` are the library's
    int bank, entry, count;
    bool bankOk;
    int matchBank, matchEntry; // the bank entry that is the sound the part had (-1: none)
    cr_patch_t before;         // that sound
    int beforeTables[2];       // and its wavetable files
    bool beforeValid;
    void (*patches)();
    int lastBank, lastEntry; // where the library was left
    char line[64], line2[96]; // a question's text
};
__NOINIT(EXTERNAL_RAM) alignas(8) uint8_t libBytes[sizeof(LibState)]; // as the Mutate state below (IR-013)
bool sInit = false;
LibState& st()
{
    if (!sInit)
    {
        std::memset(static_cast<void*>(libBytes), 0, sizeof libBytes);
        new (libBytes) LibState();
        sInit = true;
    }
    return *reinterpret_cast<LibState*>(libBytes);
}

void libShowLists();

int listBankFolder(const char* folder, int at, bool user)
{
    LibLists& l = L();
    char* paths[kMaxBanks];
    const int used = at == 0 ? 0 : static_cast<int>(std::strlen(l.bankPath[at - 1]) + (l.bankPath[at - 1] - l.bankPathBuf) + 1);
    const int n = listBanks(fs(), folder, l.bankPathBuf + used, static_cast<int>(sizeof l.bankPathBuf) - used, paths,
                            kMaxBanks - at);
    for (int i = 0; i < n; i++)
    {
        l.bankPath[at + i] = paths[i];
        const char* slash = std::strrchr(paths[i], '/');
        char nm[36];
        std::snprintf(nm, sizeof nm, "%s", slash ? slash + 1 : paths[i]);
        if (char* dot = std::strstr(nm, ".crbank"))
            *dot = 0;
        std::snprintf(l.bankLabel[at + i], sizeof l.bankLabel[0], "%s%s", user ? "My: " : "", nm);
        l.bankLabelPtr[at + i] = l.bankLabel[at + i];
    }
    return n;
}

// banks copied into /Crafty/Banks/Import: checked, copied to your banks, the original moved to Import/Imported
void importBanks()
{
    static constexpr const char* kImport = "/Crafty/Banks/Import";
    static constexpr const char* kDone = "/Crafty/Banks/Import/Imported";
    if (!fs()->exists(kImport))
    {
        fs()->mkdir(0, kImport);
        return;
    }
    char buf[2048];
    char* paths[16];
    const int n = listBanks(fs(), kImport, buf, sizeof buf, paths, 16);
    int done = 0, refused = 0;
    char why[40] = {};
    for (int i = 0; i < n; i++)
    {
        const char* slash = std::strrchr(paths[i], '/');
        char nm[48];
        std::snprintf(nm, sizeof nm, "%s", slash ? slash + 1 : paths[i]);
        if (char* dot = std::strstr(nm, ".crbank"))
            *dot = 0;
        char to[128];
        freePath(kUserDir, nm, to, sizeof to);
        const Status s = copyBank(fs(), paths[i], to);
        if (s != Status::kOk)
        {
            refused++;
            std::snprintf(why, sizeof why, "%s", statusText(s));
            continue;
        }
        if (!fs()->exists(kDone))
            fs()->mkdir(0, kDone);
        char moved[128];
        freePath(kDone, nm, moved, sizeof moved);
        fs()->rename(paths[i], moved);
        done++;
    }
    if (done || refused)
    {
        char a[48], b[48];
        std::snprintf(a, sizeof a, "Imported %d bank%s", done, done == 1 ? "" : "s");
        std::snprintf(b, sizeof b, refused ? "%d refused: %s" : "", refused, why);
        showPopup(a, b);
    }
}

void libLoadBankNames()
{
    LibState& s = st();
    LibLists& l = L();
    Header h{};
    s.bankOk = s.banks > 0 && check(fs(), l.bankPath[s.bank], &h) == Status::kOk;
    s.count = 0;
    if (s.bankOk)
    {
        char names[32][13];
        for (int first = 0; first < h.count; first += 32)
        {
            const int got = readNames(fs(), l.bankPath[s.bank], first, 32, names);
            for (int i = 0; i < got; i++)
            {
                const bool cur = s.bank == s.matchBank && first + i == s.matchEntry;
                std::snprintf(l.name[first + i], kNameLen, "%s%s", cur ? "= " : "", names[i]);
                l.namePtr[first + i] = l.name[first + i];
            }
            s.count = first + got;
            if (got < 32)
                break;
        }
    }
    if (!s.bankOk)
    {
        std::snprintf(l.name[0], kNameLen, s.banks ? "(damaged)" : "(no banks)");
        l.namePtr[0] = l.name[0];
    }
    s.entry = std::clamp(s.entry, 0, std::max(0, s.count - 1));
}

// the highlighted preset plays (as the part's preset and knobs). Returns how it fits.
lib::Fit libPreview()
{
    LibState& s = st();
    lib::Fit f;
    if (!s.bankOk || s.count == 0)
        return f;
    Entry e;
    TableRefs refs;
    if (readEntry(fs(), L().bankPath[s.bank], s.entry, e, &refs) != Status::kOk)
    {
        mtPopups.show(0, "Error reading preset");
        return f;
    }
    float knobs[CR_NP];
    int tables[2];
    f = lib::fitEntry(fs(), e, refs, knobs, tables);
    lib::applyToPart(partPatch(), f.base, knobs, tables);
    char t[48], v[48];
    tablesText(f, t, sizeof t);
    valuesText(f, v, sizeof v);
    if (t[0] && v[0])
        showPopup(t, v);
    else if (t[0] || v[0])
        showPopup(t[0] ? t : v);
    return f;
}

void retriggerPreview()
{
    const int part = partIdx();
    for (auto [button, note] : { std::pair{ interfaceButton4, cInstrumentEditor::kSynthPreviewNote1 },
                                 std::pair{ interfaceButton5, cInstrumentEditor::kSynthPreviewNote2 } })
        if (IE->buttons->isButtonPressed(button))
        {
            IE->getSynth()->triggerTestNote(part, note, false);
            IE->getSynth()->triggerTestNote(part, note, true);
        }
}

void libMoveEntry(int d)
{
    LibState& s = st();
    if (s.count == 0)
        return;
    const int e = std::clamp(s.entry + d, 0, s.count - 1);
    if (e == s.entry)
        return;
    s.entry = e;
    libShowLists();
    libPreview();
    retriggerPreview();
}

void libMoveBank(int d)
{
    LibState& s = st();
    if (s.banks == 0)
        return;
    s.bank = (s.bank + d + s.banks) % s.banks;
    s.entry = 0;
    libLoadBankNames();
    libShowLists();
    libPreview();
    retriggerPreview();
}

void libExport()
{
    LibState& s = st();
    if (!s.bankOk || s.count == 0)
        return;
    Entry e;
    TableRefs refs;
    if (readEntry(fs(), L().bankPath[s.bank], s.entry, e, &refs) != Status::kOk)
        return;
    char to[128];
    makeFolders(fs());
    freePath(kExportDir, e.patch.name, to, sizeof to);
    const Status r = writeOne(fs(), to, e.patch.name, e, &refs);
    mtPopups.show(0, r == Status::kOk ? "Exported to Crafty/Banks/Export" : statusText(r));
}

void libLoadNow()
{
    LibState& s = st();
    const int part = partIdx();
    IE->getSynth()->triggerTestNote(part, cInstrumentEditor::kSynthPreviewNote1, false);
    IE->getSynth()->triggerTestNote(part, cInstrumentEditor::kSynthPreviewNote2, false);
    Entry e;
    TableRefs refs;
    if (readEntry(fs(), L().bankPath[s.bank], s.entry, e, &refs) != Status::kOk)
    {
        mtPopups.show(0, "Error reading preset");
        return;
    }
    float knobs[CR_NP];
    int tables[2];
    const lib::Fit f = lib::fitEntry(fs(), e, refs, knobs, tables);
    lib::applyToPart(partPatch(), f.base, knobs, tables); // as previewed, again: nothing else may have changed it since

    char name[13];
    std::snprintf(name, sizeof name, "%s", e.patch.name);
    IE->getSynth()->setPatchName(part, name);
    polystrncpy(mtProject.values.synthPart[part].patchName, name, sizeof(SynthPartSettings::patchName));
    IE->getSynth()->initSynthPartMacrosValues(part, mtProject.values.synthPart[part]);
    engine.refreshSynthInstrumentParams(mtProject.values.synthPart[part], part);
    IE->getSynth()->savePatchToWorkspace(part);
    newFileManager.setProjectStructChanged();
    s.lastBank = s.bank;
    s.lastEntry = s.entry;
    s.open = false;
    IE->showSynthParamsScreen();
    IE->setSynthParamsScreenFunct();
}

void libSetButtons();
void libShowScreen();

void libConfirm()
{
    LibState& s = st();
    if (!s.bankOk || s.count == 0)
        return;
    Entry e;
    TableRefs refs;
    if (readEntry(fs(), L().bankPath[s.bank], s.entry, e, &refs) != Status::kOk)
        return;
    float knobs[CR_NP];
    int tables[2];
    const lib::Fit f = lib::fitEntry(fs(), e, refs, knobs, tables);
    if (f.exact())
    {
        libLoadNow();
        return;
    }
    // not silently: a preset that cannot load exactly is loaded only when you say so
    fitQuestion(f, "Load anyway?", s.line, sizeof s.line, s.line2, sizeof s.line2);
    ask(s.line, s.line2, &libLoadNow,
        []()
        {
            if (st().open)
            {
                libShowScreen();
                libSetButtons();
            }
        });
}

void libShowLists()
{
    LibState& s = st();
    LibLists& l = L();
    // the banks: columns 1 to 4
    IE->list1Data.start = s.bank;
    IE->list1Data.linesCount = 14;
    IE->list1Data.length = static_cast<uint16_t>(s.banks);
    IE->list1Data.data = l.bankLabelPtr;
    IE->list1Data.lineWidthMax = 0;
    display.setControlData(IE->list1Control, &IE->list1Data);
    display.setControlValue(IE->list1Control, s.bank);
    display.setControlPosition(IE->list1Control, (800 / 8) * 1 + 1, -1);
    display.setControlSize(IE->list1Control, (800 / 8) * 4 - 3, -1);
    display.setControlColors(IE->list1Control, display.getTheme().inactiveListColors);
    display.setControlShow(IE->list1Control);
    display.refreshControl(IE->list1Control);
    // the presets: columns 6 and 7 (where the patches are)
    IE->list2Data.start = s.entry;
    IE->list2Data.linesCount = 14;
    IE->list2Data.length = static_cast<uint16_t>(std::max(1, s.count));
    IE->list2Data.data = l.namePtr;
    IE->list2Data.lineWidthMax = 0;
    display.setControlData(IE->list2Control, &IE->list2Data);
    display.setControlValue(IE->list2Control, s.entry);
    display.setControlPosition(IE->list2Control, (800 / 8) * 6 + 1, -1);
    display.setControlSize(IE->list2Control, (800 / 8) * 2 - 3, -1);
    display.setControlColors(IE->list2Control, display.getTheme().activeListColors);
    display.setControlShow(IE->list2Control);
    display.refreshControl(IE->list2Control);
}

void libShowScreen()
{
    for (int i = 1; i < 6; i++)
    {
        display.setControlHide(IE->barControl[i]);
        display.refreshControl(IE->barControl[i]);
    }
    display.setControlHide(IE->modelListControl);
    display.refreshControl(IE->modelListControl);
    IE->titleBar->setTitle("CRAFTY Library");
    display.setControlValue(IE->bgLabel, 223); // the backgrounds of labels 0-4, 6 and 7
    display.setControlShow(IE->bgLabel);
    display.refreshControl(IE->bgLabel);
    refreshLabel(0, "Patches", "");
    refreshLabel(1, "Bank", "-");
    refreshLabel(2, "Bank", "+");
    refreshLabel(3, "Export", "Preset");
    refreshLabel(6, "Cancel", "");
    refreshLabel(7, "Load", "", st().bankOk && st().count > 0);
    libShowLists();
    display.synchronizeRefresh();
}

void libButtons(uint8_t button)
{
    switch (button)
    {
        case interfaceButton0:
        {
            void (*back)() = st().patches;
            st().open = false;
            IE->revertPatch(); // the sound before the library's previews
            display.setControlHide(IE->list1Control);
            display.refreshControl(IE->list1Control);
            for (int i = 1; i < 6; i++) // the stock browser draws over the params screen's bars
                display.setControlShow(IE->barControl[i]);
            display.setControlShow(IE->modelListControl);
            if (back)
                back();
            break;
        }
        case interfaceButton1: libMoveBank(-1); break;
        case interfaceButton2: libMoveBank(1); break;
        case interfaceButton3: libExport(); break;
        case interfaceButton7: libConfirm(); break;
        default: break;
    }
}

void libArrows(uint8_t button, uint8_t state)
{
    if (state != buttonPress)
        return;
    switch (button)
    {
        case interfaceButtonUp: libMoveEntry(-1); break;
        case interfaceButtonDown: libMoveEntry(1); break;
        case interfaceButtonLeft: libMoveBank(-1); break;
        case interfaceButtonRight: libMoveBank(1); break;
        default: break;
    }
}

void libCancel() // as the stock Cancel: the sound before the Load screen
{
    st().open = false;
    IE->revertPatch();
    const int part = partIdx();
    IE->getSynth()->triggerTestNote(part, cInstrumentEditor::kSynthPreviewNote1, false);
    IE->getSynth()->triggerTestNote(part, cInstrumentEditor::kSynthPreviewNote2, false);
    engine.refreshSynthInstrumentParams(mtProject.values.synthPart[part], part);
    IE->showSynthParamsScreen();
    IE->setSynthParamsScreenFunct();
}

void libPreviewNote(uint8_t button, uint8_t state) // as the stock Preview: held notes
{
    if (!st().bankOk || st().count == 0)
        return;
    const int note = button == interfaceButton5 ? cInstrumentEditor::kSynthPreviewNote2 : cInstrumentEditor::kSynthPreviewNote1;
    if (state == buttonPress)
        IE->getSynth()->triggerTestNote(partIdx(), note, true);
    else if (state == buttonRelease)
        IE->getSynth()->triggerTestNote(partIdx(), note, false);
}

void libSetButtons()
{
    IE->ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    for (uint8_t b : { interfaceButton0, interfaceButton1, interfaceButton2, interfaceButton3, interfaceButton7 })
        IE->ip->setButtonObj(b, buttonPress, libButtons);
    IE->ip->setButtonObj(interfaceButton4, libPreviewNote);
    IE->ip->setButtonObj(interfaceButton5, libPreviewNote);
    IE->ip->setButtonObj(interfaceButton6, buttonPress, libCancel);
    for (uint8_t b : { interfaceButtonUp, interfaceButtonDown, interfaceButtonLeft, interfaceButtonRight })
        IE->ip->setButtonObj(b, libArrows);
    IE->ip->setPotObj(interfacePot0, [](int16_t v) { libMoveEntry(interfaceGlobals.invertValForList ? -v : v); });
    IE->ip->setButtonObj(interfaceButtonMiniMiddle, buttonPress, libConfirm);
}

void libOpen()
{
    LibState& s = st();
    makeFolders(fs());
    recover(fs(), kMyPresets);
    importBanks();
    s.libraryBanks = listBankFolder(kLibraryDir, 0, false);
    s.banks = s.libraryBanks + listBankFolder(kUserDir, s.libraryBanks, true);
    // the sound the part had: which bank entry is it? (a library preset recalled with a project shows "= ")
    s.matchBank = s.matchEntry = -1;
    for (int b = 0; s.beforeValid && b < s.banks && s.matchBank < 0; b++)
    {
        if (check(fs(), L().bankPath[b], nullptr) != Status::kOk)
            continue;
        const int i = findEntry(
          fs(), L().bankPath[b],
          [](const Entry& e, const TableRefs& refs, const void* want)
          {
              const LibState& w = *static_cast<const LibState*>(want);
              return lib::sameSound(e.patch, w.before) && lib::tableNames(refs.t[0], w.beforeTables[0]) &&
                     lib::tableNames(refs.t[1], w.beforeTables[1]);
          },
          &s);
        if (i >= 0)
        {
            s.matchBank = b;
            s.matchEntry = i;
        }
    }
    if (s.matchBank >= 0)
    {
        s.bank = s.matchBank;
        s.entry = s.matchEntry;
    }
    else
    {
        s.bank = s.lastBank < s.banks ? s.lastBank : 0;
        s.entry = s.lastEntry;
    }
    s.open = true;
    libLoadBankNames();
    libShowScreen();
    libSetButtons();
    if (s.matchBank >= 0)
        mtPopups.show(0, "= the part's sound");
    else if (s.banks == 0)
        mtPopups.show(0, "No banks in Crafty/Banks");
}

// ================================================================== Mutate
constexpr int kGroupCount = 10;
constexpr const char* kGroupName[kGroupCount] = { "OSCILLATORS", "FILTER",  "AMP ENVELOPE", "FILTER ENV", "LFO + MOD",
                                                  "MATRIX",      "DRIVE",   "EFFECTS",      "PITCH",      "ARP" };
struct MutState
{
    bool open, locks, cumulative, sessionValid;
    int amount, row, preset, part;
    uint32_t groups; // the groups that mutate (a locked group's bit is clear)
    void (*back)();
    char rowText[kGroupCount + 1][28];
    char* rowPtr[kGroupCount + 1];
    char saveName[13];
    char amountText[8]; // the label keeps this pointer and is drawn later (TWP-070)
    char line[64], line2[96];
    lib::PartValues start; // the part as the session began: its preset and table files stay (review of f6e931a)
    Entry saveEntry; // Save As: what is written, and what a load of it gives back
    TableRefs saveRefs;
    lib::Fit saveFit;
};
// raw external RAM, built on first use: no static constructor may touch external RAM before main (IR-013)
__NOINIT(EXTERNAL_RAM) alignas(8) uint8_t mutBytes[sizeof(MutState)];
__NOINIT(EXTERNAL_RAM) alignas(8) uint8_t sessionBytes[sizeof(polysynth::crafty_mutate::Session)];
bool mInit = false;
MutState& mt()
{
    MutState& m = *reinterpret_cast<MutState*>(mutBytes);
    if (!mInit)
    {
        std::memset(static_cast<void*>(mutBytes), 0, sizeof mutBytes);
        new (mutBytes) MutState();
        m.amount = twisted::mutate::kDefaultAmount;
        m.groups = twisted::mutate::kDefaultGroups;
        new (sessionBytes) polysynth::crafty_mutate::Session();
        mInit = true;
    }
    return m;
}
polysynth::crafty_mutate::Session& session()
{
    return *reinterpret_cast<polysynth::crafty_mutate::Session*>(sessionBytes);
}

void mutSetButtons();
void mutShow();

void mutShowAmount()
{
    MutState& m = mt();
    std::snprintf(m.amountText, sizeof m.amountText, "%d%%", m.amount);
    refreshLabel(0, "Mutate", m.amountText);
}

// a new session from the part as it is now
void mutBegin()
{
    MutState& m = mt();
    float knobs[CR_NP];
    lib::readPart(partPatch(), m.preset, knobs);
    lib::readValues(partPatch(), m.start);
    cr_patch_t p;
    (void)polysynth::craftyPresetPatch(m.preset, &p);
    session().begin(p, knobs, now());
    m.part = partIdx();
    m.sessionValid = true;
}

void mutApply(const float* knobs, const char* what)
{
    MutState& m = mt();
    lib::applyOnStart(partPatch(), m.start, knobs);
    IE->getSynth()->setPatchDirty(m.part);
    newFileManager.setProjectStructChanged();
    mutShow();
    if (what)
        mtPopups.show(0, what);
}

// Mutate, checked: a result that would raise the DC is not taken (CraftyMutate.h, review of f6e931a)
void mutMutate()
{
    MutState& m = mt();
    using Guarded = polysynth::crafty_mutate::Session::Guarded;
    const Guarded g = session().mutateGuarded(m.amount, m.groups, m.cumulative, [](const cr_patch_t& p, float& dc)
                                              { return polysynth::craftyMeasureDc(&p, dc); });
    if (g == Guarded::kTaken)
        mutApply(session().knobs(), nullptr);
    else
        mtPopups.show(0, g == Guarded::kRefused ? "DC would rise: try again" : "Mutate needs a free CRAFTY slot");
}

void mutRows()
{
    MutState& m = mt();
    for (int g = 0; g < kGroupCount; g++)
    {
        const bool free = (m.groups >> g) & 1u;
        std::snprintf(m.rowText[g], sizeof m.rowText[g], "%s %s", free ? "    " : "LOCK", kGroupName[g]);
        m.rowPtr[g] = m.rowText[g];
    }
    std::snprintf(m.rowText[kGroupCount], sizeof m.rowText[0], "MODE %s", m.cumulative ? "CUMULATIVE" : "FROM START");
    m.rowPtr[kGroupCount] = m.rowText[kGroupCount];
}

void mutShow()
{
    MutState& m = mt();
    IE->showSynthPatchEditorScreen(); // the values as they are now
    IE->titleBar->setTitle("CRAFTY Mutate");
    display.setRemoveControlStyle(IE->label[6], controlStyleShowBitmap); // the editor's arrows
    display.setControlPosition(IE->label[4], (800 / 8) * 4 + (800 / 16), -1); // the middle of button 5 (TWP-073)
    display.setControlValue(IE->bgLabel, m.locks ? 193 : 255); // the backgrounds of the labels in use
    display.setControlShow(IE->bgLabel);
    display.refreshControl(IE->bgLabel);
    if (m.locks)
    {
        mutRows();
        IE->list2Data.start = m.row;
        IE->list2Data.linesCount = 14;
        IE->list2Data.length = kGroupCount + 1;
        IE->list2Data.data = m.rowPtr;
        IE->list2Data.lineWidthMax = 0;
        display.setControlHide(IE->paramsListControl);
        display.refreshControl(IE->paramsListControl);
        display.setControlHide(IE->modelListControl);
        display.refreshControl(IE->modelListControl);
        display.setControlData(IE->list2Control, &IE->list2Data);
        display.setControlValue(IE->list2Control, m.row);
        display.setControlPosition(IE->list2Control, (800 / 8) * 4 + 1, -1);
        display.setControlSize(IE->list2Control, (800 / 8) * 4 - 3, -1);
        display.setControlColors(IE->list2Control, display.getTheme().activeListColors);
        display.setControlShow(IE->list2Control);
        display.refreshControl(IE->list2Control);
        mutShowAmount();
        for (int i = 1; i < 5; i++)
            refreshLabel(i, "", "");
        refreshLabel(5, "", "");
        refreshLabel(6, "Lock /", "Unlock");
        refreshLabel(7, "Done", "");
    }
    else
    {
        display.setControlHide(IE->list2Control);
        display.refreshControl(IE->list2Control);
        mutShowAmount();
        refreshLabel(1, "Undo", "");
        refreshLabel(2, "Revert", "");
        refreshLabel(3, "Keep", "");
        refreshLabel(4, "Save As", "Preset");
        refreshLabel(5, "Locks", m.cumulative ? "Cumul." : "");
        refreshLabel(6, "Random", "");
        refreshLabel(7, "Back", "");
    }
    display.synchronizeRefresh();
}

void mutSaveAs();

void mutButtons(uint8_t button)
{
    MutState& m = mt();
    if (IE->keyboardManager.getState())
        return;
    if (!m.sessionValid || m.part != partIdx())
        mutBegin();
    if (m.locks)
    {
        if (button == interfaceButton0)
            mutMutate();
        else if (button == interfaceButton6)
        {
            if (m.row < kGroupCount)
                m.groups ^= 1u << m.row;
            else
                m.cumulative = !m.cumulative;
            mutShow();
        }
        else if (button == interfaceButton7)
        {
            m.locks = false;
            mutShow();
        }
        return;
    }
    switch (button)
    {
        case interfaceButton0: mutMutate(); break;
        case interfaceButton1: mutApply(session().undo(), "Undo"); break;
        case interfaceButton2: mutApply(session().revert(), "Back to the start"); break;
        case interfaceButton3:
            session().keep();
            mtPopups.show(0, "Kept: the new start");
            break;
        case interfaceButton4: mutSaveAs(); break;
        case interfaceButton5:
            m.locks = true;
            mutShow();
            break;
        case interfaceButton6: // the classic Random (Shift: keep the tables); it starts a new session
            IE->randomizeCurrentPatch(IE->buttons->isButtonPressed(interfaceButtonShift));
            mutBegin();
            mutShow();
            break;
        case interfaceButton7:
        {
            m.open = false;
            m.locks = false;
            void (*back)() = m.back;
            display.setControlHide(IE->list2Control);
            display.refreshControl(IE->list2Control);
            IE->showSynthPatchEditorScreen();
            if (back)
                back();
            break;
        }
        default: break;
    }
}

void mutEncoder(int16_t v)
{
    MutState& m = mt();
    if (IE->keyboardManager.getState())
        return;
    if (m.locks)
    {
        m.row = std::clamp(m.row + (interfaceGlobals.invertValForList ? -v : v), 0, kGroupCount);
        mutShow();
        return;
    }
    m.amount = std::clamp(m.amount + v, 0, 100); // the whole range, 0 % included (review of f6e931a)
    mutShowAmount();
    display.synchronizeRefresh();
}

// ------------------------------------------------------------------ Save As (into My Presets)

void mutSaveWrite()
{
    MutState& m = mt();
    const Status s = append(fs(), kMyPresets, "My Presets", m.saveEntry, now(), &m.saveRefs);
    char t[48];
    std::snprintf(t, sizeof t, s == Status::kOk ? "Saved to My Presets: %s" : "%s", s == Status::kOk ? m.saveName : statusText(s));
    showPopup(t);
}

void mutSaveDone()
{
    IE->keyboardManager.deactivateKeyboard();
    IE->setSynthPatchEditorScreenFunct();
    mutSetButtons();
    mutShow();
}

void mutSaveKeyboard(uint8_t button)
{
    if (!IE->keyboardManager.getState())
        return;
    switch (button)
    {
        case interfaceButton0: IE->keyboardManager.confirmKey(); break;
        case interfaceButton1: IE->keyboardManager.setRandomName(); break;
        case interfaceButton6: mutSaveDone(); break;
        case interfaceButton7:
        {
            MutState& m = mt();
            std::snprintf(m.saveName, sizeof m.saveName, "%s", IE->keyboardManager.getName());
            lib::makeEntry(fs(), partPatch(), m.saveName, m.saveEntry, m.saveRefs, m.saveFit);
            IE->keyboardManager.deactivateKeyboard();
            if (m.saveFit.exact())
            {
                mutSaveWrite();
                mutSaveDone();
            }
            else
            {
                IE->showSynthPatchEditorScreen();
                fitQuestion(m.saveFit, "Save anyway? (Edit > Save As keeps all)", m.line, sizeof m.line, m.line2,
                            sizeof m.line2);
                ask(m.line, m.line2, &mutSaveWrite, &mutSaveDone);
            }
            break;
        }
        default: break;
    }
}

void mutSaveAs()
{
    MutState& m = mt();
    char name[13];
    cr_patch_t p;
    lib::effectivePatch(partPatch(), p);
    std::snprintf(name, sizeof name, "%s", p.name);
    std::snprintf(m.saveName, sizeof m.saveName, "%s", name);
    IE->keyboardManager.fillName(name);
    IE->keyboardManager.activateKeyboard(11); // a CRAFTY name: 11 characters
    sequencer.stopManualNotes();
    IE->titleBar->setTitle("Preset Name");
    IE->ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    for (uint8_t b = interfaceButton0; b <= interfaceButton7; b++)
        IE->ip->setButtonObj(b, buttonPress, mutSaveKeyboard);
    IE->showSaveAsKeyboard();
}

void mutSetButtons()
{
    IE->ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    for (uint8_t b = interfaceButton0; b <= interfaceButton7; b++)
        IE->ip->setButtonObj(b, buttonPress, mutButtons);
    IE->ip->setPotObj(interfacePot0, mutEncoder);
}
} // namespace

void twCraftyLoadBegin()
{
    LibState& s = st();
    s.open = false;
    s.beforeValid = partIsCrafty();
    if (s.beforeValid)
    {
        lib::effectivePatch(partPatch(), s.before);
        lib::tableFiles(partPatch(), s.beforeTables);
    }
    // Twisted (review of f6e931a): Cancel gives back the workspace's copy of the patch (revertPatch), which the
    // autosave refreshes only every 10 s: write it now if the part has changed since, so Cancel restores it exactly
    if (s.beforeValid && IE->getSynth()->isPatchDirty(partIdx()))
        IE->getSynth()->savePatchToWorkspace(partIdx());
}

void twCraftyLoadExtras(void (*patches)())
{
    if (!partIsCrafty())
        return;
    st().patches = patches;
    display.setControlValue(IE->bgLabel, 223); // label 0 is a button now
    display.refreshControl(IE->bgLabel);
    refreshLabel(0, "Library", "CRAFTY");
    display.synchronizeRefresh();
    IE->ip->setButtonObj(interfaceButton0, buttonPress, libOpen);
}

bool twCraftyOpenMutate(void (*back)())
{
    if (!partIsCrafty())
        return false;
    MutState& m = mt();
    m.back = back;
    m.open = true;
    m.locks = false;
    m.row = 0;
    mutBegin();
    mutSetButtons();
    mutShow();
    return true;
}

#endif
