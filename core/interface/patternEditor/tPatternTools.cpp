// Twisted: Pattern editor > More > Pattern Tools (TG-022, 023, 069 to 077, 080, 085). What the tools do to a pattern is in
// core/source/PatternTools.cpp; this is the screen and its buttons.
#include "patternEditor/patternEditor.h"

#if TW_PATTERN_TOOLS

#include "core/interfacePopups.h"
#include "GrooveStore.h"
#include "PatternStore.h"
#include "fileManager.h"
#include "mtSequencer.h"
#include "mtStructs.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

static cPatternEditor* PTE = &patternEditor;
extern strMtProject mtProject;
bool twBreakGroove(PatternTools::Groove& to); // breakLab.cpp: false, none taken there yet

using Tool = cPatternEditor::Tool;
using Pattern = PatternTools::Pattern;

// The pattern as it was when the tool was opened: the last undo step, once something was changed. Sample memory takes all
// the memory there is, so the tools have none of their own.
static const Pattern& original(bool touched)
{
    return touched ? *newFileManager.getPatternUndoRevision() : *sequencer.getActualPattern();
}

namespace
{
enum class Kind : uint8_t { none, steps, time, percent, take, onOff, locked, moves, rate, fade, length, groove, get, block, hold, ticks, pattern, together, choice, most, where, condition, slot, store, tracks };
struct Setting
{
    const char* name;
    Kind kind;
    int16_t start;
};
const Setting kSettings[17][6] = {
    {}, // no tool
    {}, // the menu
    { { "Rotate by", Kind::steps, 0 }, { "What", Kind::moves, 0 } },
    { { "Later by", Kind::time, 0 } },
    { { "Amount", Kind::percent, 0 }, { "Timing", Kind::onOff, 1 }, { "Volume", Kind::onOff, 1 }, { "Take", Kind::take, 1 } },
    { { "Intensity", Kind::percent, 0 }, { "Take", Kind::take, 1 }, { "Notes", Kind::locked, 0 }, { "Rhythm", Kind::locked, 0 }, { "Volume", Kind::locked, 0 }, { "Effects", Kind::locked, 0 } },
    { { "From", Kind::rate, 2 }, { "To", Kind::rate, 5 }, { "Volume", Kind::fade, 0 } },
    { { "Length", Kind::length, 0 } },
    { { "Groove", Kind::groove, 0 }, { "Amount", Kind::percent, 0 }, { "Timing", Kind::onOff, 1 }, { "Volume", Kind::onOff, 0 }, { "Take Groove", Kind::get, 0 } },
    { { "Amount", Kind::percent, 0 }, { "Take", Kind::take, 1 }, { "Block", Kind::block, 1 }, { "Repeats", Kind::percent, 20 }, { "Keep", Kind::hold, 1 } },
    { { "Amount", Kind::percent, 0 }, { "Take", Kind::take, 1 }, { "Level", Kind::percent, 40 }, { "Late", Kind::ticks, 0 } },
    { { "Amount", Kind::percent, 0 }, { "With", Kind::pattern, 1 }, { "Take", Kind::take, 1 }, { "Block", Kind::block, 2 }, { "Tracks", Kind::together, 0 } },
    { { "Amount", Kind::percent, 0 }, { "Take", Kind::take, 1 }, { "Choose", Kind::choice, 0 }, { "Keep", Kind::hold, 1 } },
    { { "Amount", Kind::percent, 0 }, { "Take", Kind::take, 1 }, { "Most", Kind::most, 2 }, { "Where", Kind::where, 0 } },
    { { "Amount", Kind::percent, 0 }, { "Take", Kind::take, 1 }, { "Plays", Kind::condition, 4 }, { "Where", Kind::where, 0 } },
    { { "Snapshot", Kind::slot, 0 }, { "Keep This", Kind::store, 0 }, { "Tracks", Kind::tracks, 0 } },
    { { "Clip", Kind::slot, 0 }, { "Copy Here", Kind::store, 0 }, { "Fill", Kind::onOff, 0 } },
};
constexpr int kFirstPage = 6, kTools = 15, kPages = (kTools + kFirstPage - 1) / kFirstPage;
const char* const kPageNames[kPages] = { "1 / 3", "2 / 3", "3 / 3" };
constexpr int kFromBreak = PatternTools::kGrooves, kMine = kFromBreak + 1, kGrooveChoices = kMine + GrooveStore::kSlots;
const char* const kHolds[3] = { "Nothing", "Beat 1", "1, 2 and 4" };

// Where Take Groove puts it: the place of your own that is chosen, else a free one; -1: all four are used
int grooveSlot(int chosen) { return chosen >= kMine ? chosen - kMine : GrooveStore::firstEmpty(); }

bool chosenGroove(int which, PatternTools::Groove& to)
{
    if (which < PatternTools::kGrooves)
    {
        PatternTools::readyGroove(to, which);
        return true;
    }
    if (which == kFromBreak)
        return twBreakGroove(to);
    const PatternTools::Groove* mine = GrooveStore::get(which - kMine);
    if (mine != nullptr)
        to = *mine;
    return mine != nullptr;
}
const char* const kToolNames[kTools][2] = { { "Rotate", "" }, { "Shift", "Time" }, { "Humanise", "" }, { "Mutate", "" }, { "Roll", "" }, { "Track", "Length" },
                                             { "Groove", "" }, { "Cut Up", "" }, { "Ghost", "Notes" }, { "Morph", "" }, { "Random", "Slices" }, { "Ratchets", "" },
                                             { "Conditions", "" }, { "Snapshots", "" }, { "Clips", "" } };
const char* const kChoices[3] = { "Any", "As played", "Near" };
const char* const kWheres[3] = { "All notes", "Off beats", "Last beat" };
const char* const kMoves[3] = { "All", "Notes", "Effects" };
const char* const kFades[3] = { "Flat", "Rising", "Falling" };

int volumeOf(uint8_t instrument) { return sequencer.getInstrumentVolume(instrument); }

PatternTools::Slices slicesOf(uint8_t instrument)
{
    PatternTools::Slices r;
    if (instrument < kSampleInstrumentsCount)
    {
        const strInstrument& i = mtProject.instrument[instrument];
        r.notes = i.playMode == playModeBeatSlice;
        r.selected = i.selectedSlice;
        r.count = i.isActive && (r.notes || i.playMode == playModeSlice) ? i.sliceNumber : 0;
    }
    return r;
}

void button(uint8_t which) { PTE->toolButton(which - interfaceButton0); }
void turn(int16_t value) { PTE->toolTurn(value); }
void left() { PTE->toolMove(-1); }
void right() { PTE->toolMove(1); }
void up() { PTE->toolTurn(1); }
void down() { PTE->toolTurn(-1); }
void noPads(uint8_t, uint8_t, int16_t) {}
} // namespace

