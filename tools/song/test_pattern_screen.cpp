// Twisted: the Pattern Tools screen itself (tPatternTools.cpp) with the real undo (fileManagerUndo.cpp) and the real
// sequencer playing, buttons pressed at random. The display and the button table are stand-ins.
#define TRACE_LIB
#define PATTERN_SCREEN
#include "seq_trace.cpp"
#include "PatternTools.h"
#include "fileManagerUndo.cpp"
extern cPatternEditor patternEditor;
extern InterfacePopups mtPopups;
static int failed = 0;
#define CHECK(name, cond) do { const bool ok_ = (cond); failed += !ok_; printf("%s  %s\n", ok_ ? "ok  " : "FAIL", name); } while (0)

RAW(cDisplay, display, 1)
RAW(InputProcessor, inputs, 1)
extern InputProcessor inputs;
InputProcessor* ModuleBase::ip = &inputs;
strTrackerPattern cPatternEditor::trackerPattern; static strTrackerPattern::strTracks trackerTexts[16]; strTrackerPattern::strTracks (&strTrackerPattern::track)[strTrackerPattern::kTrackCount] = trackerTexts;
static void (*plain[64])() = {};
static void (*numbered[64])(uint8_t) = {};
static void (*jog)(int16_t) = nullptr;
void InputProcessor::clearButton(uint8_t b) { plain[b] = nullptr; numbered[b] = nullptr; }
void InputProcessor::clearButtonsRange(uint8_t a, uint8_t b) { for (int i = a; i <= b; i++) clearButton(uint8_t(i)); }
void InputProcessor::setButtonObj(uint8_t b, uint8_t, void (*f)()) { clearButton(b); plain[b] = f; }
void InputProcessor::setButtonObj(uint8_t b, uint8_t, void (*f)(uint8_t)) { clearButton(b); numbered[b] = f; }
void InputProcessor::setPadsGlobal(void (*)(uint8_t, uint8_t, int16_t)) {}
void InputProcessor::setPotObj(uint8_t, void (*f)(int16_t), bool) { jog = f; }
static const char *shown[8][2], *popup[2] = { "", "" };
static int longest = 0, popups = 0;
void cDisplay::refreshControl(hControl) {}
void cDisplay::synchronizeRefresh() {}
void cDisplay::setControlColors(hControl, const uint32_t*) {}
void cDisplay::setControlData(hControl, void*) {}
void cDisplay::setControlStyle(hControl, uint32_t) {}
void cDisplay::setControlStyle2(hControl, uint32_t) {}
void cDisplay::setControlValue(hControl, int) {}
void cDisplay::setControlText(hControl c, const char* t) { shown[c][0] = t; longest = std::max(longest, (int)strlen(t)); }
void cDisplay::setControlText2(hControl c, const char* t) { shown[c][1] = t; longest = std::max(longest, (int)strlen(t)); }
void InterfacePopups::show(uint8_t, const char* a, const char* b, uint8_t) { popup[0] = a; popup[1] = b; popups++; }
void cFileManager::autosaveProjectStruct_ASAP() {}
static Sequencer::strPattern scratch;
Sequencer::strPattern* cFileManager::getScratchPattern() { return &scratch; }
#include "GrooveStore.h"
static Sequencer::strPattern otherPattern; static bool otherThere = true, grooveThere = false, cardFails = false;
const Sequencer::strPattern* cFileManager::readPatternForTools(uint8_t) { return otherThere ? &otherPattern : nullptr; }
bool twBreakGroove(PatternTools::Groove& g) { if (grooveThere) PatternTools::readyGroove(g, 3); return grooveThere; }
static PatternTools::Groove mine[4]; static bool used[4];
namespace GrooveStore { void load() {} const PatternTools::Groove* get(int i) { return used[i] ? &mine[i] : nullptr; } int firstEmpty() { for (int i = 0; i < 4; i++) if (!used[i]) return i; return -1; }
bool put(int i, const PatternTools::Groove& g) { if (i < 0 || i > 3) abort(); mine[i] = g; used[i] = true; return !cardFails; } }
#include "PatternStore.h"
static Sequencer::strPattern second; Sequencer::strPattern* cFileManager::getSecondScratchPattern() { return &second; }

