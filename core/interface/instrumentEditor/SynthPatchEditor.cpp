#include "ProjectSoundsService.h"
#include "instrumentEditor/instrumentEditor.h"

#if GUI_HANDLE_SYNTH

#include "PolySynth/Patch.h"

#include "core/interfacePopups.h"
#include "fileManager.h"

#include "interruptsControl.h"
#include "util_math.h"
#include "util_string.h"

#include "mtAudioEngine.h"
#include "engines/CraftyTables.h"
#include "engines/CraftyUser.h"
#include "PresetStep.h"
#include "engines/Favourites.h"
#include "TwistedCrash.h"
#include "Platform.h"
#include "Tracker.h"
#include "instrumentEditor/CraftyLibraryUi.h"
#include "ModRoutes.h"
#include "cr_section_macros.h"

#include <algorithm>

#include <cmath>

const char* const OffOnNames[] = { "Off", "On" };
static const int synthModelListImages[Synth::kSynthTypes.size()] = {
    enDisplayBitmaps::kBitmapACD,  enDisplayBitmaps::kBitmapFAT,  enDisplayBitmaps::kBitmapVAP,
    enDisplayBitmaps::kBitmapWTFM, enDisplayBitmaps::kBitmapPERC, enDisplayBitmaps::kBitmapDIRT, enDisplayBitmaps::kBitmapCHIP,
    enDisplayBitmaps::kBitmapREESE, enDisplayBitmaps::kBitmapCRAFTY,
    enDisplayBitmaps::kBitmapSUB, enDisplayBitmaps::kBitmapJUNO, enDisplayBitmaps::kBitmapDX7,
    enDisplayBitmaps::kBitmapSUB // Twisted (Phase 2): SUB2 shows SUB's picture
};

static cInstrumentEditor* IE = &instrumentEditor;

// Twisted: the value lists (a CRAFTY preset list is 192 names and more) in external RAM instead of the heap,
// which is small and was running out (the firmware stops dead when it does)
constexpr int kTwListMax = 1024;
__NOINIT(EXTERNAL_RAM) static char twListText[kTwListMax * 24]; // kMaxSynthListStringLen
__NOINIT(EXTERNAL_RAM) static char* twListNames[kTwListMax];

static void functSynthActionButtons(uint8_t button);
static void functSynthPatchSaveAsKeyboardActionButtons(uint8_t button);
static void functSynthMacroNameKeyboardActionButtons(uint8_t button);

static void functSynthPatchEditEncoder(int16_t value);
static void functSynthPatchEditUp();
static void functSynthPatchEditDown();
static void functSynthPatchEditLeft();
static void functSynthPatchEditRight();

static void functSynthPatchEditMiniMiddle(uint8_t state);
static void functSynthPatchEditPads(uint8_t pad, uint8_t state, int16_t);

static void functSynthPatchEditInsert();
static void functSynthPatchEditDelete();

static void functSynthPatchKeyboardCancel();
static void functSynthPatchSaveAsKeyboardConfirm();
static void functSynthMacroNameKeyboardConfirm();

static void functSynthSave();
static void functSynthSaveAs();
static void functSynthBack();
static void functSynthInit();
static void functSynthRandom();
static void functSynthRandom() // Twisted: a new random patch every press
{
    if (IE->keyboardManager.getState())
        return;
#ifndef TRACKER_MINI
    // Twisted (Phase 2, TWP-F03): on a CRAFTY part, the Mutate page (its Random is the classic one)
    if (twCraftyOpenMutate([]() { IE->setSynthPatchEditorScreenFunct(); }))
        return;
#endif
    if (IE->buttons->isButtonPressed(interfaceButtonShift))
        IE->twMutate(); // TG-103
    else
        IE->randomizeCurrentPatch();
    IE->showSynthPatchEditorScreen();
}

static void functSynthInitConfirm();
static void functSynthInitCancel();

static bool shiftWithPatch() // the buttons mean something else: not on the keyboard
{
    return !IE->keyboardManager.getState() && IE->mode == mtInstEditModeSynthPatchEdit && IE->buttons->isButtonPressed(interfaceButtonShift);
}

static void functSynthPatchShift(uint8_t state)
{
    if ((state != buttonPress && state != buttonRelease) || IE->mode != mtInstEditModeSynthPatchEdit || IE->keyboardManager.getState())
    {
        return;
    }
    if (mtPopups.isNoteKeyboardPopupActive()) // as on the synth's first screen
    {
        mtPopups.toggleNoteKeyboardPopup(state == buttonPress ? InterfacePopups::noteKeyboardOption::kShowEditButtons
                                                              : InterfacePopups::noteKeyboardOption::kForceShow);
    }
    IE->twShiftLabels(state == buttonPress);
}

void cInstrumentEditor::cleanPatchEditorResources()
{
    // The section grid and the parameter list are only hidden when the editor is left,
    // and a hidden control is still redrawn while it waits in the refresh queue. Both
    // skip their texts when these pointers are null.
    imgGridData.textList = nullptr;
    paramsListData.params = nullptr;
    paramsListData.values = nullptr;

    if (sectionNamesBufor != nullptr)
    {
        delete[] sectionNamesBufor;
        sectionNamesBufor = nullptr;
    }

    if (sectionNamesGridBuff != nullptr)
    {
        delete[] sectionNamesGridBuff;
        sectionNamesGridBuff = nullptr;
    }

    if (sectionNamesList != nullptr)
    {
        delete[] sectionNamesList;
        sectionNamesList = nullptr;
    }

    if (sectionIds != nullptr)
    {
        delete[] sectionIds;
        sectionIds = nullptr;
    }

    if (paramListTextBuff != nullptr)
    {
        delete[] paramListTextBuff;
        paramListTextBuff = nullptr;
    }

    if (paramListNames != nullptr)
    {
        delete[] paramListNames;
        paramListNames = nullptr;
    }

    if (paramListValues != nullptr)
    {
        delete[] paramListValues;
        paramListValues = nullptr;
    }

    if (sectionParamsIds != nullptr)
    {
        delete[] sectionParamsIds;
        sectionParamsIds = nullptr;
    }

    if (paramValueListTextBuff != nullptr)
    {
        paramValueListTextBuff = nullptr; // Twisted: a fixed buffer (twListText)
        paramValueListTextBuff = nullptr;
    }

    if (paramValueListNames != nullptr)
    {
        paramValueListNames = nullptr;
        paramValueListNames = nullptr;
    }
}

void cInstrumentEditor::setSynthPatchEditorScreenFunct()
{
    twMorphing = false;
    ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    ip->clearAllPots();

    for (uint8_t i = interfaceButton4; i <= interfaceButton6; i++)
    {
        ip->setButtonObj(i, buttonPress, functSynthActionButtons);
    }

    ip->setButtonObj(interfaceButton0, buttonPress, functSynthSave);
    ip->setButtonObj(interfaceButton1, buttonPress, functSynthSaveAs);
    ip->setButtonObj(interfaceButton2, buttonPress, functSynthInit);
    ip->setButtonObj(interfaceButton3, buttonPress, functSynthRandom);
    ip->setButtonObj(interfaceButton7, buttonPress, functSynthBack);

    ip->setPotObj(interfacePot0, functSynthPatchEditEncoder);

    ip->setButtonObj(interfaceButtonLeft, buttonPress, functSynthPatchEditLeft);
    ip->setButtonObj(interfaceButtonRight, buttonPress, functSynthPatchEditRight);
    ip->setButtonObj(interfaceButtonUp, buttonPress, functSynthPatchEditUp);
    ip->setButtonObj(interfaceButtonDown, buttonPress, functSynthPatchEditDown);

    ip->setButtonObj(interfaceButtonDelete, buttonPress, functSynthPatchEditDelete);
    ip->setButtonObj(interfaceButtonInsert, buttonPress, functSynthPatchEditInsert);
    ip->setButtonObj(interfaceButtonShift, functSynthPatchShift);

    ip->setButtonObj(interfaceButtonMiniMiddle, functSynthPatchEditMiniMiddle);

    ip->setPadsGlobal(functSynthPatchEditPads);
}

void cInstrumentEditor::setSynthPatchSaveAsKeyboardFunctions()
{
    ip->clearButtonsRange(interfaceButton0, interfaceButton7);

    for (uint8_t i = interfaceButton0; i <= interfaceButton7; i++)
    {
        ip->setButtonObj(i, buttonPress, functSynthPatchSaveAsKeyboardActionButtons);
    }
}

void cInstrumentEditor::setSynthMacroNameKeyboardFunctions()
{
    ip->clearButtonsRange(interfaceButton0, interfaceButton7);

    for (uint8_t i = interfaceButton0; i <= interfaceButton7; i++)
    {
        ip->setButtonObj(i, buttonPress, functSynthMacroNameKeyboardActionButtons);
    }
}

void cInstrumentEditor::setSynthPatchInitPopupFunct()
{
    ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    ip->blockAllInputsExcept(interfaceButton6, interfaceButton7);

    ip->setButtonObj(interfaceButton6, buttonPress, functSynthInitCancel);
    ip->setButtonObj(interfaceButton7, buttonPress, functSynthInitConfirm);
}

static void functSynthPatchEditEncoder(int16_t value)
{
    if (IE->keyboardManager.getState())
    {
#ifdef TRACKER_MINI
        IE->keyboardManager.confirmKey();
#endif
        return;
    }

    if (IE->twMorphTurn(value))
        return;
    IE->changeSynthPatchEditorValue(value, IE->kEncoder);
}

static void functSynthPatchEditUp()
{
    if (IE->keyboardManager.getState())
    {
        IE->keyboardManager.makeMove('w');
        return;
    }
    if (IE->twMorphTurn(5))
        return;

    if (IE->selectedPlace[mtInstEditModeSynthPatchEdit] == 0)
    {
        IE->gridChangeSelection(0);
        return;
    }

    IE->changeSynthPatchEditorValue(1);
}

static void functSynthPatchEditDown()
{
    if (IE->keyboardManager.getState())
    {
        IE->keyboardManager.makeMove('s');
        return;
    }
    if (IE->twMorphTurn(-5))
        return;

    if (IE->selectedPlace[mtInstEditModeSynthPatchEdit] == 0)
    {
        IE->gridChangeSelection(2);
        return;
    }

    IE->changeSynthPatchEditorValue(-1);
}

static void functSynthPatchEditLeft()
{
    if (IE->keyboardManager.getState())
    {
        IE->keyboardManager.makeMove('a');
        return;
    }
    IE->twMorphing = false;
    if (shiftWithPatch())
    {
        IE->twStepPreset(-1);
        return;
    }

    if (IE->selectedPlace[mtInstEditModeSynthPatchEdit] == 0)
    {
        IE->gridChangeSelection(3);
    }
    else if (IE->selectedPlace[mtInstEditModeSynthPatchEdit] == 1)
    {
#ifdef TRACKER_MINI
        IE->gridChangeSelection(-1);
        IE->selectedPlace[mtInstEditModeSynthPatchEdit] = 0;
        display.setControlHide(IE->frameControl);
        display.refreshControl(IE->frameControl);
        display.synchronizeRefresh();
#endif
    }
}

static void functSynthPatchEditRight()
{
    if (IE->keyboardManager.getState())
    {
        IE->keyboardManager.makeMove('d');
        return;
    }
    IE->twMorphing = false;
    if (shiftWithPatch())
    {
        IE->twStepPreset(1);
        return;
    }

    if (IE->selectedPlace[mtInstEditModeSynthPatchEdit] == 0 &&
        IE->imgGridData.selection % IE->kGridColumnsCount != IE->kGridColumnsCount - 1)
    {
        IE->gridChangeSelection(1);
    }
    else
    {
        IE->selectedPlace[mtInstEditModeSynthPatchEdit] = 1;
        IE->activateLabelsBorder();
        IE->gridChangeSelection(4);
        display.synchronizeRefresh();
    }
}