void cPatternEditor::openTools()
{
    if (!editMode)
    {
        mtPopups.show(0, "Switch editing on first", "Press Rec");
        return;
    }
    if (sequencer.isRec())
    {
        mtPopups.show(0, "Stop recording first");
        return;
    }
    tool = Tool::menu;
    toolPage = 0;
    toolPlace = 0;
    toolTouched = false;
    toolPattern = (uint8_t)mtProject.values.actualPattern;

    // The selection, or else the whole track
    const bool selected = trackerPattern.selectState == 2;
    toolSelected = selected;
    const int last = sequencer.getPatternToUI()->track[0].length;
    toolArea.firstTrack = selected ? std::min(trackerPattern.selectStartTrack, trackerPattern.selectEndTrack) : trackerPattern.actualTrack;
    toolArea.lastTrack = selected ? std::max(trackerPattern.selectStartTrack, trackerPattern.selectEndTrack) : trackerPattern.actualTrack;
    const bool steps = selected && !trackerPattern.selectColumn;
    toolArea.firstStep = steps ? std::min(trackerPattern.selectStartStep, trackerPattern.selectEndStep) : 0;
    toolArea.lastStep = steps ? std::min<int>(std::max(trackerPattern.selectStartStep, trackerPattern.selectEndStep), last) : last;

    // Play and the screens stay; what would change the pattern beside the tool goes
    for (const uint8_t b : { interfaceButtonCopy, interfaceButtonInsert, interfaceButtonDelete, interfaceButtonRec, interfaceButtonShift, interfaceButtonNote,
                             interfaceButtonInstr, interfaceButtonVol, interfaceButtonFx, interfaceButtonPattern, interfaceButtonMiniMiddle })
    {
        ip->clearButton(b);
    }
    ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    for (uint8_t b = interfaceButton0; b <= interfaceButton7; b++)
    {
        ip->setButtonObj(b, buttonPress, button);
    }
    ip->setButtonObj(interfaceButtonLeft, buttonPress, left);
    ip->setButtonObj(interfaceButtonRight, buttonPress, right);
    ip->setButtonObj(interfaceButtonUp, buttonPress, up);
    ip->setButtonObj(interfaceButtonDown, buttonPress, down);
    ip->setPotObj(interfacePot0, turn);
    ip->setPadsGlobal(noPads);
    showToolLabels();
}

