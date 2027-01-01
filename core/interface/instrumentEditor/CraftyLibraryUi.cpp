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
#include "engines/Favourites.h"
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
constexpr int kNameAt = 3;   // "=* "
constexpr int kNameLen = kNameAt + 13;
constexpr int kFavourites = 0; // the first bank of the list: the favourites of all the others, or what a search has found (TG-106)
constexpr int kMaxFound = kMaxEntries; // on one page of what was found: the list goes on past its ends
constexpr int kLibraryBanks = 23; // what this firmware's SD card package has in Crafty/Banks/Library
struct LibLists
{
    char bankPathBuf[8 * 1024];
    char* bankPath[kMaxBanks];
    char bankLabel[kMaxBanks][40];
    char* bankLabelPtr[kMaxBanks];
    char name[kMaxEntries][kNameLen]; // the name from kNameAt on, its marks in front of it
    char* namePtr[kMaxEntries];
    uint32_t favourite[kMaxEntries]; // the favourites found so far, in order: bank << 16 | index
    struct Name
    {
        char text[kNameLen - kNameAt];
    } favouriteName[kMaxEntries];
    uint32_t found[kMaxFound]; // the same for a search
    Name foundName[kMaxFound];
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
    twisted_browse::Rest rest; // the highlighted preset is read and played once the list rests (TG-156)
    int search;                // banks still to look through for the part's sound and the favourites, one a pass
    bool touched;              // the list has been moved: finding the part's sound does not move it any more
    bool asking;               // a question covers the lists
    int favourites;
    char wanted[13];   // TG-106: a part of the name
    bool typing;       // the keyboard is on the screen
    bool results;      // the first bank shows what was found
    int found, toLook; // presets on this page; banks still to look through
    int page, total;   // which page; all that were found, known once every bank was looked through
    int skip;          // found presets still to pass over: those of the pages before
    bool counted, fromEnd; // total is known; the page is entered at its end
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
void libLabelFirst();
void libType();

// the highlighted preset: its bank file and place there
bool libAt(int& bank, int& index)
{
    const LibState& s = st();
    if (!s.bankOk || s.count == 0)
        return false;
    const uint32_t* const from = s.results ? L().found : L().favourite;
    bank = s.bank == kFavourites ? static_cast<int>(from[s.entry] >> 16) : s.bank;
    index = s.bank == kFavourites ? static_cast<int>(from[s.entry] & 0xFFFFu) : s.entry;
    return true;
}
Status libRead(Entry& e, TableRefs& refs)
{
    int bank, index;
    return libAt(bank, index) ? readEntry(fs(), L().bankPath[bank], index, e, &refs) : Status::kMissing;
}
void idText(uint32_t id, char* out)
{
    std::snprintf(out, 9, "%08X", static_cast<unsigned>(id));
}
// the marks in front of the names: = the part's sound, * a favourite
void libMarks()
{
    const LibState& s = st();
    LibLists& l = L();
    for (int i = 0, f = 0; i < s.count; i++)
    {
        const uint32_t at = s.bank == kFavourites ? (s.results ? l.found[i] : l.favourite[i]) : static_cast<uint32_t>(s.bank) << 16 | static_cast<uint32_t>(i);
        while (f < s.favourites && l.favourite[f] < at)
            f++;
        const bool same = s.matchBank >= 0 && at == (static_cast<uint32_t>(s.matchBank) << 16 | static_cast<uint32_t>(s.matchEntry));
        const bool favourite = (s.bank != kFavourites || s.results) && f < s.favourites && l.favourite[f] == at;
        const char* mark = same && favourite ? "=* " : same ? "= " : favourite ? "* " : "";
        const int n = static_cast<int>(std::strlen(mark));
        std::memcpy(l.name[i] + kNameAt - n, mark, static_cast<size_t>(n));
        l.namePtr[i] = l.name[i] + kNameAt - n;
    }
}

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
    s.count = 0;
    if (s.bank == kFavourites)
    {
        s.bankOk = true;
        s.count = s.results ? s.found : s.favourites;
        for (int i = 0; i < s.count; i++)
            std::memcpy(l.name[i] + kNameAt, (s.results ? l.foundName[i] : l.favouriteName[i]).text, kNameLen - kNameAt);
    }
    else
    {
        Header h{};
        s.bankOk = s.bank < s.banks && check(fs(), l.bankPath[s.bank], &h) == Status::kOk;
        char names[32][13];
        for (int first = 0; s.bankOk && first < h.count; first += 32)
        {
            const int got = readNames(fs(), l.bankPath[s.bank], first, 32, names);
            for (int i = 0; i < got; i++)
                std::snprintf(l.name[first + i] + kNameAt, kNameLen - kNameAt, "%s", names[i]);
            s.count = first + got;
            if (got < 32)
                break;
        }
    }
    libMarks();
    if (s.count == 0)
    {
        std::snprintf(l.name[0], kNameLen, s.bank != kFavourites ? "(damaged)" : (s.results ? s.toLook : s.search) ? "(looking)" : s.results ? "(none)" : "(none: Insert)");
        l.namePtr[0] = l.name[0];
    }
    s.entry = std::clamp(s.entry, 0, std::max(0, s.count - 1));
}