static void functSynthPatchEditMiniMiddle(uint8_t state)
{
    if (mtPopups.getStepPopupState() != enumStepPopups::stepPopupNone)
    {
        return;
    }

    if (IE->keyboardManager.getState())
    {
        if (state == buttonPress)
        {
            IE->keyboardManager.confirmKey();
        }
        return;
    }

    if (state == buttonPress && IE->selectedPlace[mtInstEditModeSynthPatchEdit] == 0)
    {
        IE->setSection(IE->imgGridData.selection);
    }
    else if (IE->selectedPlace[mtInstEditModeSynthPatchEdit] == 1)
    {
        IE->synthCommonPreviewButtonFunct(state);
    }
}

static void functSynthPatchEditPads(uint8_t pad, uint8_t state, int16_t)
{
    if (IE->keyboardManager.getState())
    {
        IE->keyboardManager.onPadChange(pad, state);
        return;
    }

    if (state != buttonPress && state != buttonRelease)
    {
        return;
    }

    IE->twFlushSaved();
    uint8_t padForSeq = pad;

#ifndef TRACKER_MINI
    if (IE->mode == mtInstEditModeSynthPatchEdit)
    {
        if (pad % 12 < 4)
        {
            int padToSection = (pad % 12) + 4 * (pad / 12);
            IE->setSection(padToSection);
            IE->lightUpPadBoard();
            return;
        }
        padForSeq = clamp<int>(IE->convertPadForEditPatchScreen(pad), 0, 47);
    }
#endif
    IE->playSynthNoteByPad(padForSeq, state, pad);
}

static void functSynthPatchEditInsert()
{
    if (IE->keyboardManager.getState())
    {
        IE->keyboardManager.confirmKey();
        return;
    }
    // Twisted (TG-156): on a wavetable or preset, Insert makes a favourite, or no longer. With Shift the wheel then stops
    // only at favourites
    if (IE->buttons->isButtonPressed(interfaceButtonShift))
    {
        IE->twPresetFilter();
    }
    else if (!IE->twTableFavourite())
    {
        IE->twPresetFavourite();
    }
}

static void functSynthPatchEditDelete()
{
    if (IE->keyboardManager.getState())
    {
        IE->keyboardManager.makeBackspace();
        return;
    }

    IE->setSynthPatchParamDefault();
}

static void functSynthPatchSaveAsKeyboardActionButtons(uint8_t button)
{
    if (!IE->keyboardManager.getState())
    {
        return;
    }

    switch (button)
    {
        case interfaceButton0: IE->keyboardManager.confirmKey(); break;
        case interfaceButton1: IE->keyboardManager.setRandomName(); break;
        case interfaceButton6: functSynthPatchKeyboardCancel(); break;
        case interfaceButton7: functSynthPatchSaveAsKeyboardConfirm(); break;
        default: break;
    }
}

static void functSynthMacroNameKeyboardActionButtons(uint8_t button)
{
    if (!IE->keyboardManager.getState())
    {
        return;
    }

    switch (button)
    {
        case interfaceButton0: IE->keyboardManager.confirmKey(); break;
        case interfaceButton1: IE->keyboardManager.setRandomName(); break;
        case interfaceButton6: functSynthPatchKeyboardCancel(); break;
        case interfaceButton7: functSynthMacroNameKeyboardConfirm(); break;
        default: break;
    }
}

static void functSynthPatchKeyboardCancel()
{
    IE->keyboardManager.deactivateKeyboard();
    IE->showSynthPatchEditorScreen();
    IE->setSynthPatchEditorScreenFunct();
    IE->lightUpPadBoard();
}

static void functSynthPatchSaveAsKeyboardConfirm()
{
    int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;

    auto result = IE->getSynth()->savePatch(syntPartIdx, IE->keyboardManager.getName());
    if (result && project_sounds_service::projectOnly(syntPartIdx)) // TG-177
        mtPopups.show(0, "Patch saved", "Its first sound is only in this project");
    else
        mtPopups.show(0, result ? "Patch saved" : "Error saving patch");

    polystrncpy(mtProject.values.synthPart[syntPartIdx].patchName,
                IE->getSynth()->getPatchName(syntPartIdx).c_str(),
                sizeof(SynthPartSettings::patchName));

    newFileManager.setProjectStructChanged();

    functSynthPatchKeyboardCancel();
}

static void functSynthMacroNameKeyboardConfirm()
{
    int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    auto& patch = IE->getSynth()->getPatch(syntPartIdx);
    const auto& metadata = patch.getMetadata();

    int macroIdx = IE->sectionIds[IE->sectionListPos];
    if (macroIdx >= 0 && macroIdx < std::ssize(metadata.macros))
    {
        DISABLE_AUDIO_INTERRUPTS();

        patch.setMacroDisplayName(macroIdx, IE->keyboardManager.getName());
        IE->getSynth()->setPatchDirty(syntPartIdx);

        ENABLE_AUDIO_INTERRUPTS();
    }

    functSynthPatchKeyboardCancel();
}

static void functSynthActionButtons(uint8_t button)
{
    if (IE->mode != mtInstEditModeSynthPatchEdit)
    {
        return;
    }

    if (button == 5 && shiftWithPatch())
    {
        IE->twToggleMatrix(); // TG-114
        return;
    }
    if (button == 5 && IE->paramValueMode == cInstrumentEditor::kNone)
    {
        IE->changeSynthMacroName();
        return;
    }

    switch (button)
    {
        case 4:
        case 6:
        {
            if (IE->selectedPlace[mtInstEditModeSynthPatchEdit] != 1)
            {
                IE->selectedPlace[mtInstEditModeSynthPatchEdit] = 1;
                return;
            }

            IE->changeSynthPatchEditorValue(button == 4 ? 1 : -1);
            break;
        }
        case 5:
        {
            IE->selectedPlace[mtInstEditModeSynthPatchEdit] = 1;
            IE->activateLabelsBorder();
            IE->gridChangeSelection(4);
            display.synchronizeRefresh();
            return;
        }
        default: break;
    }
}

static void functSynthSave()
{
    IE->twFlushSaved();
    if (shiftWithPatch())
    {
        IE->twCompare(true);
        return;
    }
    uint8_t syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;

    auto result = IE->getSynth()->savePatch(syntPartIdx);

    if (result && project_sounds_service::projectOnly(syntPartIdx)) // TG-177
        mtPopups.show(0, "Patch saved", "Its first sound is only in this project");
    else
        mtPopups.show(0, result ? "Patch saved" : "Error saving patch");
}

static void functSynthSaveAs()
{
    IE->twFlushSaved();
    if (shiftWithPatch())
    {
        IE->twMorphStart();
        return;
    }
    uint8_t syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;

    char textBuffer[sizeof(SynthPartSettings::patchName) + 1];
    polystrncpy(textBuffer, IE->getSynth()->getPatchName(syntPartIdx).c_str(), sizeof(textBuffer));

    IE->keyboardManager.fillName(textBuffer);
    IE->keyboardManager.activateKeyboard(PROJECT_NAME_SIZE - 1);

    sequencer.stopManualNotes();
    IE->titleBar->setTitle("Edit Patch Name");
    IE->setSynthPatchSaveAsKeyboardFunctions();
    IE->showSaveAsKeyboard();
}

static void functSynthInit()
{
    if (shiftWithPatch())
    {
        IE->twFlushSaved();
        IE->twCompare(false);
        return;
    }
    IE->showSynthPatchInitPopup();
    IE->setSynthPatchInitPopupFunct();
}

static void functSynthInitConfirm()
{
    IE->initCurrentPatch();
    functSynthInitCancel();
}

static void functSynthInitCancel()
{
    IE->ip->unblockAllInputs();
    mtPopups.hideInfoPopup();
    IE->showSynthPatchEditorScreen();
    IE->setSynthPatchEditorScreenFunct();
}

static void functSynthBack()
{
    IE->twFlushSaved();
    sequencer.stopManualNotes();
    IE->mode = mtInstEditModeSynth;
    IE->start(0);
    IE->cleanPatchEditorResources();
}

// Twisted: the Preset (DX7: Voice) list also lists the patches you saved for this model, after a "> ".
bool cInstrumentEditor::twIsPresetParam(int paramIdx)
{
    int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    const auto& metadata = getSynth()->getPatch(syntPartIdx).getMetadata();
    if (paramIdx < 0 || paramIdx >= std::ssize(metadata.params))
        return false;
    for (int i = 0; i < std::ssize(metadata.params); i++) // the first named parameter
    {
        const auto& p = metadata.params[i];
        if (p.displayName.empty())
            continue;
        return i == paramIdx && p.isEnum && p.minValue == 0 &&
               (p.displayName == "Preset" || p.displayName == "PRESET" || p.displayName == "Voice");
    }
    return false;
}

uint32_t cInstrumentEditor::twNowMs() const
{
    return Tracker::getInstance()->getPlatform()->getTimer()->millis();
}

// Every pass of the main loop while the instrument screens are open: what waited for a list to rest, and the Status rows.
void cInstrumentEditor::twUpdate()
{
    const uint32_t ms = twNowMs();
#ifndef TRACKER_MINI
    twCraftyLibraryUpdate(ms);
#endif
    if (twPatchRest.due(ms) && mode == mtInstEditModeSynth)
    {
        twLoadHighlighted();
    }
    if (twSavedRest.due(ms) && mode == mtInstEditModeSynthPatchEdit && twSavedBase >= 0)
    {
        twLoadSavedFromList(paramValueListPos - twSavedBase);
    }
    twWarnLost();
    if (mode != mtInstEditModeSynthPatchEdit || paramListValues == nullptr || keyboardManager.getState() || isMacroSelected() ||
        ms - twStatusMs < 200)
    {
        return;
    }
    twStatusMs = ms;
    const bool wave = twWaveChanged();
    if (twTableTexts() || wave)
    {
        display.refreshControl(paramsListControl);
        display.synchronizeRefresh();
    }
}

void cInstrumentEditor::twFlushSaved()
{
    if (twSavedRest.now() && twSavedBase >= 0)
    {
        twLoadSavedFromList(paramValueListPos - twSavedBase);
    }
}

// Twisted (TG-111): is this row one of the wavetable browser's? Its table (0, 1) and the parameter that holds the file
cInstrumentEditor::TableRow cInstrumentEditor::twTableRow(int pos, int& table, int& paramIdx)
{
    if (sectionParamsIds == nullptr || isMacroSelected() || pos < 0 || pos >= kMaxSynthParamStringsCount)
    {
        return TableRow::kNone;
    }
    const int id = sectionParamsIds[pos];
    if ((id == kTableFolderRow || id == kTableFolderRow - 1) && pos + 1 < kMaxSynthParamStringsCount)
    {
        table = kTableFolderRow - id;
        paramIdx = sectionParamsIds[pos + 1];
        return TableRow::kFolder;
    }
    if (id == kTableStatusRow || id == kTableStatusRow - 1)
    {
        table = kTableStatusRow - id;
        paramIdx = sectionParamsIds[pos - 1];
        return TableRow::kStatus;
    }
    if (id >= 0 && pos > 0 &&
        (sectionParamsIds[pos - 1] == kTableFolderRow || sectionParamsIds[pos - 1] == kTableFolderRow - 1))
    {
        table = kTableFolderRow - sectionParamsIds[pos - 1];
        paramIdx = id;
        return TableRow::kFile;
    }
    return TableRow::kNone;
}