void cPatternEditor::openTool(Tool which)
{
    if (which == Tool::length && toolArea.lastTrack == 0)
    {
        mtPopups.show(0, "Track 1 sets the pattern's length", "Choose another track");
        return;
    }
    tool = which;
    toolPlace = 0;
    toolTouched = false;
    for (int i = 0; i < 6; i++)
    {
        toolValue[i] = kSettings[(int)which][i].start;
    }
    if (which == Tool::length)
    {
        toolValue[0] = Sequencer::trackLastStep(sequencer.getActualPattern(), toolArea.lastTrack) + 1;
    }
    if (which == Tool::groove)
    {
        GrooveStore::load();
    }
    if (which == Tool::snapshots || which == Tool::clips)
    {
        PatternStore::open(which == Tool::clips ? PatternStore::Shelf::clips : PatternStore::Shelf::snapshots);
    }
    if (which == Tool::snapshots)
    {
        toolValue[2] = toolSelected; // without a selection: the whole pattern
    }
    if (which == Tool::morph)
    {
        toolValue[1] = toolPattern < PATTERN_INDEX_MAX ? toolPattern + 1 : toolPattern - 1;
    }
    showToolLabels();
}

void cPatternEditor::toolButton(uint8_t place)
{
    if (tool == Tool::menu)
    {
        const int which = place + toolPage * kFirstPage;
        if (place < kFirstPage && which < kTools)
        {
            openTool((Tool)((int)Tool::rotate + which));
        }
        else if (place == 6)
        {
            toolPage = (toolPage + 1) % kPages;
            showToolLabels();
        }
        else if (place == 7)
        {
            closeTools(true);
        }
        return;
    }
    if (place >= 6)
    {
        closeTools(place == 7);
        return;
    }
    const Kind kind = kSettings[(int)tool][place].kind;
    if (kind == Kind::none)
    {
        return;
    }
    if (kind == Kind::get)
    {
        takeToolGroove();
        return;
    }
    if (kind == Kind::store)
    {
        storeToolPattern();
        return;
    }
    toolPlace = place;
    if (kind == Kind::onOff || kind == Kind::locked || kind == Kind::together || kind == Kind::tracks)
    {
        toolTurn(toolValue[place] ? -1 : 1);
        return;
    }
    if (kind == Kind::take)
    {
        toolTurn(1); // another one
        return;
    }
    showToolLabels();
}

void cPatternEditor::toolMove(int value)
{
    if (tool == Tool::menu)
    {
        return;
    }
    const int place = toolPlace + value;
    if (place >= 0 && place < 6 && kSettings[(int)tool][place].kind != Kind::none && kSettings[(int)tool][place].kind != Kind::get && kSettings[(int)tool][place].kind != Kind::store)
    {
        toolPlace = (uint8_t)place;
        showToolLabels();
    }
}

