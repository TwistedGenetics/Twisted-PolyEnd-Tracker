#!/usr/bin/env python3
"""Twisted (TWP-070 to 074): the CRAFTY and patch editor texts, tested on the firmware's own functions.

The functions are cut out of the sources and built on the host against small stand-ins for the display and the patch.
The stand-in display keeps pointers and draws later, as the real one does, after the stack has been overwritten.
  tools/perf/test_ui_text.py [git ref]     no ref: the working tree. A ref tests that version (f92b542 must fail).
"""
import os, re, subprocess, sys, tempfile

ROOT = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
REF = sys.argv[1] if len(sys.argv) > 1 else None
BASE = "f92b542"  # the labels that existed before must not change
UI = "core/interface/instrumentEditor/CraftyLibraryUi.cpp"
ED = "core/interface/instrumentEditor/SynthPatchEditor.cpp"
fails = 0


def check(ok, what):
    global fails
    print(("ok    " if ok else "FAIL  ") + what)
    fails += not ok


def source(path, ref):
    if ref:
        data = subprocess.check_output(["git", "-C", ROOT, "show", f"{ref}:{path}"])
    else:
        data = open(os.path.join(ROOT, path), "rb").read()
    return data.decode("utf-8", "replace").replace("\r\n", "\n")


def functions(text):
    """name -> [source] of the functions defined at the left margin"""
    out = {}
    for m in re.finditer(r"(?ms)^[A-Za-z_][^\n;={}()]*?([\w:]+)\([^;{}]*\)\s*\{.*?^\}", text):
        out.setdefault(m.group(1), []).append(m.group(0))
    return out


def local_text(funcs):
    """(function, call) where a local char array reaches a label or a popup, which keep the pointer"""
    bad = []
    for name, bodies in funcs.items():
        for body in bodies:
            local = set(re.findall(r"(?<!static )\bchar (\w+)\[", body))
            local |= set(re.findall(r"\bchar \w+\[[^;]*?\], (\w+)\[", body))
            for c in re.finditer(r"(mtPopups\.show\w*|setControlText2?|refreshLabel|setTitle|\bask)\((.*?)\);", body, re.S):
                args = re.sub(r'"(\\.|[^"\\])*"', "", c.group(2))
                args = re.sub(r"statusText\(.*?\)", "", args)
                if any(re.search(rf"\b{v}\b", args) for v in local):
                    bad.append((name, c.group(0)))
    return bad


FLAGS = ("-w -O1 -ffp-contract=off -I./interface -DFMT_HEADER_ONLY -DFEATURE_SYNTH -DTWISTED_HOST_TEST -DPLATFORM_IMX -I./include -I./config "
         "-I./source -I./synth -I./synth/engines -I./synth/crafty -I./libs -I./libs/crafty -I../util/include -I../util/3rdparty "
         "-I../synth/include").split()


def gcc(cmd):
    r = subprocess.run(cmd, cwd=os.path.join(ROOT, "core"), capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[:3000])
    return r.returncode == 0


def compile_one(tmp, path):
    out = os.path.join(tmp, os.path.basename(path) + ".o")
    gcc((["gcc"] if path.endswith(".c") else ["g++", "-std=gnu++20"]) + FLAGS + ["-c", path, "-o", out])
    return out


def build_run(tmp, name, code, extra=()):
    src, exe = os.path.join(tmp, name + ".cpp"), os.path.join(tmp, name)
    open(src, "w").write(code)
    if not gcc(["g++", "-std=gnu++20", *FLAGS, src, *extra, "-o", exe]):
        return None
    return subprocess.run([exe], capture_output=True, text=True, errors="replace")