bool cInstrumentEditor::twTableTurn(int steps)
{
    int table = 0, paramIdx = 0;
    const TableRow row = twTableRow(paramListPos, table, paramIdx);
    if (row == TableRow::kNone)
    {
        return false;
    }
    const int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    auto& patch = getSynth()->getPatch(syntPartIdx);
    const int cur = static_cast<int>(std::lround(patch.getParamValue(paramIdx).value_or(0)));
    int next = cur;
    bool& favourites = twFavView[table]; // Folder: Off, Favourites (when there are any), then the folders
    if (steps == 0 || row == TableRow::kStatus) // read only
    {
        return true;
    }
    if (row == TableRow::kFile)
    {
        next = favourites ? twisted_tables::stepFavourite(cur, steps) : twisted_tables::stepFile(cur, steps);
    }
    else
    {
        const int firstFavourite = twisted_tables::stepFavourite(0, 1);
        if (cur == 0 && steps > 0 && firstFavourite != 0)
        {
            favourites = steps == 1;
            next = steps == 1 ? firstFavourite : twisted_tables::stepFolder(0, steps - 1);
        }
        else if (favourites)
        {
            favourites = false;
            next = steps < 0 ? 0 : twisted_tables::stepFolder(0, steps);
        }
        else
        {
            next = twisted_tables::stepFolder(cur, steps);
            if (next == 0 && steps == -1 && firstFavourite != 0)
            {
                favourites = true;
                next = firstFavourite;
            }
        }
    }
    if (next != cur)
    {
        DISABLE_AUDIO_INTERRUPTS();
        patch.setParamValue(paramIdx, static_cast<float>(next), polysynth::Patch::ParamChangeSource::kKnob);
        ENABLE_AUDIO_INTERRUPTS();
        getSynth()->setPatchDirty(syntPartIdx);
    }
    showSynthPatchSectionParam();
    showSynthPatchSectionParamValue();
    return true;
}

bool cInstrumentEditor::twTableFavourite()
{
    int table = 0, paramIdx = 0;
    if (twTableRow(paramListPos, table, paramIdx) == TableRow::kNone)
    {
        return false;
    }
    const auto& patch = getSynth()->getPatch(mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX);
    const char* path = twisted_tables::path(static_cast<int>(std::lround(patch.getParamValue(paramIdx).value_or(0))));
    if (path == nullptr)
    {
        return true; // Off
    }
    const bool on = !twisted_favourites::has("table", path);
    switch (twisted_favourites::set(Tracker::getInstance()->getPlatform()->getFileSystem(), "table", path, on))
    {
        case twisted_favourites::Set::kOk: mtPopups.show(0, on ? "Favourite" : "No longer a favourite"); break;
        case twisted_favourites::Set::kFull: mtPopups.show(0, "Favourites are full"); break;
        case twisted_favourites::Set::kNotSaved: mtPopups.show(0, "Card error: not saved"); break;
    }
    showSynthPatchSectionParam();
    showSynthPatchSectionParamValue();
    return true;
}

// A preset's name for the favourites: its engine and its text in the list. (A DX7 voice's text has its bank's number: when the
// banks on the card change, a favourite is lost rather than given to another voice.)
std::string cInstrumentEditor::twPresetKey(int index)
{
    const int part = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    const auto& patch = getSynth()->getPatch(part);
    const auto& metadata = patch.getMetadata();
    std::string name = std::to_string(metadata.instrumentTypeId) + "/";
    if (twSavedBase >= 0 && index >= twSavedBase)
    {
        const size_t saved = static_cast<size_t>(index - twSavedBase);
        return saved < twSavedNames.size() ? name + "> " + twSavedNames[saved] : std::string();
    }
    for (const auto& p : metadata.params)
    {
        if (!p.displayName.empty()) // the first one: the Preset list (twIsPresetParam)
        {
            return name + (p.valueFormatter ? p.valueFormatter(patch, static_cast<float>(index)) : std::to_string(index));
        }
    }
    return std::string();
}

bool cInstrumentEditor::twPresetFavourite()
{
    if (isMacroSelected() || paramValueMode != kList || !twIsPresetParam(sectionParamsIds[paramListPos]))
    {
        return false;
    }
    twFlushSaved();
    const std::string key = twPresetKey(paramValueListPos);
    if (key.empty())
    {
        return false;
    }
    FileSystem* fs = Tracker::getInstance()->getPlatform()->getFileSystem();
    twisted_favourites::load(fs);
    const bool on = !twisted_favourites::has("synth", key.c_str());
    switch (twisted_favourites::set(fs, "synth", key.c_str(), on))
    {
        case twisted_favourites::Set::kOk: mtPopups.show(0, on ? "Favourite" : "No longer a favourite"); break;
        case twisted_favourites::Set::kFull: mtPopups.show(0, "Favourites are full"); break;
        case twisted_favourites::Set::kNotSaved: mtPopups.show(0, "Card error: not saved"); break;
    }
    showSynthPatchSectionParamValue(true); // the list again, with its marks
    return true;
}

void cInstrumentEditor::twPatchTaken()
{
    const int part = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    SynthPartSettings& settings = mtProject.values.synthPart[part];
    engine.refreshSynthInstrumentParams(settings, part);
    polystrncpy(settings.patchName, getSynth()->getPatchName(part).c_str(), sizeof(settings.patchName));
    newFileManager.setProjectStructChanged();
    showSynthPatchEditorScreen();
    twShiftLabels(true); // Shift is still held
}

void cInstrumentEditor::twShiftLabels(bool on)
{
    const bool sure = on && buttons->isButtonPressed(interfaceButtonShift);
    display.setControlText(label[0], sure ? "Keep" : "Save");
    display.setControlText2(label[0], sure ? "As A" : "");
    display.setControlText(label[1], sure ? "Morph" : "Save As");
    display.setControlText2(label[1], sure ? "A to B" : "");
    display.setControlText(label[2], sure ? "A / B" : "Init");
    display.setControlText2(label[2], sure ? "Compare" : "Patch");
    display.setControlText(label[3], sure ? "Mutate" : "Random");
    if (!isMacroSelected())
    {
        display.setControlText(label[5], sure ? (twMatrix ? "Section" : "Matrix") : twMatrix ? "Matrix" : &sectionNamesBufor[kMaxSynthListStringLen * sectionListPos]);
        display.refreshControl(label[5]);
    }
    for (int i : { 0, 1, 2, 3 })
    {
        display.refreshControl(label[i]);
    }
    display.synchronizeRefresh();
}

// Everything that moves something else in one list; the wheel and the arrows change how much. Once more, and the cursor is on
// the same one in its own section, where its destination is (TG-114)
void cInstrumentEditor::twToggleMatrix()
{
    if (isMacroSelected())
    {
        sectionListPos = 0; // a macro has its own list of what it moves
    }
    if (twMatrix)
    {
        const int param = sectionParamsIds[paramListPos];
        twMatrix = false;
        const auto& sections = getSynth()->getPatch(mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX).getMetadata().layoutFlat.sections;
        for (int s = 0; s < std::min<int>(std::ssize(sections), sectionListLen); s++)
            for (int i = 0; i < std::ssize(sections[s].elements); i++)
                if (sections[s].elements[i].id == param && param >= 0)
                {
                    sectionListPos = s;
                    paramListPos = i;
                }
    }
    else
    {
        twMatrix = true;
        paramListPos = 0;
    }
    showSynthPatchSection();
    showSynthPatchSectionParam(true);
    if (twMatrix && paramsListData.length == 0)
    {
        twMatrix = false;
        showSynthPatchSectionParam(true);
        mtPopups.show(0, "Nothing to list in this synth");
    }
    showSynthPatchSectionParamValue(true);
    twShiftLabels(true); // Shift is still held
}

// The rows of the list into the same buffers as a section's. Returns how many
int cInstrumentEditor::twMatrixRows()
{
    const auto& patch = getSynth()->getPatch(mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX);
    twisted_routes::Route routes[twisted_routes::kMost];
    static_assert(twisted_routes::kMost <= kMaxSynthParamStringsCount && sizeof(routes[0].text) <= kMaxSynthListStringLen);
    const int count = twisted_routes::list(patch, routes, twisted_routes::kMost);
    for (int i = 0; i < count; i++)
    {
        sectionParamsIds[i] = routes[i].param;
        paramListNames[i] = &paramListTextBuff[2 * kMaxSynthListStringLen * i];
        paramListValues[i] = paramListNames[i] + kMaxSynthListStringLen;
        polystrncpy(paramListNames[i], routes[i].text, kMaxSynthListStringLen);
        polystrncpy(paramListValues[i], twisted_routes::valueOf(patch, routes[i].param).c_str(), kMaxSynthListStringLen);
    }
    return count;
}

void cInstrumentEditor::twMorphStart()
{
    const int part = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    if (twMorphing)
    {
        twMorphing = false;
        mtPopups.show(0, "Morph off", "The sound stays. Keep As A or Save keeps it");
        return;
    }
    if (!getSynth()->isComparing(part))
    {
        mtPopups.show(0, "Morph needs two sounds", "Shift + Init keeps A. Then change it: that is B");
        return;
    }
    twMorphing = true;
    if (!twMorphTurn(0))
    {
        twMorphing = false;
        mtPopups.show(0, "Card error: not kept");
    }
}

bool cInstrumentEditor::twMorphTurn(int steps)
{
    if (!twMorphing)
    {
        return false;
    }
    const int part = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    SynthPartSettings& settings = mtProject.values.synthPart[part];
    if (!getSynth()->morph(part, settings, steps))
    {
        twMorphing = false;
        return false;
    }
    engine.refreshSynthInstrumentParams(settings, part);
    newFileManager.setProjectStructChanged();
    static char text[24]; // drawn later
    const int now = getSynth()->getMorph(part);
    snprintf(text, sizeof(text), now == 0 ? "Morph: A" : now == 100 ? "Morph: B" : "Morph: %d %% to B", now);
    mtPopups.show(0, text, "Wheel. Shift + Morph, Left or Right ends it");
    showSynthPatchSectionParam();
    showSynthPatchSectionParamValue();
    return true;
}

void cInstrumentEditor::twCompare(bool keep)
{
    twMorphing = false;
    const int part = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    switch (getSynth()->compare(part, mtProject.values.synthPart[part], keep))
    {
        case Synth::Compare::kKept: mtPopups.show(0, "This sound is A now", "Change it: that is B. Shift + Init compares"); return;
        case Synth::Compare::kNotSaved: mtPopups.show(0, "Card error: not kept"); return;
        case Synth::Compare::kNowA: mtPopups.show(0, "A"); break;
        case Synth::Compare::kNowB: mtPopups.show(0, "B"); break;
        case Synth::Compare::kLost: mtPopups.show(0, "The other sound can't be read"); break;
    }
    twSavedSelected = -1;
    twPatchTaken();
}