static std::map<int, std::pair<Sequencer::strPattern, PatternTools::Area>> shelves[2];
namespace PatternStore { void open(Shelf) {} bool has(Shelf s, int i) { return shelves[(int)s].count(i); } int firstEmpty(Shelf s) { for (int i = 0; i < kSlots; i++) if (!has(s, i)) return i; return -1; }
bool put(Shelf s, int i, const PatternTools::Pattern& p, const PatternTools::Area& a, const Frozen*) { if (i < 0 || i >= kSlots) abort(); if (cardFails) return false; shelves[(int)s][i] = { p, a }; return true; }
bool get(Shelf s, int i, PatternTools::Pattern& p, PatternTools::Area& a, Frozen*) { if (!has(s, i) || cardFails) return false; p = shelves[(int)s][i].first; a = shelves[(int)s][i].second; return true; } }
void cPatternEditor::activateLabelsBorder() {}
void cPatternEditor::refreshPattern() {}
static int starts = 0;
cPatternEditor::cPatternEditor() {}
void cPatternEditor::update() {}
void cPatternEditor::start(uint32_t) { if (isToolOpen()) endTools(true); starts++; } // as the firmware's
void cPatternEditor::stop() { if (isToolOpen()) endTools(true); }
void cPatternEditor::initDisplayControls() {}
void cPatternEditor::hideControlsUnderMiniMenu() {}