TEXT_HARNESS = r'''
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#define __NOINIT(x)
struct Control { const char* text = ""; const char* text2 = ""; int value = 0; };
struct Theme { int* activeButtonLabelsColors; int* inactiveButtonLabelsColors; };
struct Display
{
    Theme t{};
    Theme& getTheme() { return t; }
    void setControlText(Control* c, const char* s) { c->text = s; }
    void setControlText2(Control* c, const char* s) { c->text2 = s; }
    void setControlValue(Control* c, int v) { c->value = v; }
    template <class... A> void setControlColors(A...) {}
    template <class... A> void setControlShow(A...) {}
    template <class... A> void refreshControl(A...) {}
    void synchronizeRefresh() {}
} display;
struct Keyboard { bool getState() { return false; } };
struct Editor { Control* label[8]; Keyboard keyboardManager; } editor, *IE = &editor;
struct { int invertValForList = 0; } interfaceGlobals;
struct Popups // as InterfacePopups: one popup, the pointers are kept
{
    const char* line[4]{}; int n = 0;
    void show(int, const char* a) { line[0] = a; n = 1; }
    void show(int, const char* a, const char* b) { line[0] = a; line[1] = b; n = 2; }
} mtPopups;
constexpr int kGroupCount = 10;
struct MutState { bool locks = false; int amount = 0, row = 0; char amountText[8]; char saveName[13]; int saveEntry = 0, saveRefs = 0; } state;
MutState& mt() { return state; }
void mutShow() {}
enum class Status { kOk, kIoError };
Status result = Status::kOk;
const char* statusText(Status) { return "SD card error"; }
template <class... A> Status append(A...) { return result; }
int fs() { return 0; }
int now() { return 0; }
const char* kMyPresets = "";
@@FUNCS@@
__attribute__((noinline)) void clobber() { volatile char b[16384]; for (auto& c : b) c = '2'; b[9000] = 0; }
int bad = 0;
void expect(const char* got, const std::string& want, const char* what)
{
    std::string g(got, strnlen(got, 60));
    if (g != want) { if (bad++ < 4) printf("%s: \"%s\", expected \"%s\"\n", what, g.c_str(), want.c_str()); }
}
int main()
{
    Control c[8]; for (int i = 0; i < 8; i++) IE->label[i] = &c[i];
    state.amount = 0; // up from 0 to 100, and the ends held
    for (int i = 0; i <= 101; i++)
    {
        mutEncoder(i == 0 ? -1 : 1);
        clobber();
        expect(c[0].text, "Mutate", "label");
        expect(c[0].text2, std::to_string(std::min(i, 100)) + "%", "encoder");
        if (c[0].value != 1) bad++; // the second line is drawn, 0 % included
    }
    for (int v : { 0, 1, 2, 10, 25, 50, 75, 99, 100 })
    {
        state.amount = v;
        mutEncoder(0);
        clobber();
        expect(c[0].text2, std::to_string(v) + "%", "set value");
        clobber(); // drawn again without a new text: playback, other controls
        expect(c[0].text2, std::to_string(v) + "%", "redraw");
    }
    printf("amount_bad=%d\n", bad); bad = 0;
    snprintf(state.saveName, sizeof state.saveName, "ABCDEFGHIJKL");
    mutSaveWrite(); clobber();
    expect(mtPopups.line[0], "Saved to My Presets: ABCDEFGHIJKL", "Save As");
    mtPopups.show(0, "Mutate needs a free CRAFTY slot"); clobber(); // a fixed text queued after it
    expect(mtPopups.line[0], "Mutate needs a free CRAFTY slot", "fixed after dynamic");
    result = Status::kIoError; mutSaveWrite(); clobber();
    expect(mtPopups.line[0], "SD card error", "Save As error");
    result = Status::kOk; snprintf(state.saveName, sizeof state.saveName, "Two"); mutSaveWrite(); mutEncoder(1); clobber();
    expect(mtPopups.line[0], "Saved to My Presets: Two", "newest of two, then a label");
#ifdef HAS_SHOW_POPUP
    { char a[48] = "Imported 3 banks", b[48] = "1 refused: Bank is full"; showPopup(a, b); } clobber();
    expect(mtPopups.line[0], "Imported 3 banks", "import 1"); expect(mtPopups.line[1], "1 refused: Bank is full", "import 2");
    { char t[48] = "123 values and the arp pattern can't be kept"; showPopup(t); } clobber();
    if (mtPopups.n != 1) bad++;
    expect(mtPopups.line[0], "123 values and the arp pattern can't be kept", "one line after two");
#endif
    printf("popup_bad=%d\n", bad);
}
'''