void cInstrumentEditor::twStepPreset(int way)
{
    const int part = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    twFlushSaved();
    FileSystem* fs = Tracker::getInstance()->getPlatform()->getFileSystem();
    twisted_favourites::load(fs);
    auto& patch = getSynth()->getPatch(part);
    const auto& params = patch.getMetadata().params;
    int preset = -1;
    for (int i = 0; i < std::ssize(params) && preset < 0; i++)
    {
        preset = twIsPresetParam(i) ? i : -1;
    }
    const int built = preset >= 0 ? static_cast<int>(params[preset].maxValue) + 1 : 0;
    std::vector<std::string> saved;
    for (const auto& name : getSynth()->getPatchList(part))
    {
        if (name != Synth::kInitPatchName)
        {
            saved.emplace_back(name);
        }
    }
    const std::string name = getSynth()->getPatchName(part), engineKey = std::to_string(patch.getMetadata().instrumentTypeId) + "/";
    int at = preset >= 0 ? static_cast<int>(std::lround(patch.getParamValue(preset).value_or(0))) : -1;
    if (preset < 0 || twSavedSelected >= 0) // the saved one it plays, by its name
    {
        const auto found = std::ranges::find(saved, name);
        at = found != saved.end() ? built + static_cast<int>(found - saved.begin()) : at;
    }
    const auto textOf = [&](int i) { return params[preset].valueFormatter ? params[preset].valueFormatter(patch, static_cast<float>(i)) : std::to_string(i); };
    const int to = twisted_preset::step(at, way, built + static_cast<int>(saved.size()),
                                        [&](int i)
                                        {
                                            const std::string text = i < built ? textOf(i) : "> " + saved[i - built];
                                            if (twFilter != twisted_preset::kAll)
                                                return twPassesFilter(twFilter, text.c_str(), twisted_favourites::has("synth", (engineKey + text).c_str()));
                                            return i >= built || (text.find("empty") == std::string::npos && text.find("Empty") == std::string::npos &&
                                                                  text.find("EMPTY") == std::string::npos);
                                        });
    if (to == at)
    {
        mtPopups.show(0, built + saved.size() == 0 ? "No presets or saved patches" : way > 0 ? "The last one" : "The first one", twisted_preset::filterText(twFilter));
        return;
    }
    static char text[kMaxFileNameLen + 1]; // drawn later
    if (to >= built)
    {
        if (!getSynth()->loadPatch(part, saved[to - built].c_str()))
        {
            mtPopups.show(0, "Error loading patch");
            return;
        }
        getSynth()->initSynthPartMacrosValues(part, mtProject.values.synthPart[part]);
        snprintf(text, sizeof(text), "%s", saved[to - built].c_str());
        twSavedSelected = preset >= 0 ? to - built : -1;
    }
    else
    {
        snprintf(text, sizeof(text), "%s", textOf(to).c_str());
        DISABLE_AUDIO_INTERRUPTS();
        patch.setParamValue(preset, static_cast<float>(to), polysynth::Patch::ParamChangeSource::kKnob);
        ENABLE_AUDIO_INTERRUPTS();
        twSavedSelected = -1;
    }
    getSynth()->setPatchDirty(part);
    mtPopups.show(0, text);
    twPatchTaken();
}

bool cInstrumentEditor::twPassesFilter(uint8_t filter, const char* text, bool favourite)
{
    if (filter <= twisted_preset::kFavourites)
        return filter == twisted_preset::kAll || favourite;
    const auto type = static_cast<polysynth::InstrumentTypeId>(getSynth()->getPatch(mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX).getMetadata().instrumentTypeId);
    const auto fallback = type == polysynth::InstrumentTypeId::kReeseSynth                                                         ? twisted_preset::kReeses
                          : type == polysynth::InstrumentTypeId::kSubSynth || type == polysynth::InstrumentTypeId::kSub2Synth ? twisted_preset::kBasses
                                                                                                                                 : twisted_preset::kOthers;
    return !twisted_preset::isEmpty(text) && twisted_preset::categoryOf(text, fallback) == filter - twisted_preset::kFirstCategory;
}

void cInstrumentEditor::twPresetFilter()
{
    if (isMacroSelected() || paramValueMode != kList || !twIsPresetParam(sectionParamsIds[paramListPos]))
    {
        return;
    }
    // the next one that has anything in this list
    do
    {
        twFilter = twFilter + 1 < twisted_preset::kFirstCategory + twisted_preset::kCategories ? twFilter + 1 : twisted_preset::kAll;
    } while (twFilter != twisted_preset::kAll && !twAnyPasses(twFilter));
    if (twFilter == twisted_preset::kAll)
        mtPopups.show(0, "All presets");
    else
        mtPopups.show(0, twisted_preset::filterText(twFilter), "Only these, for the wheel and Shift + Left, Right");
}

// The next favourite that way in the list as it is shown; where it was when there is no more
int cInstrumentEditor::twStepFiltered(uint8_t filter, int from, int steps)
{
    const int way = steps > 0 ? 1 : -1;
    int last = from;
    for (int i = from + way; steps != 0 && i >= 0 && i < modelListData.length; i += way)
    {
        const char* const text = paramValueListNames[i];
        const bool favourite = text[0] == '*' && text[1] == ' ';
        if (twPassesFilter(filter, favourite ? text + 2 : text, favourite))
        {
            last = i;
            steps -= way;
        }
    }
    return last;
}

bool cInstrumentEditor::twTableTexts()
{
    static constexpr const char* kState[] = { "-",         "Loading",    "Loaded",      "Missing",  "Not a WAV",
                                              "Bad format", "Read error", "Silent file", "Scanning", "No voice" };
    bool changed = false;
    const auto put = [&](int pos, const char* text) {
        if (std::strncmp(paramListValues[pos], text, kMaxSynthListStringLen) != 0)
        {
            polystrncpy(paramListValues[pos], text, kMaxSynthListStringLen);
            changed = true;
        }
    };
    const auto& patch = getSynth()->getPatch(mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX);
    for (int pos = 0; pos + 2 < kMaxSynthParamStringsCount; pos++)
    {
        int table = 0, paramIdx = 0;
        if (twTableRow(pos, table, paramIdx) != TableRow::kFolder)
        {
            continue;
        }
        const int id = static_cast<int>(std::lround(patch.getParamValue(paramIdx).value_or(0)));
        const char* path = twisted_tables::path(id);
        const bool favourite = path != nullptr && twisted_favourites::has("table", path);
        twFavView[table] = twFavView[table] && favourite;
        char text[40];
        if (twFavView[table])
        {
            put(pos, "Favourites");
        }
        else
        {
            twisted_tables::folderText(id, text, kMaxSynthListStringLen);
            put(pos, text);
        }
        twisted_tables::fileText(id, text, kMaxSynthListStringLen);
        const bool lost = twTableIsLost(id, table); // TG-181: the name of what you don't hear
        if (lost)
        {
            char marked[kMaxSynthListStringLen];
            snprintf(marked, sizeof marked, "! %.*s", kMaxSynthListStringLen - 3, text);
            put(pos + 1, marked);
        }
        else
        {
            put(pos + 1, text);
        }
        const auto style = lost ? strNewListData::Style::kGrey : strNewListData::Style::kNoStyle;
        for (int row = pos; row <= pos + 1; row++)
        {
            changed |= twRowStyles[row] != style;
            twRowStyles[row] = style;
        }

        const auto at = twFavView[table] ? twisted_tables::placeInFavourites(id) : twisted_tables::place(id);
        const TableState state = twistedCraftyTableState(id, table);
        const char* word = kState[static_cast<int>(state)];
        if (state == TableState::kMissing && twisted_tables::trouble() != nullptr)
        {
            word = twisted_tables::trouble();
        }
        if (at.count > 0)
        {
            snprintf(text, sizeof text, "%d/%d %s%s", at.number, at.count, word, favourite ? " *" : "");
        }
        else
        {
            snprintf(text, sizeof text, "%s%s", word, favourite ? " *" : "");
        }
        put(pos + 2, text);
    }
    return changed;
}

void cInstrumentEditor::twLoadSavedFromList(int savedIdx)
{
    twCrashCrumb(kCrumbLoadSaved);
    int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    if (savedIdx < 0 || savedIdx >= static_cast<int>(twSavedNames.size()) || savedIdx == twSavedSelected)
        return;

    const std::string name = twSavedNames[savedIdx]; // the list is rebuilt below
    if (!getSynth()->loadPatch(syntPartIdx, name.c_str()))
    {
        mtPopups.show(0, "Error loading patch");
        return;
    }
    twSavedSelected = savedIdx;

    SynthPartSettings tempSettings = mtProject.values.synthPart[syntPartIdx];
    getSynth()->initSynthPartMacrosValues(syntPartIdx, tempSettings);
    engine.refreshSynthInstrumentParams(tempSettings, syntPartIdx);
    newFileManager.setProjectStructChanged();

    showSynthPatchEditorScreen();
}

void cInstrumentEditor::changeSynthPatchEditorValue(int value, ValueChangeSource source)
{
    bool invert = source != kEncoder || interfaceGlobals.invertValForList;
    // Twisted (TG-156): one click, one item in every list; the buttons take ten with Shift as the wheel does
    twSteps = source == kEncoder ? twBrowseSteps(value)
                                 : twisted_browse::step(value, value, buttons->isButtonPressed(interfaceButtonShift));

    switch (selectedPlace[mtInstEditModeSynthPatchEdit])
    {
        case 0: changeSynthPatchSection(invert ? -value : value); break;
        case 1:
        {
            if (source == kArrowButton)
            {
                changeSynthPatchParam(invert ? -value : value);
            }
            else
            {
                changeSynthPatchParamValue(paramValueMode == kList ? (invert ? -twSteps : twSteps)
                                                                   : value);
            }
            break;
        }
        case 2:
        {
            changeSynthPatchParamValue(paramValueMode == kList ? (invert ? -twSteps : twSteps) : value);
            break;
        }
        default: break;
    }
}

void cInstrumentEditor::changeSynthPatchSection(int16_t value)
{
    int previousValue = twMatrix ? -1 : sectionListPos;
    twMatrix = false;

    if (IE->rollListOver && sectionListPos + value >= sectionListLen)
    {
        sectionListPos = 0;
    }
    else
    {
        sectionListPos = clamp(sectionListPos + value, 0, sectionListLen ? sectionListLen - 1 : 0);
    }

    if (previousValue != sectionListPos)
    {
        showSynthPatchSection();
        showSynthPatchSectionParam(true);
        showSynthPatchSectionParamValue(true);
        showSynthPatchMacroParam(true);
        showSynthPatchMacroParamValue(true);
    }
}

void cInstrumentEditor::changeSynthPatchParam(int16_t value)
{
    int previousValue = paramListPos;

    paramListPos =
      clamp(paramListPos + value, 0, paramsListData.length ? paramsListData.length - 1 : 0);

    if (previousValue != paramListPos)
    {
        showSynthPatchSectionParam();
        showSynthPatchSectionParamValue(true);
        showSynthPatchMacroParam();
        showSynthPatchMacroParamValue(true);
    }
}

