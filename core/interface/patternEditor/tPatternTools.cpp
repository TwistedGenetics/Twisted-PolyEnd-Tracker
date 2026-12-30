// Twisted: Pattern editor > More > Pattern Tools (TG-069 to 072, 075 to 077, 080). What the tools do to a pattern is in
// core/source/PatternTools.cpp; this is the screen and its buttons.
#include "patternEditor/patternEditor.h"

#if TW_PATTERN_TOOLS

#include "core/interfacePopups.h"
#include "fileManager.h"
#include "mtSequencer.h"
#include "mtStructs.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>

static cPatternEditor* PTE = &patternEditor;
extern strMtProject mtProject;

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
enum class Kind : uint8_t { none, steps, time, percent, take, onOff, locked, moves, rate, fade, length };
struct Setting
{
    const char* name;
    Kind kind;
    int16_t start;
};
const Setting kSettings[8][6] = {
    {}, // no tool
    {}, // the menu
    { { "Rotate by", Kind::steps, 0 }, { "What", Kind::moves, 0 } },
    { { "Later by", Kind::time, 0 } },
    { { "Amount", Kind::percent, 0 }, { "Timing", Kind::onOff, 1 }, { "Volume", Kind::onOff, 1 }, { "Take", Kind::take, 1 } },
    { { "Intensity", Kind::percent, 0 }, { "Take", Kind::take, 1 }, { "Notes", Kind::locked, 0 }, { "Rhythm", Kind::locked, 0 }, { "Volume", Kind::locked, 0 }, { "Effects", Kind::locked, 0 } },
    { { "From", Kind::rate, 2 }, { "To", Kind::rate, 5 }, { "Volume", Kind::fade, 0 } },
    { { "Length", Kind::length, 0 } },
};
const char* const kToolNames[6][2] = { { "Rotate", "" }, { "Shift", "Time" }, { "Humanise", "" }, { "Mutate", "" }, { "Roll", "" }, { "Track", "Length" } };
const char* const kMoves[3] = { "All", "Notes", "Effects" };
const char* const kFades[3] = { "Flat", "Rising", "Falling" };

int volumeOf(uint8_t instrument) { return sequencer.getInstrumentVolume(instrument); }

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
    toolPlace = 0;
    toolTouched = false;
    toolPattern = (uint8_t)mtProject.values.actualPattern;

    // The selection, or else the whole track
    const bool selected = trackerPattern.selectState == 2;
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
    showToolLabels();
}

void cPatternEditor::toolButton(uint8_t place)
{
    if (tool == Tool::menu)
    {
        if (place < 6)
        {
            openTool((Tool)((int)Tool::rotate + place));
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
    toolPlace = place;
    if (kind == Kind::onOff || kind == Kind::locked)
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
    if (place >= 0 && place < 6 && kSettings[(int)tool][place].kind != Kind::none)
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
        case Kind::moves:
        case Kind::fade:
            high = 2;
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
        default: break;
    }
    sequencer.replacePattern(&toolResult, toolArea.firstTrack, toolArea.lastTrack);
    newFileManager.setActualPatternStructChanged();
    refreshPattern();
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
        sequencer.replacePattern(&original(true), toolArea.firstTrack, toolArea.lastTrack);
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
            name = i < 6 ? kToolNames[i][0] : i == 7 ? "Back" : empty;
            value = i < 6 ? kToolNames[i][1] : empty;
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
