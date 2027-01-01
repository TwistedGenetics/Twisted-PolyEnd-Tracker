#include "fileManagerDefs.h"
#include "mtStructs.h"

#include "core/interfacePopups.h"

#include "fileManager.h"
#include "patternEditor/patternEditor.h"
#include "PatternHistory.h"

#include <algorithm>
#include <cstring>
static cPatternEditor* PTE = &patternEditor;

struct strUndoPatternBuffer_Selection
{
    int8_t currentTrack;
    int16_t currentStep;

    int8_t selectState;

    uint8_t editParam_;

    int8_t selectStartTrack;
    int16_t selectStartStep;
    int8_t selectEndTrack;
    int16_t selectEndStep;

    uint8_t patternIndex;
};

// Twisted (TG-088): the memory of 20 patterns, for as many as fit
using UndoHistory = PatternHistory<Sequencer::strPattern, strUndoPatternBuffer_Selection, 17 * sizeof(Sequencer::strPattern)>; // 32 KB back for others: still 70 to 220 changes
__NOINIT(EXTERNAL_RAM) alignas(UndoHistory) static uint8_t undoHistoryMemory[sizeof(UndoHistory)];
__NOINIT(EXTERNAL_RAM) static Sequencer::strPattern undoScratch;
static UndoHistory& undoHistory()
{
    auto& history = *reinterpret_cast<UndoHistory*>(undoHistoryMemory);
    static bool isNew = true;
    if (isNew)
        history.clear();
    isNew = false;
    return history;
}

const uint8_t UNDO_SONG_CAPACITY = 10;
__NOINIT(EXTERNAL_RAM) Sequencer::strPattern undoSongBuffer[UNDO_SONG_CAPACITY];
__NOINIT(EXTERNAL_RAM) uint8_t undoSongBufferIndexes[UNDO_SONG_CAPACITY];

struct strUndoSong
{
    uint8_t nextIndex = 0;       // gdzie jesteśmy w tablicy
    uint8_t storedCount = 0;     // ile razy zrzuciliśmy
    uint8_t redoPossibility = 0; // ile razy zrzuciliśmy
} static undoSong;

static void storePatternSelection(strUndoPatternBuffer_Selection* dest)
{
    memset(dest, 0, sizeof(*dest));
    dest->patternIndex = mtProject.values.actualPattern;
    strTrackerPattern* src = &PTE->trackerPattern;

    dest->editParam_ = PTE->editParam;

    dest->currentTrack = src->actualTrack;
    dest->currentStep = src->actualStep;

    dest->selectState = src->selectState;

    dest->selectStartTrack = src->selectStartTrack;
    dest->selectStartStep = src->selectStartStep;
    dest->selectEndTrack = src->selectEndTrack;
    dest->selectEndStep = src->selectEndStep;
}
static void restorePatternSelection(const strUndoPatternBuffer_Selection* src)
{
    strTrackerPattern* dest = &PTE->trackerPattern;
    const uint8_t maxTracks = getProjectMaxTracks();

    PTE->editParam = src->editParam_;

    dest->actualTrack =
      static_cast<int8_t>(std::min<int>(std::max<int>(src->currentTrack, 0), maxTracks - 1));
    dest->actualStep = src->currentStep;

    if (src->selectState == 2 &&
        (src->selectStartTrack >= maxTracks || src->selectEndTrack >= maxTracks))
    {
        dest->selectState = 1;
        dest->selectStartTrack = dest->actualTrack;
        dest->selectEndTrack = dest->actualTrack;
        dest->selectColumn = 0;
    }
    else
    {
        dest->selectState = src->selectState;
        dest->selectStartTrack = static_cast<int8_t>(
          std::min<int>(std::max<int>(src->selectStartTrack, 0), maxTracks - 1));
        dest->selectEndTrack =
          static_cast<int8_t>(std::min<int>(std::max<int>(src->selectEndTrack, 0), maxTracks - 1));
    }

    dest->selectStartStep = src->selectStartStep;
    dest->selectEndStep = src->selectEndStep;
}
void cFileManager::storePatternUndoRevision()
{
    strUndoPatternBuffer_Selection note;
    storePatternSelection(&note);
    undoHistory().store(*sequencer.getActualPattern(), note);
}