void cInstrumentEditor::setSynthPatchParamDefault()
{
    int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;

    auto& patch = getSynth()->getPatch(syntPartIdx);
    const auto& metadata = patch.getMetadata();

    if (isMacroSelected())
    {
        int macroIdx = sectionIds[sectionListPos];
        if (macroIdx >= 0 && macroIdx < std::ssize(metadata.macros))
        {
            if (paramValueMode == kList)
            {
                paramValueListPos = 0;

                if (paramListPos == 1)
                {
                    DISABLE_AUDIO_INTERRUPTS();
                    patch.setMacroBipolar(macroIdx, false);

                    getSynth()->initSynthPartMacroValue(
                      syntPartIdx, macroIdx, mtProject.values.synthPart[syntPartIdx]);
                    engine.refreshSynthInstrumentParams(mtProject.values.synthPart[syntPartIdx],
                                                        syntPartIdx);

                    ENABLE_AUDIO_INTERRUPTS();
                }
                else if (paramListPos % 2 == 0)
                {
                    int modifierId = paramListPos / 2 - 1;
                    if (modifierId >= 0 && modifierId < kMaxMacroParamMods)
                    {
                        DISABLE_AUDIO_INTERRUPTS();
                        patch.setMacroModifier(macroIdx, modifierId, std::nullopt);
                        ENABLE_AUDIO_INTERRUPTS();
                    }
                }
            }
            else if (paramValueMode == kValue && paramListPos % 2 == 1)
            {
                int modifierId = paramListPos / 2 - 1;
                if (modifierId >= 0 && modifierId < kMaxMacroParamMods)
                {
                    DISABLE_AUDIO_INTERRUPTS();
                    float amount = 0.0f;
                    if (modifierId >= std::ssize(metadata.macros[macroIdx].modifiers))
                    {
                        patch.setMacroModifier(macroIdx, modifierId, std::nullopt);
                    }
                    patch.setMacroModifierAmount(macroIdx, modifierId, amount);
                    ENABLE_AUDIO_INTERRUPTS();
                }
            }
            else
            {
                return;
            }
        }
    }
    else
    {
        int paramIdx = sectionParamsIds[paramListPos];
        if (paramIdx >= 0 && paramIdx < std::ssize(metadata.params))
        {
            if (paramValueMode == kList)
            {
                if (!metadata.params[paramIdx].defaultValue.has_value())
                {
                    return;
                }

                paramValueListPos =
                  clamp<float>(metadata.params[paramIdx].defaultValue.value(),
                               0,
                               modelListData.length ? modelListData.length - 1 : 0);

                DISABLE_AUDIO_INTERRUPTS();
                patch.setParamValue(
                  paramIdx, paramValueListPos, polysynth::Patch::ParamChangeSource::kKnob);
                ENABLE_AUDIO_INTERRUPTS();
            }
            else
            {
                if (!metadata.params[paramIdx].defaultValue.has_value())
                {
                    return;
                }

                DISABLE_AUDIO_INTERRUPTS();
                patch.setParamValue(paramIdx,
                                    metadata.params[paramIdx].defaultValue,
                                    polysynth::Patch::ParamChangeSource::kKnob);
                ENABLE_AUDIO_INTERRUPTS();
            }
        }
    }

    getSynth()->setPatchDirty(syntPartIdx);

    showSynthPatchSectionParam();
    showSynthPatchSectionParamValue();
    showSynthPatchMacroParam();
    showSynthPatchMacroParamValue();
}

void cInstrumentEditor::changeSynthPatchParamValue(int16_t value)
{
    if (twTableTurn(twSteps)) // Twisted (TG-111): a row of CRAFTY's wavetable browser
    {
        return;
    }
    bool refreshParamList = false;
    int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;

    auto& patch = getSynth()->getPatch(syntPartIdx);
    const auto& metadata = patch.getMetadata();

    if (isMacroSelected())
    {
        int macroIdx = sectionIds[sectionListPos];
        if (macroIdx >= 0 && macroIdx < std::ssize(metadata.macros))
        {
            if (paramValueMode == kList)
            {
                int previousValue = paramValueListPos;

                paramValueListPos = clamp(paramValueListPos + value,
                                          0,
                                          modelListData.length ? modelListData.length - 1 : 0);

                if (paramListPos == 1)
                {
                    DISABLE_AUDIO_INTERRUPTS();

                    patch.setMacroBipolar(macroIdx, paramValueListPos == 1);

                    getSynth()->initSynthPartMacroValue(
                      syntPartIdx, macroIdx, mtProject.values.synthPart[syntPartIdx]);
                    engine.refreshSynthInstrumentParams(mtProject.values.synthPart[syntPartIdx],
                                                        syntPartIdx);

                    ENABLE_AUDIO_INTERRUPTS();
                }
                else if (paramListPos % 2 == 0)
                {
                    int modifierId = paramListPos / 2 - 1;
                    if (modifierId >= 0 && modifierId < kMaxMacroParamMods)
                    {

                        DISABLE_AUDIO_INTERRUPTS();
                        if (paramValueListPos > 0)
                        {
                            patch.setMacroModifier(macroIdx, modifierId, paramValueListPos - 1);
                        }
                        else
                        {
                            patch.setMacroModifier(macroIdx, modifierId, std::nullopt);
                        }
                        ENABLE_AUDIO_INTERRUPTS();

                        if (previousValue == 0 && paramValueListPos > 0)
                        {
                            refreshParamList = true;
                        }
                    }
                }
            }
            else if (paramValueMode == kValue && paramListPos % 2 == 1)
            {
                int modifierId = paramListPos / 2 - 1;
                if (modifierId >= 0 && modifierId < kMaxMacroParamMods)
                {
                    DISABLE_AUDIO_INTERRUPTS();
                    float amount = 0.0f;

                    if (modifierId >= std::ssize(metadata.macros[macroIdx].modifiers))
                    {
                        patch.setMacroModifier(macroIdx, modifierId, std::nullopt);
                    }
                    else
                    {
                        amount = clamp(
                          (metadata.macros[macroIdx].modifiers[modifierId].amount * 100 + value) /
                            100.0f,
                          -polysynth::Patch::Metadata::Macro::ParamModifier::kMaxAmount,
                          polysynth::Patch::Metadata::Macro::ParamModifier::kMaxAmount);
                    }
                    patch.setMacroModifierAmount(macroIdx, modifierId, amount);
                    ENABLE_AUDIO_INTERRUPTS();
                }
            }
        }
    }
    else
    {
        int paramIdx = sectionParamsIds[paramListPos];
        if (paramIdx >= 0 && paramIdx < std::ssize(metadata.params))
        {
            if (paramValueMode == kList)
            {
                paramValueListPos = twFilter != twisted_preset::kAll && twIsPresetParam(paramIdx) && twAnyPasses(twFilter)
                                      ? twStepFiltered(twFilter, paramValueListPos, value)
                                      : clamp(paramValueListPos + value,
                                              0,
                                              modelListData.length ? modelListData.length - 1 : 0);

                if (twSavedBase >= 0 && twIsPresetParam(paramIdx) && paramValueListPos >= twSavedBase)
                {
                    twSavedRest.moved(twNowMs()); // one of your saved patches: read once the list rests (TG-156)
                    display.setControlValue(modelListControl, paramValueListPos);
                    display.refreshControl(modelListControl);
                    display.synchronizeRefresh();
                    return;
                }
                twSavedRest.now(); // no saved patch any more
                twSavedSelected = -1;

                DISABLE_AUDIO_INTERRUPTS();
                patch.setParamValue(
                  paramIdx, paramValueListPos, polysynth::Patch::ParamChangeSource::kKnob);
                ENABLE_AUDIO_INTERRUPTS();
            }
            else
            {
                const auto& param = metadata.params[paramIdx];

                auto range = std::abs(param.maxValue - param.minValue);
#ifdef TRACKER_MINI
                auto precision = (param.isEnum && param.minValue == 0) ? 1000000.0f
                                 : range >= 10000                      ? range * 0.03f
                                 : range >= 5000                       ? range * 0.1f
                                 : range >= 1000                       ? range * 0.2f
                                 : range >= 500                        ? range * 0.5f
                                 : range >= 100                        ? range * 10.0f
                                 : range >= 10                         ? range * 20.0f
                                                                       : range * 200.0f;
#else
                auto precision = (param.isEnum && param.minValue == 0) ? 1000000.0f
                                 : range >= 10000                      ? range * 0.1f
                                 : range >= 5000                       ? range * 0.5f
                                 : range >= 1000                       ? range * 2.0f
                                 : range >= 500                        ? range * 3.2f
                                 : range >= 100                        ? range * 10.0f
                                 : range >= 10                         ? range * 20.0f
                                                                       : range * 200.0f;
#endif

                float paramValue = patch.getParamValueEditMapped(paramIdx).value_or(0) * precision;

                paramValue = clamp<float>(paramValue + (value * 2), 0, precision);

                DISABLE_AUDIO_INTERRUPTS();
                patch.setParamValueEditMapped(
                  paramIdx, paramValue / precision, polysynth::Patch::ParamChangeSource::kKnob);
                ENABLE_AUDIO_INTERRUPTS();
            }
        }
    }

    getSynth()->setPatchDirty(syntPartIdx);

    showSynthPatchSectionParam();
    showSynthPatchSectionParamValue();
    showSynthPatchMacroParam(refreshParamList);
    showSynthPatchMacroParamValue();
}

void cInstrumentEditor::changeSynthMacroName()
{
    if (!isMacroSelected())
    {
        return;
    }

    uint8_t syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    auto& patch = getSynth()->getPatch(syntPartIdx);
    const auto& metadata = patch.getMetadata();

    int macroIdx = sectionIds[sectionListPos];

    if (macroIdx < 0 || macroIdx >= std::ssize(metadata.macros))
    {
        return;
    }

    keyboardManager.fillName(metadata.macros[macroIdx].displayName.c_str());
    keyboardManager.activateKeyboard(polysynth::Patch::Metadata::Macro::kMaxDisplayNameLen);

    sequencer.stopManualNotes();
    titleBar->setTitle("Edit Macro Name");
    setSynthMacroNameKeyboardFunctions();
    showSaveAsKeyboard();
}

void cInstrumentEditor::gridChangeSelection(int direction)
{
    switch (direction)
    {
        case 0:
        {
            imgGridData.selection += imgGridData.selection >= kGridColumnsCount
                                       ? -kGridColumnsCount
                                       : (kGridRowsCount - 1) * kGridColumnsCount;
            break;
        }
        case 1:
        {
            imgGridData.selection += imgGridData.selection % kGridRowsCount < kGridColumnsCount - 1
                                       ? 1
                                       : -(kGridRowsCount - 1);
            break;
        }
        case 2:
        {
            imgGridData.selection +=
              imgGridData.selection < (kGridRowsCount - 1) * kGridColumnsCount
                ? kGridColumnsCount
                : -((kGridRowsCount - 1) * kGridColumnsCount);
            break;
        }
        case 3:
        {
            imgGridData.selection +=
              imgGridData.selection % kGridRowsCount > 0 ? -1 : kGridRowsCount - 1;
            break;
        }
        case 4:
        {
            imgGridData.showSelection = false;
            break;
        }
        default:
        {
            imgGridData.showSelection = true;
            break;
        }
    }

    display.refreshControl(imgGridControl);
}

void cInstrumentEditor::setSection(int sectionIdx)
{
    if (sectionIdx < 0 || sectionIdx >= sectionListLen)
    {
        return;
    }

    int previousValue = twMatrix ? -1 : sectionListPos;
    twMatrix = false;

    sectionListPos = sectionIdx;
    sectionListPos = clamp<int8_t>(sectionListPos, 0, sectionListLen ? sectionListLen - 1 : 0);

    if (previousValue != sectionListPos)
    {
        showSynthPatchSection();
        showSynthPatchSectionParam(true);
        showSynthPatchSectionParamValue(true);
        showSynthPatchMacroParam(true);
        showSynthPatchMacroParamValue(true);
    }

    imgGridData.showSelection = false;
    selectedPlace[mtInstEditModeSynthPatchEdit] = 1;

    display.refreshControl(imgGridControl);

    activateLabelsBorder();

    display.synchronizeRefresh();
}

// ------------------------------------------------------------------------------------------
// ------------------------------       GUI     ---------------------------------------------
// ------------------------------------------------------------------------------------------