void cPatternEditor::toolTurn(int value)
{
    if (tool == Tool::menu)
    {
        return;
    }
    int low = 0, high = 1;
    switch (kSettings[(int)tool][toolPlace].kind)
    {
        case Kind::steps:
            high = toolArea.lastStep - toolArea.firstStep;
            low = -high;
            break;
        case Kind::time:
            low = -8 * PatternTools::kTicks;
            high = 8 * PatternTools::kTicks;
            break;
        case Kind::percent: high = 100; break;
        case Kind::take:
            low = 1;
            high = 99;
            break;
        case Kind::groove:
            high = kGrooveChoices - 1;
            value = std::clamp(value, -1, 1);
            break;
        case Kind::condition:
            high = PatternTools::kConditions - 1;
            value = std::clamp(value, -1, 1);
            break;
        case Kind::slot: // 0: the pattern as it is
            high = PatternStore::kSlots;
            value = std::clamp(value, -1, 1);
            break;
        case Kind::block:
            high = 3;
            value = std::clamp(value, -1, 1);
            break;
        case Kind::ticks: high = PatternTools::kTicks / 2 - 1; break;
        case Kind::pattern:
            low = PATTERN_INDEX_MIN;
            high = PATTERN_INDEX_MAX;
            break;
        case Kind::moves:
        case Kind::fade:
        case Kind::hold:
        case Kind::choice:
        case Kind::where:
            high = 2;
            value = std::clamp(value, -1, 1);
            break;
        case Kind::most:
            high = PatternTools::kRatchets - 1;
            value = std::clamp(value, -1, 1);
            break;
        case Kind::rate:
            high = PatternTools::kRates - 1;
            value = std::clamp(value, -1, 1);
            break;
        case Kind::length:
            low = 1;
            high = sequencer.getActualPattern()->track[0].length + 1;
            break;
        default: break;
    }
    int16_t& v = toolValue[toolPlace];
    const int16_t was = v;
    v = (int16_t)std::clamp(v + value, low, high);
    if (kSettings[(int)tool][toolPlace].kind == Kind::take && v == was)
    {
        v = (int16_t)(value > 0 ? low : high);
    }
    if (v != was || (tool == Tool::roll && !toolTouched))
    {
        applyTool();
    }
    showToolLabels();
}

