// Twisted (TG-001, 002): "Places" in the Sample Loader: favourite folders and the samples used last, in the files' list
#include "SamplePlaces.h"
#include "sampleImporter.h"

#include "Platform.h"
#include "core/interfacePopups.h"
#include "fileManager.h"
#include "mtPadBoard.h"

#include <algorithm>
#include <cr_section_macros.h>
#include <cstring>

using namespace SamplePlaces;

namespace
{
__NOINIT(EXTERNAL_RAM) Row rows[kRows];
__NOINIT(EXTERNAL_RAM) char* names[kRows + 1];
__NOINIT(EXTERNAL_RAM) char wanted[kPath]; // the sample to stand on when its folder is listed
bool isWanted = false;
int count = 0, at = 0;
int firstUsed = -1, lastUsed = -1; // rows being loaded
char nothing[] = "Nothing here yet";

void show(const char* a, const char* b = nullptr) { mtPopups.show(0, a, b); }
} // namespace

static void placesEnter() { sampleImporter.enterPlace(); }
static void placesAdd() { sampleImporter.addPlace(); }
static void placesRemove() { sampleImporter.removePlace(); }
static void placesClose() { sampleImporter.closePlaces(); }
static void placesUp() { sampleImporter.movePlace(-1); }
static void placesDown() { sampleImporter.movePlace(1); }
static void placesTurn(int16_t value) { sampleImporter.movePlace(interfaceGlobals.invertValForList ? -value : value); }

void cSampleImporter::openPlaces()
{
    if (newFileManager.getStatus() != fmIdle || newFileManager.getCurrentOperation() != fmNoOperation)
    {
        show("The card is busy, try again");
        return;
    }
    playFromPads(INTERFACE_BUTTON_PREVIEW, buttonRelease, -1);
    placesOpen = true;
    autoPreviewWaits = false;
    delayRefreshGUI = false;
    at = 0;

    ip->clearButtonsRange(interfaceButton0, interfaceButton7);
    for (uint8_t b : { interfaceButtonLeft, interfaceButtonRight, interfaceButtonDelete, interfaceButtonShift, interfaceButtonCopy, interfaceButtonPlay })
        ip->clearButton(b);
    ip->setButtonObj(interfaceButton0, buttonPress, placesEnter);
    ip->setButtonObj(interfaceButton1, buttonPress, placesAdd);
    ip->setButtonObj(interfaceButton2, buttonPress, placesRemove);
    ip->setButtonObj(interfaceButton3, buttonPress, placesClose);
    ip->setButtonObj(interfaceButtonInsert, buttonPress, placesEnter);
    ip->setButtonObj(interfaceButtonMiniMiddle, buttonPress, placesEnter);
    ip->setButtonObj(interfaceButtonUp, buttonPress, placesUp);
    ip->setButtonObj(interfaceButtonDown, buttonPress, placesDown);
    ip->setPotObj(interfacePot0, placesTurn);

    titleBar->setTitle("Sample Loader: Places");
    static const char* const text[8][2] = { { "Go there", "" }, { "Add", "Folder" }, { "Remove", "" }, { "Back", "" }, { "", "" }, { "", "" }, { "", "" }, { "", "" } };
    for (int i = 0; i < 8; i++)
    {
        display.setControlText(label[i], text[i][0]);
        display.setControlText2(label[i], text[i][1]);
        display.setControlValue(label[i], text[i][1][0] != 0);
        display.setControlStyle2(label[i], controlStyleCenterX | controlStyleCenterY | controlStyleFont3);
        display.setControlColors(label[i], display.getTheme().activeButtonLabelsColors);
        display.refreshControl(label[i]);
    }
    display.setControlHide(previewVolumeBarControl);
    display.setControlText(explorerLabelControl, "Favourites, then last used");
    display.refreshControl(explorerLabelControl);
    showPlaces();
}

void cSampleImporter::showPlaces()
{
    count = list(platform->getFileSystem(), rows);
    for (int i = 0; i < count; i++)
        names[i] = rows[i].name;
    if (count == 0)
        names[0] = nothing;
    at = std::clamp(at, 0, std::max(count - 1, 0));
    explorerList.start = at;
    explorerList.length = std::max(count, 1);
    explorerList.linesCount = 13;
    explorerList.data = names;
    display.setControlData(explorerListControl, &explorerList);
    display.setControlValue(explorerListControl, at);
    display.refreshControl(explorerListControl);
    display.synchronizeRefresh();
}

void cSampleImporter::movePlace(int value)
{
    at = std::clamp(at + std::clamp(value, -5, 5), 0, std::max(count - 1, 0));
    display.setControlValue(explorerListControl, at);
    display.refreshControl(explorerListControl);
    display.synchronizeRefresh();
}

void cSampleImporter::closePlaces()
{
    placesOpen = false;
    showDefaultScreen();
    setDefaultScreenFunct();
    showFilesTree();
    refreshActionButtons();
}