EDITOR_HARNESS = r'''
#include ENGINE_HEADER
#include "PolySynth/Patch.h"
#include "PolySynth/sdk/InstrumentVoice.h"
#include <PolyUtil/string.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <vector>
using std::clamp;
#define DISABLE_AUDIO_INTERRUPTS()
#define ENABLE_AUDIO_INTERRUPTS()
#define __NOINIT(x)
#define SYNTH_INSTRUMENTS_START_IDX 48
enum { kCrumbEditorList, kCrumbEditorListDone, interfaceButtonShift };
enum { kBitmapEnv = 1, @@BITMAPS@@ };
enum { controlStyleValueLeftRight_100_100 = 1, controlStyleValue_0_100 = 2 };
void twCrashCrumb(int) {}
static int twistedCraftyTableStep(int c, int, bool) { return c; }
#ifdef NEW_ROWS
#include "BrowseStep.h"
#include "engines/CraftyTables.h"
#include "engines/CraftyUser.h"
#include "engines/Favourites.h"
#include "PresetStep.h"
#include "ModRoutes.h"
#include "../../tools/crafty_library/mock_fs.h"
unsigned testMs = 1000;
TableState rowState = TableState::kLoaded;
#define twistedCraftyTableState(id, table) ((id) <= 0 ? TableState::kOff : twisted_tables::isPresent(id) ? rowState : TableState::kMissing)
MockFs* card = nullptr;
struct Tracker { static Tracker* getInstance() { static Tracker t; return &t; } Tracker* getPlatform() { return this; } FileSystem* getFileSystem() { return card; } };
const char* popup = "";
struct { void show(int, const char* t, const char* = "") { popup = t; } } mtPopups;
#endif
struct FakePatch : polysynth::Patch // the engines' texts read the patch they belong to
{
    using S = ParamChangeSource; using O = optional_paramvalue_t;
    Metadata m; std::map<int, float> v;
    const Metadata& getMetadata() const override { return m; }
    O getParamValue(int id) const override { auto i = v.find(id); if (i == v.end()) return {}; return i->second; }
    O getParamFinalValue(int id) const override { return getParamValue(id); }
    void setParamValue(int id, O x, S) override { if (x) v[id] = *x; else v.erase(id); }
    tiny_optional<float> getParamValueEditMapped(int) const override { return {}; }
    void setParamValueEditMapped(int, tiny_optional<float>, S) override {}
    void subscribeParamUpdates(std::weak_ptr<ParamChangeListener>) override {}
    void unsubscribeParamUpdates(const ParamChangeListener&) override {}
    void startBatchUpdate() override {}
    void finishBatchUpdate() override {}
    O getMacroValue(int) const override { return {}; }
    void setMacroValue(int, O, tiny_optional<int>) override {}
    void setMacroModifier(int, int, tiny_optional<int>) override {}
    void setMacroModifierAmount(int, int, float) override {}
    tiny_optional<float> getMacroModifierAmount(int, int) override { return {}; }
    void clearMacroModifiers() override {}
    void changeMacroModifierAmount(int, int, paramvalue_t) override {}
    void setMacroBipolar(int, bool) override {}
    void setMacroDisplayName(int, std::string) override {}
    const polysynth::Sample* getSample(int) const override { return nullptr; }
    polysynth::LoadStatus loadSample(int, const std::string&) override { return {}; }
    const Sequencer& getSequencer() const override { abort(); }
    void setSequence(const Sequencer::Sequence&, int) override {}
    void setSequencerConfig(const Sequencer::Config&) override {}
};
struct Synth
{
    static constexpr const char* kInitPatchName = "Init";
    FakePatch p; std::vector<std::string> saved;
    FakePatch& getPatch(int) { return p; }
    std::vector<std::string_view> getPatchList(int) { return { saved.begin(), saved.end() }; }
    std::string getPatchName(int) { return ""; }
    void setPatchDirty(int) {}
    template <class... A> void initSynthPartMacroValue(A...) {}
    std::string getParamFullName(int, int) { return ""; }
};
struct { template <class... A> void refreshSynthInstrumentParams(A...) {} } engine;
struct { struct { int lastUsedInstrument = 48; int synthPart[4]; } values; } mtProject;
struct { void setProjectStructChanged() {} } newFileManager;
struct { template <class T> bool isButtonPressed(T) { return false; } } buttonsObj, *buttons = &buttonsObj;
struct Display { template <class... A> void any(A...) {}
#define D(n) template <class... A> void n(A...) {}
 D(setControlText) D(refreshControl) D(setControlValue) D(setControlData) D(setControlHide) D(setControlShow) D(synchronizeRefresh)
 D(setAddControlStyle) D(setRemoveControlStyle) } display;
struct strNewListData { enum class Style : uint8_t { kNoStyle, kHeadline, kGrey }; };
struct List { strNewListData::Style* styles; int start, length, linesCount, rowHeight; bool scrollText; char **params, **values; const void* imageIds; };
constexpr int kTwListMax = 1024;
static char twListText[kTwListMax * 24];
static char* twListNames[kTwListMax];
struct cInstrumentEditor
{
    static constexpr int kGridRowsCount = 4, kGridColumnsCount = 4, kMaxSynthSectionStringsCount = 16, kMaxSynthParamStringsCount = 30,
                         kMaxSynthListStringLen = 24, kMaxSynthGridStringLen = 8, kMaxMacroParamMods = 5;
    enum ParamValueMode { kNone, kValue, kList };
    Synth* s; Synth* getSynth() { return s; }
    int8_t sectionImgList[16]; int8_t sectionListPos = 0; uint8_t sectionListLen = 0;
    char *sectionNamesGridBuff = nullptr, *sectionNamesBufor = nullptr, **sectionNamesList = nullptr; int* sectionIds = nullptr;
    uint8_t firstMacroIdx = 0; int paramListPos = 0; char *paramListTextBuff = nullptr, **paramListNames = nullptr, **paramListValues = nullptr;
    int* sectionParamsIds = nullptr; ParamValueMode paramValueMode = kNone; int paramValueListPos = 0;
    char *paramValueListTextBuff = nullptr, **paramValueListNames = nullptr;
    std::vector<std::string> twSavedNames; int twSavedBase = -1, twSavedSelected = -1; int loaded = -1;
    List paramsListData{}, modelListData{}; void *imgGridControl{}, *paramsListControl{}, *modelListControl{}, *label[8]{}, *barControl[8]{}, *blankSpaceCover[2]{};
    bool isMacroSelected() { return sectionListPos >= firstMacroIdx; }
#ifdef NEW_ROWS
    bool twTableIsLost(int id, int t) { (void)t; const TableState st = twistedCraftyTableState(id, t); return st == TableState::kMissing || st == TableState::kNotWav || st == TableState::kBadFormat || st == TableState::kReadError || st == TableState::kSilent; }
    enum class TableRow : uint8_t { kNone, kFolder, kFile, kStatus };
    static constexpr int kTableFolderRow = -10, kTableStatusRow = -20;
    TableRow twTableRow(int, int&, int&); bool twTableTurn(int); bool twTableFavourite(); bool twTableTexts();
    int twSteps = 0; bool twFavView[2] = {}; twisted_browse::Rest twSavedRest; uint32_t twNowMs() const { return testMs; }
    bool twMatrix = false; int twMatrixRows(); void twToggleMatrix(); void twShiftLabels(bool) {}
    void twFlushSaved() {} std::string twPresetKey(int); bool twPresetFavourite(); void twPresetFilter(); bool twPassesFilter(uint8_t, const char*, bool); int twStepFiltered(uint8_t, int, int);
    bool twAnyPasses(uint8_t f) { return twStepFiltered(f, -1, 1) >= 0; } uint8_t twFilter = 0;
#endif
    void twLoadSavedFromList(int i) { loaded = i; }
    void twShowWave(int) {} bool twWaveChanged() { return false; } void twWarnLost() {}
    strNewListData::Style twRowStyles[kMaxSynthParamStringsCount] = {};
    bool twIsPresetParam(int); void changeSynthPatchParamValue(int16_t); void changeSynthPatchParam(int16_t);
    void showSynthPatchSection(bool = false); void showSynthPatchSectionParam(bool = false); void showSynthPatchSectionParamValue(bool = false);
    void showSynthPatchMacroParam(bool = false) {} void showSynthPatchMacroParamValue(bool = false) {}
};
@@FUNCS@@
#ifdef TABLE_ROWS
// CRAFTY's wavetable browser as you turn it (TG-111): a card with folders, the Oscillators page
int rows(const char* dir)
{
    MockFs fs(dir); card = &fs;
    Synth s; auto type = polysynth::ENGINE_CREATE(); type->createMetadata(s.p, s.p.m);
    cInstrumentEditor e; e.s = &s;
    for (int i = 0; i < (int)s.p.m.layoutFlat.sections.size(); i++) if (s.p.m.layoutFlat.sections[i].name == "Oscillators") e.sectionListPos = i;
    e.showSynthPatchSection(true); e.showSynthPatchSectionParam(true); e.showSynthPatchSectionParamValue(true);
    int bad = 0;
    auto is = [&](int row, const char* want) { if (std::string(e.paramListValues[row]) != want) { bad++; printf("row %d: \"%s\", expected \"%s\"\n", row, e.paramListValues[row], want); } };
    auto turn = [&](int row, int steps) { e.paramListPos = row; e.showSynthPatchSectionParamValue(true); e.twSteps = steps; e.changeSynthPatchParamValue(steps); };
    std::string names; for (int i = 0; i < e.paramsListData.length; i++) names += std::string(e.paramListNames[i]) + "|";
    printf("rows %s\n", names.c_str());
    if (e.paramsListData.length > 14) bad++; // all on one screen
    is(1, "Off (Bank)"); is(2, "-"); is(3, "-"); is(6, "Off (Bank)");
    twisted_tables::requestScan(); while (!twisted_tables::known()) twisted_tables::service(&fs);
    twisted_favourites::load(&fs);
    turn(1, 1); is(1, "Bass"); is(2, "B00"); is(3, "1/30 Loaded");
    for (int i = 1; i < 30; i++) { turn(2, 1); char t[24]; snprintf(t, 24, "B%02d", i); is(2, t); snprintf(t, 24, "%d/30 Loaded", i + 1); is(3, t); }
    turn(2, 1); is(2, "B29"); is(1, "Bass"); // the end of the folder
    turn(2, -10); is(2, "B19"); turn(2, -30); is(2, "B00"); turn(2, 10); is(2, "B10");
    turn(1, 1); is(1, "Pads/A Very~Folder Name"); // both ends kept
    is(2, "One"); turn(1, 1); is(2, "One"); turn(1, -1); is(1, "Bass"); is(2, "B00");
    turn(3, 5); is(2, "B00"); // Status is read only
    turn(2, 3); e.paramListPos = 2; e.twTableFavourite(); is(3, "4/30 Loaded *"); if (std::string(popup) != "Favourite") bad++;
    turn(1, -1); is(1, "Favourites"); is(2, "B03"); is(3, "1/1 Loaded *"); turn(2, 1); is(2, "B03");
    turn(1, -1); is(1, "Off (Bank)"); is(2, "-"); turn(1, 1); is(1, "Favourites"); turn(1, 1); is(1, "Bass"); is(2, "B00");
    turn(1, -1); is(1, "Favourites"); e.paramListPos = 3; e.twTableFavourite(); is(1, "Bass"); is(3, "4/30 Loaded"); // no longer one
    for (int st = 1; st < 10; st++) { rowState = (TableState)st; e.twTableTexts(); printf("%s, ", e.paramListValues[3]); } rowState = TableState::kLoaded;
    is(6, "Off (Bank)"); turn(6, 1); is(7, "B00"); is(2, "B03"); // Table 2 is its own
    s.p.setParamValue(e.sectionParamsIds[2], 999.f, {}); e.twTableTexts(); is(1, "-"); is(2, "! File 999"); is(3, "Missing"); if (e.twRowStyles[1] != strNewListData::Style::kGrey || e.twRowStyles[2] != strNewListData::Style::kGrey || e.twRowStyles[3] != strNewListData::Style::kNoStyle || e.twRowStyles[6] != strNewListData::Style::kNoStyle) bad++;
    e.paramListPos = 4; int t, p; if (e.twTableRow(4, t, p) != cInstrumentEditor::TableRow::kNone || e.twTableFavourite()) bad++; // WAVE 1 is an ordinary value
    printf("\nrows_bad=%d\n", bad);
    return bad;
}
#endif
int main(int argc, char** argv)
{
#ifdef TABLE_ROWS
    if (argc > 1) return rows(argv[1]);
#endif
#ifdef NEW_ROWS
    char dir[] = "/tmp/uitextXXXXXX"; MockFs noCard(mkdtemp(dir)); card = &noCard;
#endif
    Synth s; auto type = polysynth::ENGINE_CREATE(); type->createMetadata(s.p, s.p.m);
    auto open = [&](cInstrumentEditor& e) { e.s = &s; e.showSynthPatchSection(true); e.showSynthPatchSectionParam(true); e.showSynthPatchSectionParamValue(true); };
    { cInstrumentEditor e; open(e); for (int i = 0; i < e.sectionListLen; i++) printf("tile %d|%s|%s|%d\n", i, &e.sectionNamesBufor[24 * i], e.sectionNamesList[i], i < e.firstMacroIdx ? e.sectionImgList[i] : 0); }
    // from the opening screen: find Preset, then step through the list as the encoder does
    int sec = -1, row = -1;
    for (int i = 0; i < (int)s.p.m.layoutFlat.sections.size() && sec < 0; i++)
        for (int k = 0; k < (int)s.p.m.layoutFlat.sections[i].elements.size(); k++) if (s.p.m.layoutFlat.sections[i].elements[k].id == 0) { sec = i; row = k; break; }
    const auto& P = s.p.m.params[0]; const int n = (int)P.maxValue + 1; int bad = 0;
    cInstrumentEditor e; e.sectionListPos = sec; e.paramListPos = row; open(e);
    printf("preset at tile %d row %d, name %s\n", sec, row, e.paramListNames[row]);
    if (e.paramValueMode != cInstrumentEditor::kList || e.modelListData.length != n) bad++;
    e.changeSynthPatchParamValue(-2000);
    for (int i = 0; i < n; i++)
    {
        const std::string want = P.valueFormatter(s.p, i);
        if (e.paramValueListPos != i || (int)std::lround(*s.p.getParamValue(0)) != i || want != e.modelListData.params[i] || want != e.paramListValues[row] || want.empty()) bad++;
        cInstrumentEditor again; again.sectionListPos = sec; again.paramListPos = row; open(again); // left and re-entered, or the value read back from a project
        if (again.paramValueListPos != i || want != again.paramListValues[row]) bad++;
        e.changeSynthPatchParamValue(1);
    }
    if (e.paramValueListPos != n - 1) bad++;
    s.saved = { "My Bass" }; open(e); // a saved patch follows the built-in presets and does not shift them
    if (e.modelListData.length != n + 1 || std::string(e.modelListData.params[n]) != "> My Bass" || P.valueFormatter(s.p, n - 1) != e.modelListData.params[n - 1]) bad++;
    printf("presets=%d workflow_bad=%d\n", n, bad);
#ifdef NEW_ROWS
    // favourites (TG-156): two presets and the saved patch; the wheel stops only at them; the sound is not touched
    if (!e.twIsPresetParam(0)) return 0; // no presets
    int wrong = 0;
    auto at = [&](int i, bool mark) { if ((e.modelListData.params[i][0] == '*') != mark) { wrong++; printf("mark %d\n", i); } };
    auto go = [&](int i) { e.twFilter = 0; e.changeSynthPatchParamValue(-2000); e.changeSynthPatchParamValue(i); if (e.paramValueListPos != i) { wrong++; printf("at %d, not %d\n", e.paramValueListPos, i); } };
    const int a = 1, b = n - 2;
    e.twPresetFilter(); if (e.twFilter == 1) { wrong++; puts("only favourites without any"); }
    for (int i : { a, b }) { go(i); if (!e.twPresetFavourite() || std::string(popup) != "Favourite" || e.paramValueListPos != i) { wrong++; puts("set"); } }
    at(a, true); at(b, true); at(0, false); at(n, false);
    if (P.valueFormatter(s.p, a).substr(0, 21) != std::string(e.modelListData.params[a] + 2).substr(0, 21)) { wrong++; puts("name"); }
    go(0); e.twPresetFilter(); if (e.twFilter != 1) { wrong++; puts("favourites first"); }
    for (int want : { a, b, b }) { e.changeSynthPatchParamValue(1); if (e.paramValueListPos != want) { wrong++; printf("wheel at %d, not %d\n", e.paramValueListPos, want); } }
    if ((int)std::lround(*s.p.getParamValue(0)) != b) { wrong++; puts("not chosen"); }
    e.changeSynthPatchParamValue(-1); if (e.paramValueListPos != a) { wrong++; puts("back"); }
    { cInstrumentEditor again; again.sectionListPos = sec; again.paramListPos = row; open(again); if (again.modelListData.params[b][0] != '*') { wrong++; puts("re-entered"); } }
    for (int i : { a, b }) { go(i); e.twPresetFavourite(); at(i, false); }
    e.twFilter = 1; e.changeSynthPatchParamValue(-1); if (e.paramValueListPos != b - 1) { wrong++; puts("stuck without favourites"); }
    e.twFilter = 0; e.paramValueListPos = n; e.twPresetFavourite(); if (e.twStepFiltered(1, -1, 1) != n) { wrong++; puts("saved patch"); }
    { // TG-114: what moves what: each row is a setting of its own, its text is its value, and Section goes to it
        cInstrumentEditor m; open(m); m.twToggleMatrix(); const int rows = m.paramsListData.length; printf("matrix:"); if (!m.twMatrix || rows < 2) { wrong++; puts("no matrix"); }
        for (int k = 0; k < rows && m.twMatrix; k++)
        {
            m.changeSynthPatchParam(k == 0 ? 0 : 1); const int id = m.sectionParamsIds[k]; printf(" %s %s,", m.paramListNames[k], m.paramListValues[k]);
            if (m.paramListPos != k || id < 0) { wrong++; puts("row"); }
            const auto before = s.p.v; s.p.setParamValue(id, s.p.m.params[id].maxValue, {}); m.showSynthPatchSectionParam(); m.showSynthPatchSectionParamValue();
            if (std::string(m.paramListValues[k]) != twisted_routes::valueOf(s.p, id).substr(0, 23)) { wrong++; puts("value"); }
            s.p.v = before; m.showSynthPatchSectionParam(true); if (!m.twMatrix || m.paramListPos != k) { wrong++; puts("rebuilt"); }
            m.twToggleMatrix(); if (m.twMatrix || m.sectionParamsIds[m.paramListPos] != id) { wrong++; puts("Section goes elsewhere"); }
            m.twToggleMatrix(); m.changeSynthPatchParam(k); if (m.paramListPos != k) { wrong++; puts("back"); }
        }
        puts("");
    }
    { // TG-105: every preset is in one kind, the wheel finds all of a kind and no other, and the button goes round
        int seen = 0, kinds = 0; printf("kinds:");
        for (int k = 0; k < twisted_preset::kCategories; k++)
        {
            const uint8_t f = uint8_t(twisted_preset::kFirstCategory + k); int have = 0;
            for (int at = e.twStepFiltered(f, -1, 1), last = -1; at > last; last = at, at = e.twStepFiltered(f, at, 1)) have++;
            seen += have; kinds += have > 0; if (have) printf(" %s %d,", twisted_preset::kCategoryName[k], have);
        }
        puts(""); for (int i = 0; i < e.modelListData.length; i++) seen += twisted_preset::isEmpty(e.paramValueListNames[i]); if (seen != e.modelListData.length) { wrong++; printf("%d of %d in a kind\n", seen, e.modelListData.length); }
        if (getenv("NAMES")) for (int i = 0; i < e.modelListData.length; i++) if (e.twPassesFilter(twisted_preset::kFirstCategory + twisted_preset::kOthers, e.paramValueListNames[i], false)) printf("%s|", e.paramValueListNames[i]);
        int presses = 0; e.twFilter = 0; do { e.twPresetFilter(); presses++; } while (e.twFilter && presses < 20); if (presses != kinds + 1 + e.twAnyPasses(1)) { wrong++; printf("%d presses for %d kinds\n", presses, kinds); }
    }
    printf("fav_bad=%d\n", wrong);
    system((std::string("rm -rf ") + dir).c_str());
#endif
}
'''