void cInstrumentEditor::showSynthPatchEditorScreen()
{
    twCrashCrumb(kCrumbEditorShow);
    twWarnWanted = true; // TG-181
    assert(mtProject.values.lastUsedInstrument >= SYNTH_INSTRUMENTS_START_IDX);

    showTitleBar();

#ifdef TRACKER_MINI
    refreshFramePosition();
    if (selectedPlace[mtInstEditModeSynthPatchEdit] == 0)
    {
        imgGridData.showSelection = true;
        display.setControlHide(IE->frameControl);
        display.refreshControl(IE->frameControl);
    }
    else
    {
        imgGridData.showSelection = false;
    }
#else
    selectedPlace[mtInstEditModeSynthPatchEdit] = 1;
    imgGridData.showSelection = false;
    refreshFramePosition();
#endif

    for (uint8_t i = 0; i < 8; i++)
    {
        display.setControlValue(label[i], 0);
        display.setControlColors(label[i], display.getTheme().activeButtonLabelsColors);
        display.setControlHide(barControl[i]);
        display.setRemoveControlStyle(label[i], controlStyleLimitTextWidth);
    }
    display.setControlColors(barControl[5], localActiveBarColors);
    display.setControlColors(modelListControl, display.getTheme().activeListColors);

    display.setControlData(label[6], &instArrows);

    display.setAddControlStyle(label[6], controlStyleShowBitmap);
    display.setRemoveControlStyle(label[6], controlStyleSpecialFx2);
    display.setRemoveControlStyle(label[7], controlStyleSpecialFx2);
    display.setRemoveControlStyle(label[6], controlStyleBackground);
    display.setRemoveControlStyle(label[7], controlStyleBackground);
    display.setControlValue(label[2], 1);
    display.setControlValue(label[3], 1);

    display.setControlColors(modelListControl, display.getTheme().activeListColors);

    display.setControlText(label[0], "Save");
    display.setControlText(label[1], "Save As");
    display.setControlText(label[2], "Init");
    display.setControlText(label[3], "Random");
    display.setControlText(label[4], "");
    display.setControlText(label[5], "Parameter");
    display.setControlText(label[6], "");
    display.setControlText(label[7], "Back");

    display.setControlText2(label[0], "");
    display.setControlText2(label[1], "");
    display.setControlText2(label[2], "Patch");
    display.setControlText2(label[3], "Patch");
    display.setControlText2(label[4], "");
    display.setControlText2(label[5], "");
    display.setControlText2(label[6], "");
    display.setControlText2(label[7], "");
    display.setControlPosition(label[4], (800 / 8) * 4 + (800 / 16), -1);

    showSynthPatchSection(true);
    showSynthPatchSectionParam(true);
    showSynthPatchSectionParamValue(true);
    showSynthPatchMacroParam(true);
    showSynthPatchMacroParamValue(true);

    imgGridData.columnsCount = kGridColumnsCount;
    imgGridData.rowsCount = kGridRowsCount;
    imgGridData.imgW = 40;
    imgGridData.imgH = 40;
    imgGridData.textList = sectionNamesList;
    imgGridData.imgList = sectionImgList;
    display.setControlShow(imgGridControl);

    display.setControlData(paramsListControl, &paramsListData);
    display.setControlPosition(paramsListControl, (800 / 8) * 4 + 1, -1);
    display.setControlSize(paramsListControl, (800 / 8) * 3 - 3, -1);
    display.setControlShow(paramsListControl);

    display.setControlData(modelListControl, &modelListData);
    display.setControlPosition(modelListControl, (800 / 8) * 7 + 1, -1);
    display.setControlSize(modelListControl, 800 / 8 - 3, -1);

    uint8_t syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    assert(mtProject.values.synthPart[syntPartIdx].synthType < sizeof(synthModelListImages));
    labelImage.bitmaps[0].bitmapIndex =
      synthModelListImages[mtProject.values.synthPart[syntPartIdx].synthType];
    labelImage.bitmaps[0].xValue = 116;
    labelImage.bitmaps[0].yValue = 49;
    labelImage.bitmaps[1].bitmapIndex = 0;
    display.setControlData(noteLabel, &labelImage);
    display.setControlStyle(noteLabel, controlStyleShowBitmap);
    display.setControlColors(noteLabel, display.getTheme().patchEditSynthModelIconColors);
    display.setControlText(noteLabel, "");
    display.setControlValue(noteLabel, 0);
    display.setControlPosition(noteLabel, 50, 45);
    display.setControlSize(noteLabel, 108, 40);
    display.setControlShow(noteLabel);
    display.refreshControl(noteLabel);

    display.setControlHide(doubleLabelAutomation);
    display.setControlHide(instrumentSynthCCListControl);
    display.setControlHide(instrumentListControl);
    display.setControlHide(filterModeListControl);
    display.setControlHide(list1Control);
    display.setControlHide(list2Control);
    display.setControlHide(list3Control);
    display.setControlHide(list4Control);

    for (uint8_t i = 0; i < 8; i++)
    {
        display.setControlStyle2(label[i],
                                 controlStyleCenterX | controlStyleCenterY | controlStyleFont3);
        display.setControlShow(label[i]);
        display.refreshControl(label[i]);
    }

    display.setControlValue(bgLabel, 158);
    display.refreshControl(bgLabel);
    display.setControlShow(bgLabel);

    display.setControlPosition(blankSpaceCover[0], (800 / 8) * 0 + 1, -1);
    display.setControlSize(blankSpaceCover[0], (800 / 8) * 4 - 3, 394);
    display.setControlShow(blankSpaceCover[0]);
    display.refreshControl(blankSpaceCover[0]);

    display.setControlPosition(blankSpaceCover[1], (800 / 8) * 7 + 1, -1);
    display.setControlSize(blankSpaceCover[1], (800 / 8) * 1 - 3, 394);

    display.synchronizeRefresh();
}

void cInstrumentEditor::showSaveAsKeyboard()
{
    for (uint8_t i = 0; i < 8; i++)
    {
        display.setControlHide(barControl[i]);
    }

    display.setControlHide(doubleLabelAutomation);
    display.setControlHide(instrumentSynthCCListControl);
    display.setControlHide(instrumentListControl);
    display.setControlHide(filterModeListControl);
    display.setControlHide(blankSpaceCover[0]);
    display.setControlHide(list1Control);
    display.setControlHide(list2Control);
    display.setControlHide(list3Control);
    display.setControlHide(list4Control);
    display.setControlHide(noteLabel);
    display.setControlHide(frameControl);
    display.setControlHide(paramsListControl);
    display.setControlHide(modelListControl);
    display.setControlHide(blankSpaceCover[1]);
    display.setControlHide(imgGridControl);
    display.setControlHide(waveControl);

    for (uint8_t i = 0; i < 8; i++)
    {
        display.setControlValue(label[i], 0);
        display.setControlText(label[i], "");
        display.setControlText2(label[i], "");
        display.setControlColors(label[i], display.getTheme().activeButtonLabelsColors);
    }
    display.setRemoveControlStyle(label[6], controlStyleShowBitmap);

    display.setControlText(label[0], "Enter");
    display.setControlText(label[1], "Auto Name");
    display.setControlText(label[6], "Cancel");
    display.setControlText(label[7], "Save");

    for (uint8_t i = 0; i < 8; i++)
    {
        display.refreshControl(label[i]);
    }

    display.setControlValue(bgLabel, 255);
    display.refreshControl(bgLabel);

    mtPopups.hideInfoPopup();

    display.synchronizeRefresh();
}

void cInstrumentEditor::showSynthPatchSection(bool refreshList)
{
    if (refreshList)
    {
        int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;

        auto& patch = getSynth()->getPatch(syntPartIdx);
        const auto& metadata = patch.getMetadata();

        if (sectionNamesBufor != nullptr)
        {
            delete[] sectionNamesBufor;
        }

        if (sectionNamesGridBuff != nullptr)
        {
            delete[] sectionNamesGridBuff;
        }

        if (sectionNamesList != nullptr)
        {
            delete[] sectionNamesList;
        }

        if (sectionIds != nullptr)
        {
            delete[] sectionIds;
        }

        int idx = 0;

        // A section without a name leaves its entries of these two unwritten.
        sectionNamesBufor = new char[kMaxSynthSectionStringsCount * kMaxSynthListStringLen]{};
        sectionNamesGridBuff = new char[kMaxSynthSectionStringsCount * kMaxSynthListStringLen];
        sectionNamesList = new char*[kMaxSynthSectionStringsCount]{};
        sectionIds = new int[kMaxSynthSectionStringsCount];

        const char* shortName = nullptr;
        int number = 0;
        int envCount = 1;
        int lfoCount = 1;

        for (const auto& section : metadata.layoutFlat.sections)
        {
            if (const auto& sectionName = section.name; sectionName != "")
            {
                polystrncpy(&sectionNamesBufor[kMaxSynthListStringLen * idx],
                            sectionName.c_str(),
                            kMaxSynthListStringLen);

                if (sectionName.find("Amp Envelope") != std::string::npos)
                {
                    shortName = "Amp Env";
                    number = 0;
                    sectionImgList[idx] = kBitmapEnv;
                }
                else if (sectionName.find("Amplifier") != std::string::npos)
                {
                    shortName = "Amp";
                    number = 0;
                    sectionImgList[idx] = kBitmapEnv;
                }
                else if (sectionName.find("Envelope") != std::string::npos)
                {
                    shortName = "Env";
                    number = envCount;
                    envCount++;
                    sectionImgList[idx] = kBitmapEnv;
                }
                else if (sectionName.find("Filter") != std::string::npos)
                {
                    shortName = "Filter";
                    number = 0;
                    sectionImgList[idx] = kBitmapFilter;
                }
                else if (sectionName.find("Voice") != std::string::npos)
                {
                    shortName = "Voice";
                    number = 0;
                    sectionImgList[idx] = kBitmapGear;
                }
                else if (sectionName.find("LFO") != std::string::npos)
                {
                    shortName = "LFO";
                    number = lfoCount;
                    lfoCount++;
                    sectionImgList[idx] = kBitmapLfo;
                }
                else if (sectionName.find("Modulation") != std::string::npos)
                {
                    shortName = "Mod";
                    number = 0;
                    sectionImgList[idx] = kBitmapMod;
                }
                else if (sectionName.find("Oscillator") != std::string::npos)
                {
                    shortName = "Osc";
                    number = 0;
                    sectionImgList[idx] = kBitmapOsc;
                }
                else if (sectionName.find("Shaper") != std::string::npos)
                {
                    shortName = "Shp";
                    number = 0;
                    sectionImgList[idx] = kBitmapShaper;
                }
                else if (sectionName.find("Kick") != std::string::npos)
                {
                    shortName = "Kick";
                    number = 0;
                    sectionImgList[idx] = kBitmapKick;
                }
                else if (sectionName.find("Tom") != std::string::npos)
                {
                    shortName = "Tom";
                    number = 0;
                    sectionImgList[idx] = kBitmapTom;
                }
                else if (sectionName.find("Snare") != std::string::npos)
                {
                    shortName = "Snare";
                    number = 0;
                    sectionImgList[idx] = kBitmapSnare;
                }
                else if (sectionName.find("Hihat") != std::string::npos)
                {
                    shortName = "Hihat";
                    number = 0;
                    sectionImgList[idx] = kBitmapHihat;
                }
                else if (sectionName.find("Cymbal") != std::string::npos)
                {
                    shortName = "Cymbal";
                    number = 0;
                    sectionImgList[idx] = kBitmapCymbal;
                }
                else if (sectionName.find("Percussion") != std::string::npos)
                {
                    shortName = "Perc";
                    number = 0;
                    sectionImgList[idx] = kBitmapPercussion;
                }
                else if (sectionName.find("Mixer") != std::string::npos)
                {
                    shortName = "Mixer";
                    number = 0;
                    sectionImgList[idx] = kBitmapMixer;
                }
                else if (sectionName.find("FX") != std::string::npos)
                {
                    shortName = "FX";
                    number = 0;
                    sectionImgList[idx] = kBitmapFX;
                }
                else
                {
                    shortName = section.shortName.c_str(); // no known word: the engine's own label (TWP-071)
                    number = 0;
                    sectionImgList[idx] = -1;
                }

                sectionNamesList[idx] = &sectionNamesGridBuff[kMaxSynthGridStringLen * idx];

                if (number > 0)
                {
                    snprintf(
                      sectionNamesList[idx], kMaxSynthGridStringLen, "%s %d", shortName, number);
                }
                else
                {
                    polystrncpy(sectionNamesList[idx], shortName, kMaxSynthGridStringLen);
                }
            }

            idx++;
            if (idx >= kMaxSynthSectionStringsCount)
            {
                break;
            }
        }

        firstMacroIdx = idx;

        int macroId = 0;
        for (const auto& macro : metadata.macros)
        {
            // Twisted (TWP-067): an engine whose sections already fill the grid (CRAFTY has 16) left idx at
            // the end of the four lists, and the first macro was then written one entry past each of them:
            // into the next heap blocks. That is the heap damage behind the Build B faults.
            if (idx >= kMaxSynthSectionStringsCount)
            {
                break;
            }
            if (macroId != *polysynth::Patch::SystemMacroId::kPressure)
            {
                snprintf(&sectionNamesBufor[kMaxSynthListStringLen * idx],
                         kMaxSynthListStringLen,
                         "M%d %s",
                         macroId + 1,
                         macro.displayName.c_str());

                sectionNamesList[idx] = &sectionNamesGridBuff[kMaxSynthGridStringLen * idx];
                snprintf(sectionNamesList[idx], kMaxSynthGridStringLen, "M%d", macroId + 1);

                sectionIds[idx] = macroId;
                sectionImgList[idx] = kBitmapMacro;
                idx++;
                if (idx >= kMaxSynthSectionStringsCount)
                {
                    break;
                }
            }
            macroId++;
        }

        sectionListPos = clamp<int8_t>(sectionListPos, 0, idx ? idx - 1 : 0);
        sectionListLen = idx;

        while (idx < kMaxSynthSectionStringsCount)
        {
            sectionNamesList[idx] = &sectionNamesBufor[kMaxSynthListStringLen * idx];
            sectionNamesList[idx][0] = 0;
            sectionImgList[idx] = -1;
            idx++;
        }
    }

    display.setControlValue(imgGridControl, sectionListPos);
    display.refreshControl(imgGridControl);
}

