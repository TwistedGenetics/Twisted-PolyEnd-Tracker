// Twisted: TG-065 Batch Normalisation. With several WAV files selected in the Sample Loader, the Import button (which
// takes one file only) writes normalised copies of them to a folder "Normalised" beside them. The originals are only
// read, and a file that is in that folder already is left alone.

#include "sampleImporter.h"

#include "Platform.h"
#include "core/interfacePopups.h"
#include "fileManager.h"
#include "fileManagerDefs.h"
#include "fileTransfer.h"
#include "mtPadBoard.h"
#include "mtSequencer.h"
#include "util_string.h"
#include "wavNormalise.h"

#include <cr_section_macros.h>
#include <cstdio>

extern uint8_t externalRamFileManagerBuffL[READ_WRITE_BUFOR_SIZE];
static_assert(READ_WRITE_BUFOR_SIZE % 12 == 0, "whole samples only");

namespace
{
typedef WavNormaliser<FileSystem> Normaliser;
constexpr int kPath = 520; // the explorer's longest path, the folder and a name

__NOINIT(EXTERNAL_RAM) char from[kPath], temporary[kPath], to[kPath], folder[kPath];
__NOINIT(EXTERNAL_RAM) char text[3][40];
Normaliser normaliser;
bool active = false;
uint16_t row, lastRow, firstRow;
uint8_t written, left, failed;

void say(const char* a, const char* b = nullptr)
{
    if (b != nullptr)
        mtPopups.show(0, a, b);
    else
        mtPopups.show(0, a);
}
} // namespace

bool cSampleImporter::isBatchSelected()
{
    return isFileRow(selectedFile) && getSelectionEnd(listFiles) > getSelectionStart(listFiles);
}

void cSampleImporter::startNormalise()
{
    if (active || !isBatchSelected())
        return;
    if (sequencer.getSeqState() != Sequencer::SEQ_STATE_STOP)
        return say("Stop playback first");
    if (newFileManager.getStatus() != fmIdle || newFileManager.getCurrentOperation() != fmNoOperation)
        return say("The card is busy, try again");

    playFromPads(INTERFACE_BUTTON_PREVIEW, buttonRelease, -1);
    const char* path = newFileManager.getExplorerPath();
    const size_t n = strlen(path);
    snprintf(folder, sizeof(folder), "%s%sNormalised", path, n > 0 && path[n - 1] == '/' ? "" : "/");
    platform->getFileSystem()->mkdir(0, folder);

    firstRow = row = (uint16_t)getSelectionStart(listFiles);
    lastRow = (uint16_t)getSelectionEnd(listFiles);
    written = left = failed = 0;
    active = true;
    ip->blockAllInputs();
}

// True while it works. One block at a time, so that the screen and the sound keep running.
bool cSampleImporter::updateNormalise()
{
    if (!active)
        return false;
    if (normaliser.busy())
    {
        normaliser.step(externalRamFileManagerBuffL, READ_WRITE_BUFOR_SIZE);
        if (normaliser.busy())
            return true;
    }

    switch (normaliser.state())
    {
        case Normaliser::State::done: written++; break;
        case Normaliser::State::exists:
        case Normaliser::State::silent:
        case Normaliser::State::unsupported: left++; break;
        case Normaliser::State::failed: failed++; break;
        default: break;
    }
    normaliser.cancel();

    if (row <= lastRow)
    {
        const char* name = isFileRow(row) ? explorerRowName(row) : nullptr;
        snprintf(text[0], sizeof(text[0]), "Normalising %d of %d", row - firstRow + 1, lastRow - firstRow + 1);
        say(text[0]);
        row++;
        if (name == nullptr || !hasFileExtension(name, "wav") ||
            strlen(folder) + strlen(name) + 8 >= (size_t)kPath)
        {
            left++;
            return true;
        }
        const char* path = newFileManager.getExplorerPath();
        const size_t n = strlen(path);
        snprintf(from, sizeof(from), "%s%s%s", path, n > 0 && path[n - 1] == '/' ? "" : "/", name);
        snprintf(to, sizeof(to), "%s/%s", folder, name);
        snprintf(temporary, sizeof(temporary), "%s/copy.part", folder);
        normaliser.start(platform->getFileSystem(), from, temporary, to);
        return true;
    }

    active = false;
    ip->unblockAllInputs();
    snprintf(text[1], sizeof(text[1]), "%d written to Normalised", written);
    if (failed > 0)
        snprintf(text[2], sizeof(text[2]), "%d failed: check the card", failed);
    else
        snprintf(text[2], sizeof(text[2]), "%d left out", left);
    say(text[1], failed + left > 0 ? text[2] : nullptr);
    if (newFileManager.browseSdCard(nullptr)) // shows the new folder
        ip->blockAllInputs();
    return false;
}

void cSampleImporter::cancelNormalise()
{
    normaliser.cancel();
    active = false;
}