void cSampleImporter::addPlace() // the folder the list stood on, or else the one it shows
{
    char folder[kPath];
    uint16_t offset = 0;
    if (!newFileManager.folderOfRow(isFolderRow(selectedFile) ? selectedFile : 0, folder, sizeof(folder), offset))
    {
        show("No folder here", "Go to a folder first, then Places");
        return;
    }
    static char name[40]; // drawn later
    snprintf(name, sizeof(name), "%.39s", strrchr(folder, '/'));
    switch (addFavourite(platform->getFileSystem(), folder, offset))
    {
        case Added::yes: show("Favourite folder", name); break;
        case Added::already: show("It is one already", name); break;
        case Added::full: show("16 favourites at most", "Remove one first"); break;
        case Added::notSaved: show("Card error: not saved"); break;
    }
    showPlaces();
}

void cSampleImporter::removePlace()
{
    if (count == 0)
        return;
    const bool favourite = rows[at].favourite;
    if (remove(platform->getFileSystem(), at))
        show("Off the list", favourite ? "The folder itself stays" : "The sample itself stays");
    else
        show("Card error: nothing changed");
    showPlaces();
}

void cSampleImporter::enterPlace()
{
    char path[kPath];
    uint16_t offset = 0;
    bool favourite = false;
    if (count == 0)
        return;
    FileSystem* fs = platform->getFileSystem();
    if (!get(fs, at, path, offset, favourite) || !fs->exists(path))
    {
        show("It is not on this card now");
        return;
    }
    isWanted = !favourite;
    if (!favourite)
    {
        char* const name = strrchr(path, '/');
        snprintf(wanted, sizeof(wanted), "%s", name + 1);
        name[name == path ? 1 : 0] = 0;
    }
    if (!newFileManager.browseTo(path, offset))
    {
        isWanted = false;
        show("The card is busy, try again");
        return;
    }
    selectedFile = 0;
    selectedPlace = 0;
    placesOpen = false;
    showDefaultScreen();
    setDefaultScreenFunct();
    ip->blockAllInputsExcept(interfaceButtonShift);
}

// A folder has been listed: on to the sample that was chosen in Places
void cSampleImporter::standOnWanted()
{
    if (!isWanted)
        return;
    isWanted = false;
    for (uint16_t i = 0; i < locationExplorerCount; i++)
    {
        if (isFileRow(i) && strcmp(explorerRowName(i), wanted) == 0)
        {
            selectedFile = i;
            autoPreviewMoved();
            return;
        }
    }
    show("The sample is not here now");
}

void cSampleImporter::showPreviewLabel(bool shift)
{
    display.setControlText(label[2], shift ? "Auto" : "Preview");
    display.setControlText2(label[2], shift ? (autoPreviewOn ? "Turn off" : "Turn on") : autoPreviewOn ? "Auto" : "");
    display.setControlValue(label[2], shift || autoPreviewOn);
    display.refreshControl(label[2]);
}

void cSampleImporter::switchAutoPreview()
{
    const bool on = !autoPreviewOn;
    autoPreviewWaits = false;
    stopPlayingAll();
    autoPreviewOn = on; // also if the card does not keep it
    const bool kept = setAutoPreview(platform->getFileSystem(), on);
    show(on ? "Auto preview on" : "Auto preview off", kept ? nullptr : "Card error: only until you switch off");
    showPreviewLabel(buttons->isButtonPressed(interfaceButtonShift));
    display.synchronizeRefresh();
}

void cSampleImporter::autoPreviewMoved()
{
    if (!autoPreviewOn || buttons->isButtonPressed(commonPreviewButton)) // held Preview plays each one already
        return;
    stopPlayingAll(); // the last one ends at once
    autoPreviewWaits = true;
    autoPreviewTime = 0;
}

void cSampleImporter::updateAutoPreview()
{
    if (!autoPreviewWaits || autoPreviewTime < 200) // turned fast: none of those on the way
        return;
    if (newFileManager.getStatus() != fmIdle) // the card is busy: a moment later
        return;
    autoPreviewWaits = false;
    if (autoPreviewOn && !placesOpen && selectedPlace == 0 && isFileRow(selectedFile) && !keyboardManager.getState() &&
        !buttons->isButtonPressed(interfaceButtonShift)) // Shift: several are being selected
        playSelectedSdFile(0, MAX_16BIT);
}

void cSampleImporter::loadingSamples(int first, int last)
{
    autoPreviewWaits = false;
    firstUsed = first;
    lastUsed = last;
}

// They are in the project: the first few go on top of the list of samples used last
void cSampleImporter::samplesLoaded()
{
    if (firstUsed < 0)
        return;
    const char* const folder = newFileManager.getExplorerPath();
    const bool root = strcmp(folder, "/") == 0;
    for (int i = std::min(lastUsed, firstUsed + 3); i >= firstUsed; i--)
    {
        char path[kPath];
        if (isFileRow(i) && snprintf(path, sizeof(path), "%s/%s", root ? "" : folder, explorerRowName(i)) < (int)sizeof(path))
            used(platform->getFileSystem(), path, newFileManager.getExplorerOffset());
    }
    firstUsed = -1;
}