void cPatternEditor::applyTool()
{
    if (toolPattern != mtProject.values.actualPattern) // the song went on: updateTools() closes the tool
    {
        return;
    }
    if (!toolTouched)
    {
        toolTouched = true;
        newFileManager.storePatternUndoRevision();
    }
    const Pattern& toolOriginal = original(true);
    Pattern& toolResult = *newFileManager.getScratchPattern();
    toolResult = toolOriginal;
    const int16_t* v = toolValue;
    using namespace PatternTools;
    switch (tool)
    {
        case Tool::rotate:
            rotate(toolResult, toolOriginal, toolArea, v[0], v[1] == 0 ? kAll : v[1] == 1 ? kNotes | kVolume | kTiming : kEffects);
            break;
        case Tool::shift: shift(toolResult, toolOriginal, toolArea, v[0]); break;
        case Tool::humanise:
            humanise(toolResult, toolOriginal, toolArea, v[0], (uint32_t)v[3], (v[1] ? kTiming : 0) | (v[2] ? kVolume : 0), volumeOf);
            break;
        case Tool::mutate:
            mutate(toolResult, toolOriginal, toolArea, v[0], (uint32_t)v[1],
                   (v[2] ? kNotes : 0) | (v[3] ? kRhythm : 0) | (v[4] ? kVolume : 0) | (v[5] ? kEffects : 0), volumeOf);
            break;
        case Tool::roll:
            if (PatternTools::roll(toolResult, toolOriginal, toolArea, v[0], v[1], (Fade)v[2], volumeOf) == 0)
            {
                mtPopups.show(0, "No note to repeat", "Put one in the selection");
            }
            break;
        case Tool::length:
            for (int t = std::max<int>(toolArea.firstTrack, 1); t <= toolArea.lastTrack; t++)
            {
                Sequencer::setTrackLastStep(&toolResult, t, (uint8_t)(v[0] - 1));
            }
            break;
        case Tool::groove:
        {
            Groove groove;
            if (chosenGroove(v[0], groove))
            {
                applyGroove(toolResult, toolOriginal, toolArea, groove, v[1], (v[2] ? kTiming : 0) | (v[3] ? kVolume : 0), volumeOf);
            }
            break;
        }
        case Tool::cut: rearrange(toolResult, toolOriginal, toolArea, 1 << v[2], v[0], v[3], (uint32_t)v[1], (Hold)v[4]); break;
        case Tool::ghosts: ghosts(toolResult, toolOriginal, toolArea, v[0], v[2], v[3], (uint32_t)v[1], volumeOf); break;
        case Tool::slices:
            PatternTools::slices(toolResult, toolOriginal, toolArea, v[0], (uint32_t)v[1], (Choice)v[2], (Hold)v[3], slicesOf);
            if (v[0] == 100 && memcmp(&toolResult, &toolOriginal, sizeof(Pattern)) == 0)
            {
                mtPopups.show(0, "No slices to change here", "For Slice and Beat Slice instruments");
            }
            break;
        case Tool::conditions: PatternTools::conditions(toolResult, toolOriginal, toolArea, v[0], (uint32_t)v[1], v[2], v[3]); break;
        case Tool::snapshots:
        case Tool::clips:
        {
            const bool clip = tool == Tool::clips;
            if (v[0] == 0)
                break;
            Area held;
            Pattern& other = *newFileManager.getSecondScratchPattern();
            if (!PatternStore::has(clip ? PatternStore::Shelf::clips : PatternStore::Shelf::snapshots, v[0] - 1))
                break; // the label says so
            if (!PatternStore::get(clip ? PatternStore::Shelf::clips : PatternStore::Shelf::snapshots, v[0] - 1, other, held))
                mtPopups.show(0, clip ? "This clip can't be read" : "This snapshot can't be read");
            else if (!clip)
                bringBack(toolResult, toolOriginal, other, snapshotArea());
            else if (paste(toolResult, toolOriginal, other, held, toolArea, v[2] != 0) == 0)
                mtPopups.show(0, "This clip is for other tracks", held.firstTrack < kSampleTracks ? "Go to tracks 1 to 8" : "Go to tracks 9 to 16");
            break;
        }
        case Tool::ratchets: PatternTools::ratchets(toolResult, toolOriginal, toolArea, v[0], (uint32_t)v[1], v[2], v[3]); break;
        case Tool::morph:
        {
            const Pattern* other = v[0] > 0 && v[1] != toolPattern ? newFileManager.readPatternForTools((uint8_t)v[1]) : nullptr;
            if (other != nullptr)
            {
                PatternTools::morph(toolResult, toolOriginal, *other, toolArea, v[0], 1 << v[3], v[4] != 0, (uint32_t)v[2]);
            }
            else if (v[0] > 0)
            {
                mtPopups.show(0, v[1] == toolPattern ? "That is this pattern" : "That pattern is empty", "Turn With to another one");
            }
            break;
        }
        default: break;
    }
    sequencer.replacePattern(&toolResult, firstReplaced(tool), lastReplaced(tool));
    newFileManager.setActualPatternStructChanged();
    refreshPattern();
}

// A snapshot is for the whole pattern or for the selection; a clip may reach over the tracks after the cursor's
PatternTools::Area cPatternEditor::snapshotArea() const
{
    if (toolValue[2] != 0)
        return toolArea;
    return { 0, kAllTracks - 1, 0, sequencer.getActualPattern()->track[0].length };
}
uint8_t cPatternEditor::firstReplaced(Tool which) const { return which == Tool::snapshots ? 0 : toolArea.firstTrack; }
uint8_t cPatternEditor::lastReplaced(Tool which) const { return which == Tool::snapshots || which == Tool::clips ? kAllTracks - 1 : toolArea.lastTrack; }

// Snapshots: the whole pattern as it was before this tool. Clips: the selection. Into the chosen place, or else a free one
void cPatternEditor::storeToolPattern()
{
    const bool clip = tool == Tool::clips;
    const auto shelf = clip ? PatternStore::Shelf::clips : PatternStore::Shelf::snapshots;
    const int slot = toolValue[0] > 0 ? toolValue[0] - 1 : PatternStore::firstEmpty(shelf);
    if (slot < 0)
    {
        mtPopups.show(0, "All eight places are used", "Turn to the one to replace");
        return;
    }
    const Pattern& now = original(toolTouched);
    const PatternTools::Area whole = { 0, kAllTracks - 1, 0, now.track[0].length };
    const bool saved = PatternStore::put(shelf, slot, now, clip ? toolArea : whole);
    if (saved && !clip)
    {
        newFileManager.setProjectStructChanged(); // it goes into the project with the next save
    }
    static char text[24];
    snprintf(text, sizeof(text), "%s %d kept", clip ? "Clip" : "Snapshot", slot + 1);
    mtPopups.show(0, saved ? text : "Not kept: SD card", saved ? (clip ? "For all projects" : "With this project") : nullptr);
    if (toolTouched && toolValue[0] > 0)
    {
        applyTool();
    }
    showToolLabels();
}