// the highlighted preset plays (as the part's preset and knobs). Returns how it fits.
lib::Fit libPreview()
{
    LibState& s = st();
    lib::Fit f;
    s.rest.now(); // nothing waits any more
    if (!s.bankOk || s.count == 0)
        return f;
    Entry e;
    TableRefs refs;
    if (libRead(e, refs) != Status::kOk)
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

void libPage(int page, bool fromEnd);
void libMoveEntry(int d)
{
    LibState& s = st();
    if (s.count == 0)
        return;
    const int e = std::clamp(s.entry + d, 0, s.count - 1);
    if (e == s.entry)
    {
        if (s.bank == kFavourites && s.results && s.counted && d > 0 && (s.page + 1) * kMaxFound < s.total)
            libPage(s.page + 1, false);
        else if (s.bank == kFavourites && s.results && s.counted && d < 0 && s.page > 0)
            libPage(s.page - 1, true);
        return;
    }
    s.entry = e;
    s.touched = true;
    libShowLists();
    s.rest.moved(IE->twNowMs());
}

void libMoveBank(int d)
{
    LibState& s = st();
    if (s.banks == 0)
        return;
    s.bank = (s.bank + d + s.banks) % s.banks;
    s.entry = 0;
    s.touched = true;
    libLoadBankNames();
    libShowLists();
    s.rest.moved(IE->twNowMs());
}

// Insert: the highlighted preset is a favourite, or no longer (TG-156)
void libFavourite()
{
    LibState& s = st();
    LibLists& l = L();
    int bank, index;
    Entry e;
    TableRefs refs;
    if (!libAt(bank, index) || libRead(e, refs) != Status::kOk)
        return;
    char id[9];
    idText(e.id, id);
    const bool on = !twisted_favourites::has("preset", id);
    const auto done = twisted_favourites::set(fs(), "preset", id, on);
    if (done != twisted_favourites::Set::kOk)
    {
        mtPopups.show(0, done == twisted_favourites::Set::kFull ? "Favourites are full" : "Card error: not saved");
        return;
    }
    const uint32_t at = static_cast<uint32_t>(bank) << 16 | static_cast<uint32_t>(index);
    int f = 0;
    while (f < s.favourites && l.favourite[f] < at)
        f++;
    const bool there = f < s.favourites && l.favourite[f] == at;
    const size_t after = static_cast<size_t>(s.favourites - f);
    if (on && !there && s.favourites < kMaxEntries)
    {
        std::memmove(&l.favourite[f + 1], &l.favourite[f], after * sizeof l.favourite[0]);
        std::memmove(&l.favouriteName[f + 1], &l.favouriteName[f], after * sizeof l.favouriteName[0]);
        l.favourite[f] = at;
        std::snprintf(l.favouriteName[f].text, sizeof l.favouriteName[0], "%.12s", e.patch.name);
        s.favourites++;
    }
    else if (!on && there)
    {
        std::memmove(&l.favourite[f], &l.favourite[f + 1], (after - 1) * sizeof l.favourite[0]);
        std::memmove(&l.favouriteName[f], &l.favouriteName[f + 1], (after - 1) * sizeof l.favouriteName[0]);
        s.favourites--;
    }
    if (s.bank == kFavourites && !s.results)
        libLoadBankNames();
    else
        libMarks();
    libShowLists();
    mtPopups.show(0, on ? "Favourite" : "No longer a favourite");
}

void libExport()
{
    LibState& s = st();
    if (!s.bankOk || s.count == 0)
        return;
    Entry e;
    TableRefs refs;
    if (libRead(e, refs) != Status::kOk)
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
    if (libRead(e, refs) != Status::kOk)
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
    libAt(s.lastBank, s.lastEntry); // a favourite: where it is
    IE->ip->clearButton(interfaceButtonInsert);
    s.rest.now();
    s.open = s.asking = false;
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
    if (libRead(e, refs) != Status::kOk)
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
    s.asking = true;
    ask(s.line, s.line2, &libLoadNow,
        []()
        {
            st().asking = false;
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
    display.setControlHide(IE->waveControl);
    display.refreshControl(IE->modelListControl);
    IE->titleBar->setTitle("CRAFTY Library");
    display.setControlValue(IE->bgLabel, 223); // the backgrounds of labels 0-4, 6 and 7
    display.setControlShow(IE->bgLabel);
    display.refreshControl(IE->bgLabel);
    refreshLabel(0, "Patches", "");
    refreshLabel(1, "Search", "");
    refreshLabel(2, "Bank", "+");
    refreshLabel(3, "Export", "Preset");
    refreshLabel(6, "Cancel", "");
    refreshLabel(7, "Load", "", st().bankOk && st().count > 0);
    libShowLists();
    display.synchronizeRefresh();
}

// ------------------------------------------------------------------ search (TG-106)
void libLabelFirst()
{
    const LibState& s = st();
    if (s.results && s.counted && s.total > kMaxFound)
        std::snprintf(L().bankLabel[kFavourites], sizeof L().bankLabel[0], "Found %d/%d: %s", s.page + 1, (s.total + kMaxFound - 1) / kMaxFound, s.wanted);
    else if (s.results)
        std::snprintf(L().bankLabel[kFavourites], sizeof L().bankLabel[0], "Found: %s", s.wanted);
    else
        std::snprintf(L().bankLabel[kFavourites], sizeof L().bankLabel[0], "* Favourites");
}

void libStart(int page, bool fromEnd)
{
    LibState& s = st();
    s.page = page;
    s.skip = page * kMaxFound;
    s.fromEnd = fromEnd;
    s.found = 0;
    s.entry = 0;
    s.toLook = s.banks - 1;
}

// Another page of what was found: looked for again, so that it needs no memory
void libPage(int page, bool fromEnd)
{
    LibState& s = st();
    libStart(page, fromEnd);
    s.rest.now();
    libLabelFirst();
    libLoadBankNames();
    refreshLabel(7, "Load", "", false);
    libShowLists();
    const int first = page * kMaxFound + 1;
    std::snprintf(s.line, sizeof s.line, "%d to %d of %d", first, std::min(first + kMaxFound - 1, s.total), s.total);
    mtPopups.show(0, s.line);
}

void libTyped(bool search)
{
    LibState& s = st();
    if (search)
    {
        const char* name = IE->keyboardManager.getName();
        while (*name == ' ')
            name++;
        std::snprintf(s.wanted, sizeof s.wanted, "%s", name);
        for (size_t n = std::strlen(s.wanted); n > 0 && s.wanted[n - 1] == ' '; n--)
            s.wanted[n - 1] = 0;
        s.results = s.wanted[0] != 0; // nothing typed: the favourites again
        s.total = 0;
        s.counted = false;
        libStart(0, false);
        s.toLook = s.results ? s.banks - 1 : 0;
        s.bank = kFavourites;
        s.entry = 0;
        s.touched = true;
        s.rest.now();
        libLabelFirst();
        libLoadBankNames();
    }
    IE->keyboardManager.deactivateKeyboard();
    IE->ip->setPadsGlobal([](uint8_t pad, uint8_t state, int16_t) { IE->playSynthNoteByPad(pad, state); }); // they play again
    IE->ip->clearButton(interfaceButtonDelete);
    s.typing = false;
    libShowScreen();
    libSetButtons();
}

void libTypeButtons(uint8_t button)
{
    switch (button)
    {
        case interfaceButton0: IE->keyboardManager.confirmKey(); break;
        case interfaceButton1: IE->keyboardManager.fillName(""); break;
        case interfaceButton6: libTyped(false); break;
        case interfaceButton7: libTyped(true); break;
        default: break;
    }
}

void libTypeKeys(uint8_t button, uint8_t state)
{
    if (state != buttonPress)
        return;
    switch (button)
    {
        case interfaceButtonUp: IE->keyboardManager.makeMove('w'); break;
        case interfaceButtonDown: IE->keyboardManager.makeMove('s'); break;
        case interfaceButtonLeft: IE->keyboardManager.makeMove('a'); break;
        case interfaceButtonRight: IE->keyboardManager.makeMove('d'); break;
        default: break;
    }
}

void libType()
{
    LibState& s = st();
    const int part = partIdx();
    IE->getSynth()->triggerTestNote(part, cInstrumentEditor::kSynthPreviewNote1, false);
    IE->getSynth()->triggerTestNote(part, cInstrumentEditor::kSynthPreviewNote2, false);
    s.typing = true;
    display.setControlHide(IE->list1Control);
    display.setControlHide(IE->list2Control);
    display.refreshControl(IE->list1Control);
    display.refreshControl(IE->list2Control);
    IE->titleBar->setTitle("Search Presets");
    for (uint8_t i = 0; i < 8; i++)
        refreshLabel(i, "", "");
    refreshLabel(0, "Enter", "");
    refreshLabel(1, "Clear", "");
    refreshLabel(6, "Cancel", "");
    refreshLabel(7, "Search", "");
    display.setControlValue(IE->bgLabel, 255);
    display.refreshControl(IE->bgLabel);
    IE->keyboardManager.fillName(s.wanted);
    IE->keyboardManager.activateKeyboard(11);
    IE->ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    for (uint8_t b : { interfaceButton0, interfaceButton1, interfaceButton6, interfaceButton7 })
        IE->ip->setButtonObj(b, buttonPress, libTypeButtons);
    for (uint8_t b : { interfaceButtonUp, interfaceButtonDown, interfaceButtonLeft, interfaceButtonRight })
        IE->ip->setButtonObj(b, libTypeKeys);
    // TWP-091: the pads are the letters here. They went on playing the synth
    IE->ip->setPadsGlobal([](uint8_t pad, uint8_t state, int16_t) { IE->keyboardManager.onPadChange(pad, state); });
    IE->ip->setButtonObj(interfaceButtonDelete, buttonPress, []() { IE->keyboardManager.makeBackspace(); });
    IE->ip->setPotObj(interfacePot0, [](int16_t v) { IE->keyboardManager.makeMove(v < 0 ? 'a' : 'd'); });
    IE->ip->setButtonObj(interfaceButtonInsert, buttonPress, []() { IE->keyboardManager.confirmKey(); });
    IE->ip->setButtonObj(interfaceButtonMiniMiddle, buttonPress, []() { IE->keyboardManager.confirmKey(); });
    display.synchronizeRefresh();
}

bool libHas(const char* name, const char* part) // small and large letters are the same
{
    const auto low = [](char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; };
    for (; *name; name++)
    {
        int k = 0;
        while (part[k] && low(name[k]) == low(part[k]))
            k++;
        if (!part[k])
            return true;
    }
    return false;
}

// One bank a pass, in their order
void libLook()
{
    LibState& s = st();
    LibLists& l = L();
    const int b = s.banks - s.toLook, before = s.found;
    s.toLook--;
    char names[32][13];
    for (int first = 0, got = 32; got == 32; first += 32)
    {
        got = readNames(fs(), l.bankPath[b], first, 32, names);
        for (int i = 0; i < got; i++)
            if (libHas(names[i], s.wanted))
            {
                s.total += !s.counted;
                if (s.skip > 0)
                {
                    s.skip--;
                    continue;
                }
                if (s.found == kMaxFound)
                    continue;
                l.found[s.found] = static_cast<uint32_t>(b) << 16 | static_cast<uint32_t>(first + i);
                std::snprintf(l.foundName[s.found++].text, sizeof l.foundName[0], "%s", names[i]);
            }
    }
    if (s.counted && s.found == kMaxFound)
        s.toLook = 0; // the page is full
    const bool last = s.toLook == 0;
    if (last && !s.counted)
    {
        s.counted = true;
        libLabelFirst();
        if (s.total > kMaxFound)
        {
            std::snprintf(s.line, sizeof s.line, "%d found, 1 to %d here", s.total, kMaxFound);
            mtPopups.show(0, s.line, "Turn on past the end for more");
        }
    }
    if (s.bank != kFavourites)
    {
        if (last)
            libShowLists(); // its name
        return;
    }
    if ((s.found == before && !last) || (s.fromEnd && !last))
        return;
    const bool enter = s.fromEnd ? last : before == 0;
    if (s.fromEnd)
        s.entry = s.found - 1;
    libLoadBankNames();
    if (s.count > 0)
        refreshLabel(7, "Load", "");
    libShowLists();
    display.synchronizeRefresh();
    if (enter && s.found > 0)
        s.rest.moved(IE->twNowMs()); // the first one plays
}

void libButtons(uint8_t button)
{
    switch (button)
    {
        case interfaceButton0:
        {
            void (*back)() = st().patches;
            st().open = false;
            IE->ip->clearButton(interfaceButtonInsert);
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
        case interfaceButton1: libType(); break;
        case interfaceButton2: libMoveBank(IE->buttons->isButtonPressed(interfaceButtonShift) ? -1 : 1); break;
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
    IE->ip->clearButton(interfaceButtonInsert);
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
    {
        if (st().rest.now())
            libPreview(); // what is highlighted, even if the list has only just stopped
        IE->getSynth()->triggerTestNote(partIdx(), note, true);
    }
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
    IE->ip->setPotObj(interfacePot0,
                          [](int16_t v)
                          {
                              const int steps = twBrowseSteps(v); // one click, one preset; SHIFT: ten (TG-156)
                              libMoveEntry(interfaceGlobals.invertValForList ? -steps : steps);
                          });
    IE->ip->setButtonObj(interfaceButtonInsert, buttonPress, libFavourite);
    IE->ip->setButtonObj(interfaceButtonMiniMiddle, buttonPress, libConfirm);
}

void libOpen()
{
    LibState& s = st();
    makeFolders(fs());
    recover(fs(), kMyPresets);
    importBanks();
    LibLists& l = L();
    l.bankPathBuf[0] = 0; // the favourites have no file of their own
    l.bankPath[kFavourites] = l.bankPathBuf;
    s.typing = s.results = false;
    s.found = s.toLook = s.page = s.total = 0;
    s.counted = false;
    libLabelFirst();
    l.bankLabelPtr[kFavourites] = l.bankLabel[kFavourites];
    s.libraryBanks = 1 + listBankFolder(kLibraryDir, 1, false);
    s.banks = s.libraryBanks + listBankFolder(kUserDir, s.libraryBanks, true);
    twisted_favourites::load(fs());
    IE->twPatchRest.now(); // the stock list's (this screen uses its control)
    s.rest.now();
    s.matchBank = s.matchEntry = -1;
    s.favourites = 0;
    s.search = s.banks - 1; // which entry is the part's sound, and where the favourites are: libSearch, from here on
    s.touched = s.asking = false;
    s.bank = s.lastBank > 0 && s.lastBank < s.banks ? s.lastBank : std::min(1, s.banks - 1);
    s.entry = s.lastEntry;
    s.open = true;
    libLoadBankNames();
    libShowScreen();
    libSetButtons();
    if (s.banks == 1)
        mtPopups.show(0, "No banks in Crafty/Banks");
    else if (s.libraryBanks - 1 < kLibraryBanks) // CE-032: the card is older than the firmware
        mtPopups.show(0, "Part of the CRAFTY library is missing", "Copy the Crafty folder of this version");
}

// One bank a pass of the main loop: is one of its entries the sound the part had (a library preset recalled with a project
// shows "= "), and which are favourites? With thousands of presets this no longer holds up the screen (TG-153).
void libSearch()
{
    LibState& s = st();
    LibLists& l = L();
    // from the bank on the screen onwards, so that what is seen is marked first; the favourites are kept in bank order
    static int start;
    if (s.search == s.banks - 1)
        start = std::max(1, s.bank);
    const int b = 1 + (start - 1 + (s.banks - 1 - s.search)) % (s.banks - 1);
    s.search--;
    struct Look
    {
        LibState* s;
        LibLists* l;
        int bank, index, favourites;
    };
    static Look look;
    look = { &s, &l, b, 0, s.favourites };
    findEntry(
      fs(), l.bankPath[b],
      [](const Entry& e, const TableRefs& refs, const void*)
      {
          LibState& w = *look.s;
          const int i = look.index++;
          if (w.beforeValid && w.matchBank < 0 && lib::sameSound(e.patch, w.before) &&
              lib::tableNames(refs.t[0], w.beforeTables[0]) && lib::tableNames(refs.t[1], w.beforeTables[1]))
          {
              w.matchBank = look.bank;
              w.matchEntry = i;
          }
          char id[9];
          idText(e.id, id);
          if (w.favourites < kMaxEntries && twisted_favourites::has("preset", id))
          {
              look.l->favourite[w.favourites] = static_cast<uint32_t>(look.bank) << 16 | static_cast<uint32_t>(i);
              std::snprintf(look.l->favouriteName[w.favourites].text, sizeof look.l->favouriteName[0], "%.12s", e.patch.name);
              w.favourites++;
          }
          return false; // on to the next
      },
      nullptr);
    const int found = s.favourites - look.favourites;
    int at = look.favourites; // these belong before the banks after b
    while (at > 0 && static_cast<int>(l.favourite[at - 1] >> 16) > b)
        at--;
    if (found > 0 && at < look.favourites)
    {
        std::rotate(l.favourite + at, l.favourite + look.favourites, l.favourite + s.favourites);
        std::rotate(l.favouriteName + at, l.favouriteName + look.favourites, l.favouriteName + s.favourites);
    }
    if (s.matchBank == b && !s.touched)
    {
        s.bank = s.matchBank;
        s.entry = s.matchEntry;
        libLoadBankNames();
        libShowLists();
        display.synchronizeRefresh();
        mtPopups.show(0, "= the part's sound");
    }
    else if ((s.bank == kFavourites && (found > 0 || s.search == 0)) || s.bank == b)
    {
        libLoadBankNames();
        libShowLists();
        display.synchronizeRefresh();
    }
}

void libUpdate(uint32_t ms)
{
    LibState& s = st();
    if (!s.open || s.asking || s.typing || fs()->isAsyncReadBusy())
        return;
    if (s.rest.due(ms))
    {
        libPreview();
        retriggerPreview();
    }
    else if (s.toLook > 0)
        libLook();
    else if (s.search > 0 && !s.rest.waiting)
        libSearch();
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
        display.setControlHide(IE->waveControl);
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
    IE->ip->clearButton(interfaceButtonShift); // it is for the patch editor's buttons
}
} // namespace

void twCraftyLibraryUpdate(uint32_t ms)
{
    libUpdate(ms);
}

void twCraftyLibraryLeft()
{
    st().open = st().asking = false;
    st().rest.now();
}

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