void cFileManager::dropPatternUndoRevision() { undoHistory().drop(); }

const Sequencer::strPattern* cFileManager::getPatternUndoRevision() // until the next call of any of these
{
    (void)undoHistory().last(undoScratch);
    return &undoScratch;
}

void cFileManager::storeSongUndoRevision(uint8_t patternIndex)
{
#ifdef FILEMANAGER_DEBUGLOG
    report("store song undo revision", patternIndex);
#endif
    uint8_t undoIndex = undoSong.nextIndex;
    undoSong.nextIndex += 1;
    if (undoSong.nextIndex == UNDO_SONG_CAPACITY)
    {
        undoSong.nextIndex = 0;
    }

    char patternToLoad[PATCH_SIZE]{ 0 };
    snprintf(patternToLoad, PATCH_SIZE, "Workspace/patterns/pattern_%02d.mtp", patternIndex);
    if (!readPatternFile(patternToLoad, &undoSongBuffer[undoIndex]))
    {
        sequencer.clearPattern(&undoSongBuffer[undoIndex]);
    }

    undoSongBufferIndexes[undoIndex] = patternIndex;
    undoSong.redoPossibility = 0;
    if (undoSong.storedCount < UNDO_SONG_CAPACITY)
    {
        undoSong.storedCount += 1;
    }
#ifdef FILEMANAGER_DEBUGLOG
    char line[82];
    snprintf(line,
             82,
             ">>>pattern %d stored: nextIndex: %d, storedCount: %d, redoPossibility: %d",
             patternIndex,
             undoSong.nextIndex,
             undoSong.storedCount,
             undoSong.redoPossibility);
    report(line);
#endif
}

void cFileManager::undoSongPattern()
{
    if (undoSong.storedCount == 0)
    {
#ifdef FILEMANAGER_DEBUGLOG
        report("no song undo data");
#endif
        mtPopups.show(0, "No undo data :(");
        return;
    }

    uint8_t undoIndex = undoSong.nextIndex;
    if (undoIndex > 0)
    {
        undoIndex -= 1;
    }
    else
    {
        undoIndex = UNDO_SONG_CAPACITY - 1;
    }

#ifdef FILEMANAGER_DEBUGLOG
    report("undo song pattern");
#endif

    char filePath[PATCH_SIZE]{ 0 };
    uint8_t bufferedPatternNumber = undoSongBufferIndexes[undoIndex];
    snprintf(filePath, PATCH_SIZE, "Workspace/patterns/pattern_%02d.mtp", bufferedPatternNumber);

    writePatternFile(filePath, &undoSongBuffer[undoIndex]);
    onPatternFileWritten(bufferedPatternNumber);
    if (updatePatternBitmask(bufferedPatternNumber, &undoSongBuffer[undoIndex]))
    {
        setProjectStructChanged();
        autosaveProjectStruct_ASAP();
    }
    undoSong.nextIndex = undoIndex;
    undoSong.storedCount -= 1;
    undoSong.redoPossibility++; // TODO: make redo work

#ifdef FILEMANAGER_DEBUGLOG
    char line[82];
    snprintf(line,
             82,
             "<<<pattern %d restored: nextIndex: %d, storedCount: %d, redoPossibility: %d",
             bufferedPatternNumber,
             undoSong.nextIndex,
             undoSong.storedCount,
             undoSong.redoPossibility);
    report(line);
#endif
}

static void takePattern(const strUndoPatternBuffer_Selection& note)
{
    *sequencer.getActualPattern() = undoScratch;
    mtProject.values.actualPattern = note.patternIndex;
    restorePatternSelection(&note);
    newFileManager.setActualPatternStructChanged();
}

void cFileManager::undoPattern()
{
    strUndoPatternBuffer_Selection now, then;
    storePatternSelection(&now);
    if (undoHistory().undo(*sequencer.getActualPattern(), now, undoScratch, then))
        takePattern(then);
    else
        mtPopups.show(0, "No undo data.");
}

void cFileManager::redoPattern()
{
    strUndoPatternBuffer_Selection now, then;
    storePatternSelection(&now);
    if (undoHistory().redo(*sequencer.getActualPattern(), now, undoScratch, then))
        takePattern(then);
    else
        mtPopups.show(0, "No redo data.");
}