void cInstrumentEditor::showSynthPatchSectionParam(bool refreshList)
{
    if (isMacroSelected())
    {
        return;
    }

    if (refreshList)
    {
        if (paramListTextBuff != nullptr)
        {
            delete[] paramListTextBuff;
        }

        if (paramListNames != nullptr)
        {
            delete[] paramListNames;
        }

        if (paramListValues != nullptr)
        {
            delete[] paramListValues;
        }

        if (sectionParamsIds != nullptr)
        {
            delete[] sectionParamsIds;
        }

        paramListTextBuff = new char[kMaxSynthParamStringsCount * kMaxSynthListStringLen * 2];
        paramListNames = new char*[kMaxSynthParamStringsCount];
        paramListValues = new char*[kMaxSynthParamStringsCount];
        sectionParamsIds = new int[kMaxSynthParamStringsCount];
        // A section without parameters must not show or edit one.
        std::fill_n(sectionParamsIds, kMaxSynthParamStringsCount, -1);

        int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
        auto& patch = getSynth()->getPatch(syntPartIdx);
        const auto& metadata = patch.getMetadata();
        const auto& section = metadata.layoutFlat.sections[sectionListPos];
        int idx = twMatrix ? twMatrixRows() : 0;

        for (const auto& element : section.elements)
        {
            if (twMatrix)
            {
                break;
            }
            if (element.type ==
                polysynth::Patch::Metadata::EditorLayout::EditorElement::Type::kParam)
            {
                const auto paramIdx = element.id;
                const auto& param = metadata.params[paramIdx];

                // Twisted (TG-111): a wavetable file is chosen on two rows, and a third tells how it is
                const int table = param.displayName == "Table 1 File" ? 0 : param.displayName == "Table 2 File" ? 1 : -1;
                const auto extraRow = [&](int id, const char* name) {
                    sectionParamsIds[idx] = id - table;
                    paramListNames[idx] = &paramListTextBuff[(2 * kMaxSynthListStringLen) * idx];
                    paramListValues[idx] = paramListNames[idx] + kMaxSynthListStringLen;
                    snprintf(paramListNames[idx], kMaxSynthListStringLen, "Table %d %s", table + 1, name);
                    paramListValues[idx][0] = 0;
                    idx++;
                };
                if (table >= 0 && idx + 3 <= kMaxSynthParamStringsCount)
                {
                    extraRow(kTableFolderRow, "Folder");
                }

                sectionParamsIds[idx] = paramIdx;

                paramListNames[idx] = &paramListTextBuff[(2 * kMaxSynthListStringLen) * idx];
                paramListValues[idx] = paramListNames[idx] + kMaxSynthListStringLen;

                // get name
                polystrncpy(paramListNames[idx], param.displayName.c_str(), kMaxSynthListStringLen);

                // get value
                auto formatter = param.valueFormatter;
                auto value = patch.getParamValue(paramIdx).value_or(param.defaultValue.value_or(0));

                if (formatter != nullptr)
                {
                    polystrncpy(paramListValues[idx],
                                formatter(patch, value).c_str(),
                                kMaxSynthListStringLen);
                }
                else
                {
                    snprintf(paramListValues[idx], kMaxSynthListStringLen, "%3.f", value);
                }

                idx++;
                if (table >= 0 && idx > 1 && sectionParamsIds[idx - 2] == kTableFolderRow - table)
                {
                    extraRow(kTableStatusRow, "Status");
                }
            }
            if (idx >= kMaxSynthParamStringsCount)
            {
                break;
            }
        }

        for (auto& rowStyle : twRowStyles)
            rowStyle = strNewListData::Style::kNoStyle;
        twTableTexts();

        paramListPos = clamp(paramListPos, 0, idx ? idx - 1 : 0);

        paramsListData.start = paramListPos;
        paramsListData.length = idx;
        paramsListData.linesCount = std::min<uint16_t>(idx, 14);
        paramsListData.params = paramListNames;
        paramsListData.values = paramListValues;
        paramsListData.styles = twRowStyles;

        display.setControlData(paramsListControl, &paramsListData);
    }

    display.setControlValue(paramsListControl, paramListPos);
    display.refreshControl(paramsListControl);

    display.setControlText(label[5], twMatrix ? "Matrix" : &sectionNamesBufor[kMaxSynthListStringLen * sectionListPos]);
    display.refreshControl(label[5]);
}

void cInstrumentEditor::showSynthPatchMacroParam(bool refreshList)
{
    if (!isMacroSelected())
    {
        return;
    }

    if (refreshList)
    {
        if (paramListTextBuff != nullptr)
        {
            delete[] paramListTextBuff;
        }

        if (paramListNames != nullptr)
        {
            delete[] paramListNames;
        }

        if (paramListValues != nullptr)
        {
            delete[] paramListValues;
        }

        constexpr int kMacroParamsLinesCount = 2 + kMaxMacroParamMods * 2;

        paramListTextBuff = new char[kMacroParamsLinesCount * kMaxSynthListStringLen * 2];
        paramListNames = new char*[kMacroParamsLinesCount];
        paramListValues = new char*[kMacroParamsLinesCount];

        for (int lineIdx = 0; lineIdx < kMacroParamsLinesCount; lineIdx++)
        {
            paramListNames[lineIdx] = &paramListTextBuff[(2 * kMaxSynthListStringLen) * lineIdx];
            paramListValues[lineIdx] = paramListNames[lineIdx] + kMaxSynthListStringLen;
        }

        int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
        auto& patch = getSynth()->getPatch(syntPartIdx);
        const auto& metadata = patch.getMetadata();
        int idx = 0;

        int macroIdx = sectionIds[sectionListPos];
        if (macroIdx >= 0 && macroIdx < std::ssize(metadata.macros))
        {
            polystrncpy(paramListNames[idx], "Macro name", kMaxSynthListStringLen);
            polystrncpy(paramListValues[idx],
                        metadata.macros[macroIdx].displayName.c_str(),
                        kMaxSynthListStringLen);

            idx++;

            polystrncpy(paramListNames[idx], "Bipolar", kMaxSynthListStringLen);
            polystrncpy(paramListValues[idx],
                        metadata.macros[macroIdx].bipolar ? "On" : "Off",
                        kMaxSynthListStringLen);

            idx++;

            for (int modifierId = 0; modifierId < kMaxMacroParamMods; modifierId++)
            {
                snprintf(
                  paramListNames[idx], kMaxSynthListStringLen, "Parameter %d", modifierId + 1);

                const auto* modifier = modifierId < std::ssize(metadata.macros[macroIdx].modifiers)
                                         ? &metadata.macros[macroIdx].modifiers[modifierId]
                                         : nullptr;
                int paramId = modifier != nullptr && modifier->paramId ? *modifier->paramId : -1;
                if (paramId >= 0)
                {
                    polystrncpy(paramListValues[idx],
                                getSynth()->getParamFullName(syntPartIdx, paramId).c_str(),
                                kMaxSynthListStringLen);
                }
                else
                {
                    polystrncpy(paramListValues[idx], "Unassigned", kMaxSynthListStringLen);
                }

                idx++;

                snprintf(paramListNames[idx], kMaxSynthListStringLen, "Amount %d", modifierId + 1);

                float amount = modifier != nullptr ? modifier->amount : 0;

                snprintf(paramListValues[idx], kMaxSynthListStringLen, "%0.2f", amount);

                idx++;

                if (modifier == nullptr)
                {
                    break;
                }

                if (idx >= kMacroParamsLinesCount)
                {
                    break;
                }
            }
        }

        paramListPos = clamp(paramListPos, 0, idx ? idx - 1 : 0);

        paramsListData.start = paramListPos;
        paramsListData.length = idx;
        paramsListData.linesCount = std::min<uint16_t>(idx, 14);
        paramsListData.params = paramListNames;
        paramsListData.values = paramListValues;
        paramsListData.styles = nullptr;

        display.setControlData(paramsListControl, &paramsListData);
    }

    display.setControlValue(paramsListControl, paramListPos);
    display.refreshControl(paramsListControl);

    display.setControlText(label[5], &sectionNamesBufor[kMaxSynthListStringLen * sectionListPos]);
    display.refreshControl(label[5]);
}