using Pattern = Sequencer::strPattern;
static bool same(const Pattern& a, const Pattern& b) // as heard and as shown
{
    for (int t = 0; t < kAllTracks; t++)
        if (Sequencer::trackLastStep(&a, t) != Sequencer::trackLastStep(&b, t) || memcmp(a.track[t].step, b.track[t].step, sizeof(a.track[t].step))) return false;
    return Sequencer::hasTrackLengths(&a) == Sequencer::hasTrackLengths(&b);
}
static bool heardSame(const Pattern& a, const Pattern& b) { for (int t = 0; t < kAllTracks; t++) if (Sequencer::trackLastStep(&a, t) != Sequencer::trackLastStep(&b, t) || memcmp(a.track[t].step, b.track[t].step, (a.track[0].length + 1) * sizeof(a.track[t].step[0]))) return false; return a.track[0].length == b.track[0].length; } // without the steps after the end
static Pattern& live() { return *sequencer.getActualPattern(); }
static void press(int b) { if (numbered[b]) numbered[b](uint8_t(b)); else if (plain[b]) plain[b](); }
static void turn(int v) { if (jog) jog(int16_t(v)); }
static char anyTheme[65536];
static Pattern noisy(int steps)
{
    Pattern p; sequencer.clearPattern(&p); Sequencer::setPatternLastStep(&p, uint8_t(steps - 1));
    for (int t = 0; t < kAllTracks; t++) for (int s = 0; s < steps; s++) if (!rnd(3)) { p.track[t].step[s].note = int8_t(20 + rnd(60)); p.track[t].step[s].instrument = uint8_t(rnd(48)); }
    if (rnd(2)) for (int t = 1; t < kAllTracks; t++) if (rnd(2)) Sequencer::setTrackLastStep(&p, t, uint8_t(rnd(steps)));
    return p;
}
static void newScreen(int steps, bool playing)
{
    setUp(); display.theme = reinterpret_cast<const Theme*>(anyTheme); live() = noisy(steps); card[1] = live(); card[2] = noisy(steps);
    patternEditor.tool = cPatternEditor::Tool::none; patternEditor.editMode = 1;
    for (int i = 0; i < 8; i++) patternEditor.label[i] = i;
    auto& e = cPatternEditor::trackerPattern; e.selectState = rnd(2) ? 2 : 1; e.actualTrack = int8_t(rnd(16)); e.actualStep = int16_t(rnd(steps)); e.selectColumn = rnd(4) == 0;
    e.selectStartTrack = int8_t(rnd(16)); e.selectEndTrack = int8_t(rnd(16)); e.selectStartStep = int16_t(rnd(steps)); e.selectEndStep = int16_t(rnd(steps));
    if (playing) { if (rnd(2)) { mtProject.song.playlist[0] = 1; mtProject.song.playlist[1] = 2; sequencer.player.songMode = 1; sequencer.play(); } else sequencer.playPattern(); }
}
int main()
{
    using Tool = cPatternEditor::Tool;
    new (&patternEditor) cPatternEditor();
    { newScreen(16, false); patternEditor.editMode = 0; patternEditor.openTools(); CHECK("not in edit mode: it says so and stays closed", !patternEditor.isToolOpen() && strstr(popup[0], "editing")); }
    { newScreen(16, false); auto& e = cPatternEditor::trackerPattern; e.selectState = 1; e.actualTrack = 0; patternEditor.openTools(); press(interfaceButton5); CHECK("track 1 has no length of its own: it says why", patternEditor.tool == Tool::menu && strstr(popup[0], "Track 1"));
      patternEditor.start(0); e.actualTrack = 4; live() = noisy(16); Sequencer::setPatternLastStep(&live(), 15); for (int t = 1; t < 16; t++) Sequencer::setTrackLastStep(&live(), t, 15); patternEditor.openTools(); press(interfaceButton5); const bool all = !strcmp(shown[0][1], "Pattern"); turn(-4); const bool twelve = !strcmp(shown[0][1], "12") && Sequencer::trackLastStep(&live(), 4) == 11; popup[0] = ""; press(interfaceButton7); CHECK("track length: from the pattern's down, Keep warns about older firmware", all && twelve && strstr(popup[0], "Older") && strstr(popup[1], "track 1")); }
    bool revert = true, undone = true, kept = true, untouched = true, steps = true, reach = true, never = true; unsigned seen = 0; int highest = 0; long presses = 0, changed = 0, moved = 0;
    for (int round = 0; round < 3000; round++)
    {
        newScreen(1 + rnd(64), rnd(2)); std::vector<Pattern> before; const Pattern first = live();
        auto stored = [] { return undoHistory().undoCount(); };
        const int storedBefore = stored(); patternEditor.openTools(); int tools = 0;
        for (int n = 0; n < 12 && patternEditor.isToolOpen(); n++)
        {
            Pattern was = live(); const int pattern = mtProject.values.actualPattern, count = stored();
            otherPattern = noisy(1 + rnd(64)); otherThere = rnd(4); grooveThere = rnd(2); cardFails = rnd(2); if (!rnd(4)) used[rnd(4)] = false;
            for (int k = rnd(3); k--;) press(interfaceButton6); press(interfaceButton0 + rnd(6)); if (!rnd(6)) shelves[rnd(2)].clear(); if (patternEditor.tool <= Tool::menu) continue; tools++; seen |= 1u << (int)patternEditor.tool;
            untouched &= same(live(), was) && stored() == count;
            bool gone = false; const Tool which = patternEditor.tool;
            for (int k = rnd(20); k-- > 0;)
            {
                switch (rnd(4)) { case 0: press(interfaceButton0 + rnd(6)); break; case 1: { static const uint8_t arrows[] = { interfaceButtonLeft, interfaceButtonRight, interfaceButtonUp, interfaceButtonDown }; press(arrows[rnd(4)]); break; } default: turn(rnd(41) - 20); }
                presses++; if (sequencer.isPlay()) run(rnd(3) * kStepTicks);
                patternEditor.updateTools(); if (mtProject.values.actualPattern != pattern || patternEditor.tool != which) { gone = true; moved++; break; }
            }
            if (gone) { reach &= !patternEditor.isToolOpen(); break; }
            const auto& a = patternEditor.toolArea; if (which != Tool::snapshots && which != Tool::clips) for (int t = 0; t < kAllTracks; t++) if (t < a.firstTrack || t > a.lastTrack) never &= !memcmp(live().track[t].step, was.track[t].step, sizeof(was.track[t].step)) && Sequencer::trackLastStep(&live(), t) == Sequencer::trackLastStep(&was, t);
            const Pattern now = live(); const bool touched = patternEditor.toolTouched; const int how = rnd(3);
            if (how == 0) { press(interfaceButton6); revert &= same(live(), was) && (stored() == count || (touched && count > 15 && stored() > 10 && stored() < count)); /* when full, the oldest made room */ }
            else { if (how == 1) press(interfaceButton7); else { patternEditor.stop(); } kept &= same(live(), now); steps &= stored() == count + touched || (touched && count > 15 && stored() > 10 && stored() < count); highest = std::max(highest, stored()); changed += !same(now, was);
                if (touched) { newFileManager.undoPattern(); undone &= same(live(), was); newFileManager.redoPattern(); undone &= same(live(), now); } if (how == 2) break; }
        }
        if (patternEditor.isToolOpen()) { press(interfaceButton7); reach &= !patternEditor.isToolOpen(); }
    }
    CHECK("all fifteen tools were opened", seen == 0x1FFFCu);
    { for (auto& x : shelves) x.clear(); cardFails = false; newScreen(16, false); auto& e = cPatternEditor::trackerPattern; e.selectState = 1; e.actualTrack = 2; e.actualStep = 4; live() = noisy(16); const Pattern first = live(); projectMarks = 0;
      patternEditor.openTools(); press(interfaceButton6); press(interfaceButton6); const bool page = !strcmp(shown[0][0], "Conditions") && !strcmp(shown[1][0], "Snapshots") && !strcmp(shown[2][0], "Clips") && !strcmp(shown[6][1], "3 / 3"); press(interfaceButton1); const bool empty = !strcmp(shown[0][1], "Now") && !strcmp(shown[1][1], "As 1") && !strcmp(shown[2][1], "All"); press(interfaceButton1);
      const bool stored = shelves[0].size() == 1 && projectMarks == 1 && same(shelves[0][0].first, first) && same(live(), first) && strstr(popup[0], "Snapshot 1"); press(interfaceButton7);
      const Pattern second_ = [] { Pattern p = noisy(16); return p; }(); live() = second_; patternEditor.openTools(); press(interfaceButton6); press(interfaceButton6); press(interfaceButton1); turn(1); const bool back = heardSame(live(), first) && !strcmp(shown[0][1], "1"); turn(-1); const bool now = same(live(), second_); turn(1);
      press(interfaceButton1); const bool replaced = same(shelves[0][0].first, second_) && same(live(), second_); press(interfaceButton6); const bool reverted = same(live(), second_);
      CHECK("snapshots: kept, heard, back to now; replaced by the pattern as it was before the tool", page && empty && stored && back && now && replaced && reverted); if (!(page && empty && stored && back && now && replaced && reverted)) printf("  %d %d %d %d %d %d %d\n", page, empty, stored, back, now, replaced, reverted);
      for (int i = 0; i < 8; i++) shelves[0][i] = { first, { 0, 15, 0, 15 } }; live() = second_; patternEditor.openTools(); press(interfaceButton6); press(interfaceButton6); press(interfaceButton1); const auto keep = shelves[0]; popup[0] = ""; press(interfaceButton1); bool none = strstr(popup[0], "All eight") && !strcmp(shown[1][1], "All used"); for (auto& [i, x] : shelves[0]) none &= same(x.first, first); CHECK("snapshots: with eight, none is replaced unless it was chosen", none); press(interfaceButton6); patternEditor.start(0); }
    { memset(used, 0, sizeof(used)); newScreen(16, false); auto& e = cPatternEditor::trackerPattern; e.selectState = 1; e.actualTrack = 2; live() = noisy(16); Sequencer::setPatternLastStep(&live(), 15); for (int t = 1; t < 16; t++) Sequencer::setTrackLastStep(&live(), t, 15);
      for (int i = 0; i < 16; i++) { auto& x = live().track[2].step[i]; x = {}; x.volume = -1; x.micromove = -1; x.note = int8_t(i % 2 ? 60 : 40); if (i % 2) PatternTools::setTicks(x, 9); } const Pattern was = live();
      patternEditor.openTools(); press(interfaceButton6); const bool page = !strcmp(shown[0][0], "Groove") && !strcmp(shown[3][0], "Morph"); press(interfaceButton0); const bool free = !strcmp(shown[4][1], "To Mine 1"); cardFails = false; press(interfaceButton4);
      const bool taken = used[0] && mine[0].late[1] == 9 && mine[0].late[2] == 0 && !strcmp(shown[0][1], "Mine 1") && same(live(), was) && strstr(popup[0], "Mine 1");
      press(interfaceButton0); for (int i = 0; i < 11; i++) turn(-1); press(interfaceButton1); turn(100); bool straight = true; for (int i = 0; i < 16; i++) straight &= PatternTools::ticksOf(live().track[2].step[i]) == 0; press(interfaceButton0); for (int i = 0; i < 11; i++) turn(1); const bool back = same(live(), was);
      CHECK("groove: taken from the notes, straight at 100 %, and its own groove brings the notes back", page && free && taken && straight && back);
      for (bool& u : used) u = true; const auto keep = mine[0]; turn(-5); popup[0] = ""; press(interfaceButton4); CHECK("groove: with four of your own, none is replaced unless it was chosen", strstr(popup[0], "All four") && !memcmp(&keep, &mine[0], sizeof(keep)) && !strcmp(shown[4][1], "All used")); }
    CHECK("opening a tool changes nothing and takes no undo step", untouched);
    CHECK("Revert: the pattern as it was, no undo step left behind", revert);
    CHECK("Keep, or leaving the screen: what was heard last stays, one undo step", kept && steps);
    CHECK("Undo and Redo afterwards", undone); CHECK("more than the 19 steps of before", highest > 40); printf("      up to %d steps\n", highest);
    CHECK("tracks outside the selection never change", never);
    CHECK("another pattern comes while a tool is open: the tool closes", reach && moved > 20);
    CHECK("the texts fit their buttons (11 characters)", longest <= 11);
    printf("      %ld presses, %ld patterns changed, %ld times another pattern came\n", presses, changed, moved);
    printf("%s: %d failed\n", failed ? "FAILED" : "passed", failed);
    return failed ? 1 : 0;
}