QUESTION_HARNESS = r'''
#include "CraftyLibrary.h"
#include <cstdio>
namespace lib = crafty_library;
@@FUNCS@@
int main()
{
    for (int a = 0; a < 8; a++) for (int b = 0; b < 8; b++) for (int missed : { 0, 1, 2, 82 }) for (int pat = 0; pat < 2; pat++)
        for (int id = 0; id < (missed == 1 ? CR_NP : 1); id++)
        {
            lib::Fit f; f.tables[0] = (lib::TableFit)a; f.tables[1] = (lib::TableFit)b; f.missed = missed; f.missedId = id; f.patternDiffers = pat;
            char l1[64], l2[96], t[48], v[48];
            tablesText(f, t, sizeof t); valuesText(f, v, sizeof v);
            printf("P|%d|%s|%s\n", f.exact(), t, v);
            if (f.exact()) continue;
            for (const char* end : { "Load anyway?", @@SAVE@@ })
            { fitQuestion(f, end, l1, sizeof l1, l2, sizeof l2); printf("Q|%d|%s|%s\n", (a > 2) + (b > 2) + (missed > 0) + pat, l1, l2); }
        }
}
'''


def font_widths(name):
    """the character widths at the start of a font file, as the firmware measures text (font->data)"""
    out = []
    for a, b in re.findall(r"\{\s*(\d+),\s*(\d+)\s*\}", source(f"core/libs/fonts/{name}.cpp", None)):
        out += [int(a)] * int(b)
        if len(out) >= 128:
            return out[:128]