void cInstrumentEditor::showSynthPatchSectionParamValue(bool refreshList)
{
    twShowWave(-1);
    if (isMacroSelected())
    {
        return;
    }

    int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;
    auto& patch = getSynth()->getPatch(syntPartIdx);
    const auto& metadata = patch.getMetadata();

    int paramIdx = sectionParamsIds[paramListPos];
    if (int table = 0, file = 0; twTableRow(paramListPos, table, file) != TableRow::kNone) // Twisted (TG-111)
    {
        paramValueMode = kValue;
        twTableTexts();
        const int id = static_cast<int>(std::lround(patch.getParamValue(file).value_or(0)));
        const auto at = twFavView[table] ? twisted_tables::placeInFavourites(id) : twisted_tables::place(id);
        display.setAddControlStyle(barControl[7], controlStyleValue_0_100); // where the file is in its folder
        display.setRemoveControlStyle(barControl[7], controlStyleValueLeftRight_100_100);
        display.setControlValue(barControl[7], at.count > 0 ? at.number * 100 / at.count : 0);
        display.setControlShow(barControl[7]);
        display.refreshControl(barControl[7]);
        display.setControlHide(modelListControl);
        twShowWave(file); // TG-112
        display.synchronizeRefresh();
        return;
    }
    if (paramIdx < 0 || paramIdx >= std::ssize(metadata.params))
    {
        display.setControlHide(barControl[7]);
        display.setControlHide(modelListControl);
        display.synchronizeRefresh();
        return;
    }

    const auto& param = metadata.params[paramIdx];

    if (refreshList)
    {
        if (param.isEnum && param.minValue == 0)
        {
            if (paramValueListTextBuff != nullptr)
            {
                paramValueListTextBuff = nullptr; // Twisted: a fixed buffer (twListText)
            }

            if (paramValueListNames != nullptr)
            {
                paramValueListNames = nullptr;
            }

            int length = param.maxValue + 1;
            twCrashCrumb(kCrumbEditorList);

            twSavedNames.clear();
            twSavedBase = -1;
            const bool isPreset = twIsPresetParam(paramIdx);
            if (isPreset) // the saved patches of this model follow the presets
            {
                twisted_favourites::load(Tracker::getInstance()->getPlatform()->getFileSystem()); // once
                for (auto& name : getSynth()->getPatchList(syntPartIdx))
                    if (name != Synth::kInitPatchName)
                        twSavedNames.emplace_back(name);
                if (!twSavedNames.empty())
                {
                    twSavedBase = length;
                    length += static_cast<int>(twSavedNames.size());
                }
            }
            if (twSavedSelected >= static_cast<int>(twSavedNames.size()) ||
                (twSavedSelected >= 0 && getSynth()->getPatchName(syntPartIdx) != twSavedNames[twSavedSelected]))
            {
                twSavedSelected = -1;
            }

            length = std::min(length, kTwListMax); // Twisted: lists live in external RAM, not the small heap
            paramValueListTextBuff = twListText;
            paramValueListNames = twListNames;

            auto formatter = param.valueFormatter;

            for (int idx = 0; idx < length; idx++)
            {
                paramValueListNames[idx] = &paramValueListTextBuff[kMaxSynthListStringLen * idx];

                if (twSavedBase >= 0 && idx >= twSavedBase)
                {
                    snprintf(paramValueListNames[idx], kMaxSynthListStringLen, "> %s",
                             twSavedNames[idx - twSavedBase].c_str());
                }
                else if (formatter != nullptr)
                {
                    polystrncpy(paramValueListNames[idx],
                                formatter(patch, idx).c_str(),
                                kMaxSynthListStringLen);
                }
                else
                {
                    snprintf(paramValueListNames[idx], kMaxSynthListStringLen, "%3.f", (float)idx);
                }
                if (isPreset && twisted_favourites::count() > 0 &&
                    twisted_favourites::has("synth", twPresetKey(idx).c_str()))
                {
                    char* const name = paramValueListNames[idx];
                    memmove(name + 2, name, kMaxSynthListStringLen - 2);
                    name[0] = '*';
                    name[1] = ' ';
                    name[kMaxSynthListStringLen - 1] = 0;
                }
            }

            paramValueListPos =
              std::lround(patch.getParamValue(paramIdx).value_or(param.defaultValue.value_or(0)));
            if (twSavedBase >= 0 && twSavedSelected >= 0)
                paramValueListPos = twSavedBase + twSavedSelected;

            paramValueListPos = clamp<int>(paramValueListPos, 0, length ? length - 1 : 0);
            modelListData.rowHeight = 0;
            modelListData.scrollText = true;
            modelListData.start = paramValueListPos;
            modelListData.length = length;
            modelListData.linesCount = std::min<uint16_t>(length, 14);
            modelListData.params = paramValueListNames;
            modelListData.imageIds = nullptr;

            display.setControlData(modelListControl, &modelListData);

            paramValueMode = kList;
            twCrashCrumb(kCrumbEditorListDone);
            static_assert(kMaxSynthListStringLen == 24, "twListText's entry size");
        }
        else
        {
            paramValueMode = kValue;
        }
    }

    auto range = std::abs(param.maxValue - param.minValue);
    auto value = patch.getParamValue(paramIdx).value_or(param.defaultValue.value_or(0));

    if (paramValueMode == kList)
    {
        paramValueListPos = std::lround(value);
        if (twSavedBase >= 0 && twSavedSelected >= 0 && twIsPresetParam(paramIdx))
            paramValueListPos = twSavedBase + twSavedSelected;

        display.setControlHide(barControl[7]);
        display.setControlShow(modelListControl);
        display.setControlValue(modelListControl, paramValueListPos);
        display.refreshControl(modelListControl);
        display.synchronizeRefresh();
    }
    else if (paramValueMode == kValue)
    {
        int barValue = 0;

        if (range > param.maxValue && param.maxValue == -param.minValue)
        {
            barValue = value * 100.0f / param.maxValue;

            display.setAddControlStyle(barControl[7], controlStyleValueLeftRight_100_100);
            display.setRemoveControlStyle(barControl[7], controlStyleValue_0_100);
        }
        else
        {
            barValue = (value - param.minValue) * 100.0f / range;

            display.setAddControlStyle(barControl[7], controlStyleValue_0_100);
            display.setRemoveControlStyle(barControl[7], controlStyleValueLeftRight_100_100);
        }

        display.setControlValue(barControl[7], barValue);
        display.setControlShow(barControl[7]);
        display.refreshControl(barControl[7]);
        display.setControlHide(modelListControl);
        twShowWave(paramIdx);
        display.synchronizeRefresh();
    }
    else
    {
        display.setControlHide(barControl[7]);
        display.setControlHide(modelListControl);
        display.setControlShow(blankSpaceCover[1]);
        display.refreshControl(blankSpaceCover[1]);
        display.synchronizeRefresh();
        return;
    }

    auto formatter = param.valueFormatter;
    if (twSavedSelected >= 0 && twSavedSelected < static_cast<int>(twSavedNames.size()) &&
        twIsPresetParam(paramIdx))
    {
        snprintf(paramListValues[paramListPos], kMaxSynthListStringLen, "> %s",
                 twSavedNames[twSavedSelected].c_str());
    }
    else if (formatter != nullptr)
    {
        polystrncpy(
          paramListValues[paramListPos], formatter(patch, value).c_str(), kMaxSynthListStringLen);
    }
    else
    {
        snprintf(paramListValues[paramListPos], kMaxSynthListStringLen, "%3.f", value);
    }
}

void cInstrumentEditor::showSynthPatchMacroParamValue(bool refreshList)
{
    if (!isMacroSelected())
    {
        return;
    }

    int syntPartIdx = mtProject.values.lastUsedInstrument - SYNTH_INSTRUMENTS_START_IDX;

    auto& patch = getSynth()->getPatch(syntPartIdx);
    const auto& metadata = patch.getMetadata();

    int macroIdx = sectionIds[sectionListPos];
    if (macroIdx < 0 || macroIdx >= std::ssize(metadata.macros))
    {
        display.setControlHide(barControl[7]);
        display.setControlHide(modelListControl);
        display.synchronizeRefresh();
        return;
    }

    if (refreshList)
    {
        int macroIdx = sectionIds[sectionListPos];
        paramValueMode = kNone;

        if (macroIdx >= 0 && macroIdx < std::ssize(metadata.macros))
        {
            const polysynth::Patch::Metadata::Macro& currentMacro = metadata.macros[macroIdx];

            if (paramListPos == 0)
            {
                paramValueMode = kNone;
                display.setControlText(label[5], "Edit");
                display.refreshControl(label[5]);
            }
            else if (paramListPos == 1)
            {
                paramValueListPos = currentMacro.bipolar ? 1 : 0;
                modelListData.rowHeight = 0;
                modelListData.scrollText = false;
                modelListData.start = paramValueListPos;
                modelListData.length = 2;
                modelListData.linesCount = 2;
                modelListData.params = (char**)OffOnNames;
                modelListData.imageIds = nullptr;

                display.setControlData(modelListControl, &modelListData);

                paramValueMode = kList;
            }
            else if (paramListPos % 2 == 0) // param
            {
                if (paramValueListTextBuff != nullptr)
                {
                    paramValueListTextBuff = nullptr; // Twisted: a fixed buffer (twListText)
                }

                if (paramValueListNames != nullptr)
                {
                    paramValueListNames = nullptr;
                }

                int length = patch.getMetadata().params.size() + 1;

                length = std::min(length, kTwListMax); // Twisted: lists live in external RAM, not the small heap
            paramValueListTextBuff = twListText;
                paramValueListNames = twListNames;

                for (int idx = 0; idx < length; idx++)
                {
                    paramValueListNames[idx] =
                      &paramValueListTextBuff[kMaxSynthListStringLen * idx];

                    if (idx - 1 >= 0)
                    {
                        polystrncpy(paramValueListNames[idx],
                                    getSynth()->getParamFullName(syntPartIdx, idx - 1).c_str(),
                                    kMaxSynthListStringLen);
                    }
                    else
                    {
                        polystrncpy(paramValueListNames[idx], "Unassigned", kMaxSynthListStringLen);
                    }
                }

                int modifierId = paramListPos / 2 - 1;
                const auto* modifier =
                  modifierId >= 0 && modifierId < std::ssize(currentMacro.modifiers)
                    ? &currentMacro.modifiers[modifierId]
                    : nullptr;

                paramValueListPos =
                  modifier != nullptr && modifier->paramId ? *modifier->paramId + 1 : 0;

                paramValueListPos = clamp<int>(paramValueListPos, 0, length ? length - 1 : 0);
                modelListData.rowHeight = 0;
                modelListData.scrollText = true;
                modelListData.start = paramValueListPos;
                modelListData.length = length;
                modelListData.linesCount = std::min<uint16_t>(length, 14);
                modelListData.params = paramValueListNames;
                modelListData.imageIds = nullptr;

                display.setControlData(modelListControl, &modelListData);

                paramValueMode = kList;
            }
            else if (paramListPos % 2 == 1) // amount
            {
                paramValueMode = kValue;
            }
        }
    }

    if (paramValueMode == kList)
    {
        if (paramListPos == 1)
        {
            polystrncpy(paramListValues[paramListPos],
                        metadata.macros[macroIdx].bipolar ? "On" : "Off",
                        kMaxSynthListStringLen);
        }
        else
        {
            if (paramValueListPos > 0)
            {
                polystrncpy(
                  paramListValues[paramListPos],
                  getSynth()->getParamFullName(syntPartIdx, paramValueListPos - 1).c_str(),
                  kMaxSynthListStringLen);
            }
            else
            {
                polystrncpy(paramListValues[paramListPos], "Unassigned", kMaxSynthListStringLen);
            }
        }

        display.setControlHide(barControl[7]);
        display.setControlHide(blankSpaceCover[1]);
        display.setControlShow(modelListControl);
        display.setControlValue(modelListControl, paramValueListPos);
        display.refreshControl(modelListControl);
        display.synchronizeRefresh();
    }
    else if (paramValueMode == kValue)
    {
        int modifierId = paramListPos / 2 - 1;
        int barValue = 50;
        float amount = 0;

        if (modifierId >= 0 && modifierId < kMaxMacroParamMods)
        {
            if (modifierId < std::ssize(metadata.macros[macroIdx].modifiers))
            {
                barValue = (metadata.macros[macroIdx].modifiers[modifierId].amount +
                            metadata.macros[macroIdx].modifiers[modifierId].kMaxAmount) *
                           100.0f /
                           (metadata.macros[macroIdx].modifiers[modifierId].kMaxAmount * 2);
                amount = metadata.macros[macroIdx].modifiers[modifierId].amount;
            }
            snprintf(paramListValues[paramListPos], kMaxSynthListStringLen, "%0.2f", amount);
        }

        display.setAddControlStyle(barControl[7], controlStyleValue_0_100);
        display.setRemoveControlStyle(barControl[7], controlStyleValueLeftRight_100_100);
        display.setControlValue(barControl[7], barValue);
        display.setControlShow(barControl[7]);
        display.refreshControl(barControl[7]);

        display.setControlHide(modelListControl);
        display.setControlHide(blankSpaceCover[1]);
        display.synchronizeRefresh();
    }
    else
    {
        display.setControlHide(barControl[7]);
        display.setControlHide(modelListControl);
        display.setControlShow(blankSpaceCover[1]);
        display.refreshControl(blankSpaceCover[1]);
        display.synchronizeRefresh();
        return;
    }
}
#endif