// The groove of the selected notes as they were before this tool: into the chosen place of your own, or else a free one
void cPatternEditor::takeToolGroove()
{
    PatternTools::Groove groove;
    if (PatternTools::takeGroove(groove, original(toolTouched), toolArea, volumeOf) < 2)
    {
        mtPopups.show(0, "Too few notes for a groove", "Select a track or steps with notes");
        return;
    }
    const int slot = grooveSlot(toolValue[0]);
    if (slot < 0)
    {
        mtPopups.show(0, "All four places are used", "Turn Groove to the one to replace");
        return;
    }
    const bool saved = GrooveStore::put(slot, groove);
    toolValue[0] = (int16_t)(kMine + slot);
    toolPlace = 0;
    static char text[2][24];
    snprintf(text[0], sizeof(text[0]), "Groove kept as Mine %d", slot + 1);
    snprintf(text[1], sizeof(text[1]), "%s", saved ? "For all projects" : "Not saved: SD card");
    mtPopups.show(0, text[0], text[1]);
    if (toolTouched)
    {
        applyTool();
    }
    showToolLabels();
}

// keep = false: as it was before the tool was opened
void cPatternEditor::endTools(bool keep)
{
    const Tool was = tool;
    tool = Tool::none;
    if (was <= Tool::menu || !toolTouched || toolPattern != mtProject.values.actualPattern)
    {
        return;
    }
    toolTouched = false;
    if (!keep)
    {
        sequencer.replacePattern(&original(true), firstReplaced(was), lastReplaced(was));
        newFileManager.dropPatternUndoRevision();
        newFileManager.setActualPatternStructChanged();
    }
    else if (was == Tool::length && Sequencer::hasTrackLengths(sequencer.getActualPattern()) && !Sequencer::hasTrackLengths(&original(true)))
    {
        mtPopups.show(0, "Older and Polyend firmware", "play all tracks at track 1's length");
    }
}

void cPatternEditor::closeTools(bool keep)
{
    const bool toMenu = tool > Tool::menu;
    endTools(keep);
    if (toMenu) // back to the choice of tools, for the same selection
    {
        tool = Tool::menu;
        refreshPattern();
        showToolLabels();
        return;
    }
    start(0);
}

void cPatternEditor::updateTools()
{
    if (isToolOpen() && toolPattern != mtProject.values.actualPattern)
    {
        const bool changed = tool > Tool::menu && toolTouched;
        endTools(true);
        start(0);
        if (changed)
        {
            mtPopups.show(0, "Another pattern plays now", "The changes are kept");
        }
    }
}