def width(font, text):
    return sum(font[ord(c)] for c in text)


def label_positions(text, bold):
    """labels of the CRAFTY screens that are not inside their own 94-pixel button"""
    bad = []
    for name, bodies in functions(text).items():
        body = "\n".join(bodies)
        at = {i: 100 * i + 50 for i in range(8)}
        for i, x in re.findall(r"setControlPosition\(IE->label\[(\d)\], ([^,]+), -1\)", body):
            at[int(i)] = eval(x.replace("/", "//"))
        for i, a, b in re.findall(r'refreshLabel\((\d), "([^"]*)", (?:[\w.]+ \? )?"([^"]*)"', body):
            for t in (a, b):
                for font in bold:
                    if t and abs(at[int(i)] - (100 * int(i) + 50)) + width(font, t) / 2 > 47:
                        bad.append(f"{name}: button {int(i) + 1} \"{t}\" centred at {at[int(i)]}")
    return sorted(set(bad))


def tiles(out):
    return [l.split("|") for l in out.splitlines() if l.startswith("tile ")]


with tempfile.TemporaryDirectory() as tmp:
    ui = functions(source(UI, REF))
    bad = local_text(ui)
    for b in bad:
        print("      local text kept:", b[0], b[1])
    check(not bad, f"no local text reaches a label or a popup in the CRAFTY screens ({len(bad)} found)")
    names = [n for n in ("refreshLabel", "showPopup", "mutShowAmount", "mutEncoder", "mutSaveWrite") if n in ui]
    body = source(UI, REF)
    decl = re.search(r"constexpr size_t kPopupLen.*?popupText[^\n]*\n", body, re.S)
    code = TEXT_HARNESS.replace("@@FUNCS@@", (decl.group(0) if decl else "") + "\n".join("\n".join(ui[n]) for n in names))
    r = build_run(tmp, "text", code, ["-DHAS_SHOW_POPUP"] if "showPopup" in ui else [])
    out = r.stdout if r else ""
    print("      " + out.strip().replace("\n", "\n      "))
    check("amount_bad=0" in out, "Mutate shows the engine's amount, every value 0-100 %, drawn late and redrawn")
    check("popup_bad=0" in out, "popup texts are whole when drawn late, and after a newer popup")

    bold = [font_widths("LiberationSans-Bold_14_L4"), font_widths("RobotoMono-Regular_14_L4")]
    plain = [font_widths("LiberationSans-Regular_14_L4"), font_widths("RobotoMono-Regular_14_L4")]
    off = label_positions(body, bold)
    for o in off:
        print("      outside its button:", o)
    check(not off, "every CRAFTY label lies inside its own button, in both screen fonts (TWP-073)")
    if "fitQuestion" in ui:
        funcs = "\n".join(ui[n][0] for n in ("valuesText", "tablesText", "fitQuestion"))
        save = re.search(r'"Save anyway\?[^"]*"', body).group(0)
        o = compile_one(tmp, "synth/crafty/cr_patch.c")
        r = build_run(tmp, "question", QUESTION_HARNESS.replace("@@FUNCS@@", funcs).replace("@@SAVE@@", save), [o, "-lm"])
        lines = [l.split("|") for l in r.stdout.splitlines()] if r else []
        texts = [t for l in lines for t in l[2:]]
        widest = max(texts, key=lambda t: max(width(f, t) for f in plain), default="")
        check(bool(lines) and all(width(f, t) <= 760 for f in plain for t in texts),
              f"the warnings fit the 800-pixel screen; the widest, {max(width(f, widest) for f in plain)}: \"{widest}\"")
        check(all(l[2] or l[3] for l in lines if l[1] == "0" or l[0] == "Q"), "whatever is not exact is said")
        ends = ("", "moved", "changed", "in several folders", "not on the card", "not read yet", "path too long")
        whole = all(l[2].split(": ")[-1] in ends and (not l[3] or l[3].endswith("kept")) for l in lines if l[0] == "P")
        whole = whole and all(l[3].endswith(("anyway?", "keeps all)")) for l in lines if l[0] == "Q")
        check(whole, "no message or question is cut short")
        for want in ("Table 1 File: not on the card", "Table files 1 and 2: changed", "Table 2 File: moved"):
            check(any(want == l[2] for l in lines), f'says "{want}"')

    engines = {"SUB2": ("Sub2SynthVoice", "createSub2Synth"), "SUB": ("SubSynthVoice", "createSubSynth"),
               "JUNO": ("JunoSynthVoice", "createJunoSynth"), "REESE": ("ReeseSynthVoice", "createReeseSynth"),
               "DX7": ("FmSynthVoice", "createFmSynth"), "CHIPTUNE": ("ChiptuneSynthVoice", "createChiptuneSynth"),
               "CRAFTY": ("CraftySynthVoice", "createCraftySynth")}
    want = ["cInstrumentEditor::" + n for n in ("twIsPresetParam", "changeSynthPatchParamValue", "changeSynthPatchParam",
            "showSynthPatchSection", "showSynthPatchSectionParam", "showSynthPatchSectionParamValue")]
    for name, (file, create) in engines.items():
        res = {}
        objs = [f"synth/engines/{file}.cpp"]
        if name == "CRAFTY":
            objs += ["../tools/perf/dsp/crafty_host_stub.cpp"]
            objs += sorted("synth/crafty/" + f for f in os.listdir(os.path.join(ROOT, "core/synth/crafty")) if f.endswith(".c"))
        if name == "DX7":
            objs += ["synth/dreadnought/dn_fm.c"]
        objs = [compile_one(tmp, o) for o in objs]
        for which, ref in (("new", REF), ("old", BASE)):
            text = source(ED, ref)
            f = functions(text)
            chunk = "\n".join("\n".join(f[n]) for n in want)
            rows = which == "new" and "cInstrumentEditor::twTableTurn" in f
            if rows:
                chunk = "\n".join("\n".join(f["cInstrumentEditor::" + n]) for n in ("twTableTurn", "twTableFavourite", "twTableTexts", "twPresetKey", "twPresetFavourite", "twPresetFilter", "twPassesFilter", "twStepFiltered", "twMatrixRows", "twToggleMatrix") if "cInstrumentEditor::" + n in f) + "\n" + chunk
                if "cInstrumentEditor::twTableRow" not in f:
                    chunk = re.search(r"(?ms)^cInstrumentEditor::TableRow cInstrumentEditor::twTableRow.*?^}", text).group(0) + "\n" + chunk
                else:
                    chunk = f["cInstrumentEditor::twTableRow"][0] + "\n" + chunk
            maps = sorted(set(re.findall(r"\bkBitmap\w+", chunk)) - {"kBitmapEnv"})
            code = EDITOR_HARNESS.replace("@@FUNCS@@", chunk).replace("@@BITMAPS@@", ", ".join(maps))
            if rows:
                code = "#define NEW_ROWS\n" + ("#define TABLE_ROWS\n" if name == "CRAFTY" else "") + code
            extra = [f'-DENGINE_HEADER="{file}.h"', f"-DENGINE_CREATE={create}", *objs,
                     "-Wl,--unresolved-symbols=ignore-all"]  # firmware calls these screens never make
            if rows: # the real list and favourites, with the test's clock
                t = open(os.path.join(ROOT, "core/synth/engines/CraftyTables.cpp")).read()
                t = re.sub(r"return Tracker::getInstance\(\)->getPlatform\(\)->getTimer\(\)->(millis|micros)\(\);", "return testMs;", t)
                t = t.replace('#include "Tracker.h"', "extern unsigned testMs;").replace("Tracker::getInstance()->getPlatform()->getTimer()->micros()", "1")
                open(os.path.join(tmp, "tables.cpp"), "w").write(t)
                extra = [*extra[:-1], os.path.join(tmp, "tables.cpp"), "synth/engines/Favourites.cpp", extra[-1]]
            res[which] = build_run(tmp, name + which, code, extra)
            if rows and name == "CRAFTY" and res[which]:
                card = os.path.join(tmp, "card")
                for folder, files in (("Bass", [f"B{i:02d}" for i in range(30)]), ("Pads/A Very Long Folder Name", ["One"])):
                    os.makedirs(os.path.join(card, "Crafty/Wavetables", folder))
                    for w in files:
                        open(os.path.join(card, "Crafty/Wavetables", folder, w + ".wav"), "w").write("x")
                r = subprocess.run([os.path.join(tmp, name + which), card], capture_output=True, text=True, errors="replace")
                print("      " + r.stdout.strip().replace("\n", "\n      "))
                check("rows_bad=0" in r.stdout, "CRAFTY's wavetable rows: Folder, File and Status, one file a click, SHIFT, both ends, favourites, every state (TG-111)")
        if not res["new"] or not res["old"]:
            check(False, f"{name}: harness did not build")
            continue
        new, old = tiles(res["new"].stdout), tiles(res["old"].stdout)
        print(f"      {name}: " + ", ".join(t[2] or "(blank)" for t in new))
        check(bool(new) and all(t[2] for t in new), f"{name}: every tile has a label")
        check(len(new) == len(old) and all(a[1] == b[1] and a[3] == b[3] and (a[2] == b[2] or not b[2]) for a, b in zip(new, old)),
              f"{name}: order, icons and the labels that existed are unchanged")
        if name != "CHIPTUNE":
            print("      " + "\n      ".join(l[:3000] for l in res["new"].stdout.splitlines() if l.startswith("kinds") or "|" in l and os.environ.get("NAMES")))
            check("fav_bad=0" in res["new"].stdout, f"{name}: favourites are marked, kept on the card, and the wheel can stop only at them (TG-156)")
        m = re.search(r"presets=(\d+) workflow_bad=(\d+)", res["new"].stdout)
        if name in ("SUB2", "SUB", "JUNO", "REESE", "CRAFTY"):
            check(bool(m) and m.group(2) == "0" and (name != "SUB2" or m.group(1) == "128"),
                  f"{name}: Preset lists, selects and recalls all {m.group(1) if m else '?'} presets; a saved patch follows them")
print(f"ui text: {fails} failed")
sys.exit(1 if fails else 0)