void cPatternEditor::showToolLabels()
{
    static char empty[] = "";
    for (int i = 0; i < 8; i++)
    {
        const char* name = empty;
        const char* value = empty;
        if (tool == Tool::menu)
        {
            const int which = i + toolPage * kFirstPage;
            const bool there = i < kFirstPage && which < kTools;
            name = there ? kToolNames[which][0] : i == 6 ? "More" : i == 7 ? "Back" : empty;
            value = there ? kToolNames[which][1] : i == 6 ? kPageNames[toolPage] : empty;
        }
        else if (i >= 6)
        {
            name = i == 6 ? "Revert" : "Keep";
        }
        else if (kSettings[(int)tool][i].kind != Kind::none)
        {
            const int v = toolValue[i];
            char* text = toolText[i];
            constexpr size_t size = sizeof(toolText[0]);
            name = kSettings[(int)tool][i].name;
            value = text;
            switch (kSettings[(int)tool][i].kind)
            {
                case Kind::steps: snprintf(text, size, "%+d step%s", v, v == 1 || v == -1 ? "" : "s"); break;
                case Kind::time: snprintf(text, size, "%+d/48", v); break;
                case Kind::percent: snprintf(text, size, "%d %%", v); break;
                case Kind::take: snprintf(text, size, "%d", v); break;
                case Kind::onOff: snprintf(text, size, "%s", v ? "On" : "Off"); break;
                case Kind::locked: snprintf(text, size, "%s", v ? "Locked" : "Free"); break;
                case Kind::moves: snprintf(text, size, "%s", kMoves[v]); break;
                case Kind::fade: snprintf(text, size, "%s", kFades[v]); break;
                case Kind::choice: snprintf(text, size, "%s", kChoices[v]); break;
                case Kind::where: snprintf(text, size, "%s", kWheres[v]); break;
                case Kind::condition: snprintf(text, size, "%s", PatternTools::kConditionNames[v]); break;
                case Kind::tracks: snprintf(text, size, "%s", v ? "Selected" : "All"); break;
                case Kind::slot:
                    if (v == 0)
                        snprintf(text, size, "Now");
                    else
                        snprintf(text, size, "%d%s", v, PatternStore::has(tool == Tool::clips ? PatternStore::Shelf::clips : PatternStore::Shelf::snapshots, v - 1) ? "" : " empty");
                    break;
                case Kind::store:
                {
                    const int to = toolValue[0] > 0 ? toolValue[0] : 1 + PatternStore::firstEmpty(tool == Tool::clips ? PatternStore::Shelf::clips : PatternStore::Shelf::snapshots);
                    if (to == 0)
                        snprintf(text, size, "All used");
                    else
                        snprintf(text, size, "As %d", to);
                    break;
                }
                case Kind::most: snprintf(text, size, "%s hits", PatternTools::kRatchetNames[v]); break;
                case Kind::groove:
                {
                    PatternTools::Groove unused;
                    if (v < kFromBreak)
                        snprintf(text, size, "%s", PatternTools::kGrooveNames[v]);
                    else if (v == kFromBreak)
                        snprintf(text, size, "%s", chosenGroove(v, unused) ? "Break Lab" : "Break Lab -");
                    else
                        snprintf(text, size, "Mine %d%s", v - kMine + 1, chosenGroove(v, unused) ? "" : " -");
                    break;
                }
                case Kind::get:
                    if (grooveSlot(toolValue[0]) < 0)
                        snprintf(text, size, "All used");
                    else
                        snprintf(text, size, "To Mine %d", grooveSlot(toolValue[0]) + 1);
                    break;
                case Kind::block: snprintf(text, size, "%d step%s", 1 << v, v ? "s" : ""); break;
                case Kind::hold: snprintf(text, size, "%s", kHolds[v]); break;
                case Kind::ticks: snprintf(text, size, "0-%d/48", v); break;
                case Kind::pattern: snprintf(text, size, "Pattern %d", v); break;
                case Kind::together: snprintf(text, size, "%s", v ? "Together" : "Each"); break;
                case Kind::rate: snprintf(text, size, "%s", PatternTools::kRateNames[v]); break;
                case Kind::length:
                    if (v > sequencer.getActualPattern()->track[0].length)
                    {
                        snprintf(text, size, "Pattern");
                    }
                    else
                    {
                        snprintf(text, size, "%d", v);
                    }
                    break;
                default: break;
            }
        }
        const bool used = name[0] != 0;
        display.setControlText(label[i], name);
        display.setControlText2(label[i], value);
        display.setControlColors(label[i], display.getTheme().activeLabelsColors);
        display.setControlData(label[i], &labelDataGreen);
        display.setControlValue(label[i], 1);
        display.setControlStyle(label[i],
                                controlStyleCenterX | controlStyleCenterY | controlStyleFont3 | controlStyleShow |
                                  (used && display.getTheme().patternEditorBottomButtonsLines ? controlStyleSpecialFx : 0));
        display.setControlStyle2(label[i], controlStyleCenterX | controlStyleCenterY | (tool == Tool::menu ? controlStyleFont3 : controlStyleFont2));
        display.refreshControl(label[i]);
    }
    selectedPlace = tool == Tool::menu ? -1 : (int8_t)toolPlace;
    activateLabelsBorder();
    display.synchronizeRefresh();
}

#endif // TW_PATTERN_TOOLS
