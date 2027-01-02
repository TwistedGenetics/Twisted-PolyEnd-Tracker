#include "TwistedSong.h"

#include "fileManager.h"
#include "PatternTools.h"
#include "fileManagerDefs.h"
#include "mtStructs.h"

#include <algorithm>
#include <cr_section_macros.h>
#include <stddef.h>
#include <string.h>

namespace
{
constexpr char kFileId[4] = { 'T', 'W', 'S', 'G' };
constexpr uint16_t kFileVersion = 2; // 2: block colours added at the end

struct TwistedSongFile
{
    struct Header
    {
        char id[4];
        uint16_t version;
        uint16_t sectionCount;
        uint32_t dataSize;
        uint32_t reserved;
    } header;

    struct Section
    {
        uint8_t startPos;
        char name[TwistedSong::kSectionNameLength + 1];
        uint8_t reserved[2];
    } section[TwistedSong::kMaxSections];

    struct Variation
    {
        uint8_t parent;
        uint8_t reserved[3];
        uint32_t ownMask;
    } variation[PATTERN_INDEX_MAX + 1];

    // version 2 and later
    uint8_t blockColour[PATTERN_INDEX_MAX + 1][kAllTracks / 2];
};

// a version 1 file is everything up to the block colours
constexpr size_t kFileSizeV1 = offsetof(TwistedSongFile, blockColour);

__NOINIT(EXTERNAL_RAM) TwistedSongFile songData;

const char kEmptyText[] = "";
[[maybe_unused]] const char kUnnamedSection[] = "SECTION";
} // namespace

void TwistedSong::init(FileSystem* fileSystem)
{
    this->fileSystem = fileSystem;
    reset();
}

void TwistedSong::reset()
{
    memset(&songData, 0, sizeof(songData));
    memcpy(songData.header.id, kFileId, 4);
    songData.header.version = kFileVersion;
    songData.header.dataSize = sizeof(songData);
}

void TwistedSong::load()
{
    if (!readFile(cWorkspaceTwistedSongFilePath))
    {
        reset();
        writeFile(cWorkspaceTwistedSongFilePath);
    }
}

bool TwistedSong::copyFile(const char* src, const char* dest, bool* written)
{
    bool correct = readFile(src);
    if (!correct)
    {
        reset();
    }
    const bool done = writeFile(dest);
    if (written != nullptr)
    {
        *written = done;
    }
    return correct;
}

bool TwistedSong::readFile(const char* path)
{
    if (fileSystem == nullptr || !fileSystem->exists(path))
    {
        return false;
    }

    auto openFileInfo = fileSystem->openFile(path);
    auto isOpen = std::get<0>(openFileInfo);
    auto file = std::get<1>(openFileInfo);

    if (!isOpen)
    {
        return false;
    }

    memset(&songData, 0, sizeof(songData));
    int32_t readSize = fileSystem->readFile(&songData, sizeof(songData), file);
    fileSystem->closeFile(file);

    bool sizeOk = (songData.header.version == 1 && readSize == (int32_t)kFileSizeV1) ||
                  (songData.header.version == kFileVersion && readSize == (int32_t)sizeof(songData));

    if (!sizeOk || memcmp(songData.header.id, kFileId, 4) != 0 ||
        songData.header.sectionCount > kMaxSections)
    {
        reset();
        return false;
    }

    if (songData.header.version == 1)
    {
        // older file: no colours yet, it's saved as version 2 next time
        memset(songData.blockColour, 0, sizeof(songData.blockColour));
        songData.header.version = kFileVersion;
    }

    for (uint8_t i = 0; i < kMaxSections; i++)
    {
        songData.section[i].name[kSectionNameLength] = 0;
    }

    return true;
}

bool TwistedSong::writeFile(const char* path)
{
    if (fileSystem == nullptr)
    {
        return false;
    }

    memcpy(songData.header.id, kFileId, 4);
    songData.header.version = kFileVersion;
    songData.header.dataSize = sizeof(songData);

    newFileManager.createWorkspaceDirs();

    auto openFileInfo = fileSystem->openFile(path, FileSystem::FileOpenMode::kWriteOpen);
    auto isOpen = std::get<0>(openFileInfo);
    auto file = std::get<1>(openFileInfo);

    if (isOpen)
    {
        const bool done = fileSystem->writeFile(&songData, sizeof(songData), file) == (int32_t)sizeof(songData);
        fileSystem->closeFile(file);
        return done;
    }
    return false;
}

void TwistedSong::save()
{
    writeFile(cWorkspaceTwistedSongFilePath);

    mtProject.values.projectNotSavedFlag |= 1;
    newFileManager.setProjectStructChanged();
}

//==================================================================================== sections

uint8_t TwistedSong::getSectionCount()
{
    return songData.header.sectionCount;
}

int TwistedSong::findSectionStartingAt(uint8_t pos)
{
    for (uint8_t i = 0; i < songData.header.sectionCount; i++)
    {
        if (songData.section[i].startPos == pos)
        {
            return i;
        }
    }
    return -1;
}

const char* TwistedSong::getSectionName(uint8_t sectionIdx)
{
    if (sectionIdx >= songData.header.sectionCount)
    {
        return kEmptyText;
    }
    return songData.section[sectionIdx].name;
}

uint8_t TwistedSong::getSectionStart(uint8_t sectionIdx)
{
    if (sectionIdx >= songData.header.sectionCount)
    {
        return 0;
    }
    return songData.section[sectionIdx].startPos;
}

const char* TwistedSong::getSectionNameForPos(uint8_t pos)
{
    const char* name = kEmptyText;
    for (uint8_t i = 0; i < songData.header.sectionCount; i++)
    {
        if (songData.section[i].startPos <= pos)
        {
            name = songData.section[i].name;
        }
    }
    return name;
}

void TwistedSong::getSectionRange(uint8_t pos, uint8_t songLength, uint8_t* start, uint8_t* end)
{
    uint8_t s = 0;
    uint8_t e = songLength > 0 ? songLength - 1 : 0;

    // sections are kept sorted by start position
    for (uint8_t i = 0; i < songData.header.sectionCount; i++)
    {
        uint8_t sectionStart = songData.section[i].startPos;
        if (sectionStart <= pos)
        {
            s = sectionStart;
        }
        else
        {
            if (sectionStart > 0 && sectionStart - 1 < e)
            {
                e = sectionStart - 1;
            }
            break;
        }
    }

    if (pos > e)
    {
        e = pos;
    }

    *start = s;
    *end = e;
}

void TwistedSong::sortSections()
{
    uint8_t count = songData.header.sectionCount;
    for (uint8_t i = 1; i < count; i++)
    {
        TwistedSongFile::Section tmp = songData.section[i];
        int j = i - 1;
        while (j >= 0 && songData.section[j].startPos > tmp.startPos)
        {
            songData.section[j + 1] = songData.section[j];
            j--;
        }
        songData.section[j + 1] = tmp;
    }
}

bool TwistedSong::setSection(uint8_t pos, const char* name)
{
    int idx = findSectionStartingAt(pos);

    if (idx < 0)
    {
        if (songData.header.sectionCount >= kMaxSections)
        {
            return false;
        }
        idx = songData.header.sectionCount++;
        memset(&songData.section[idx], 0, sizeof(songData.section[idx]));
        songData.section[idx].startPos = pos;
    }

    strncpy(songData.section[idx].name, name, kSectionNameLength);
    songData.section[idx].name[kSectionNameLength] = 0;

    sortSections();
    save();
    return true;
}

void TwistedSong::removeSection(uint8_t pos)
{
    int idx = findSectionStartingAt(pos);
    if (idx < 0)
    {
        return;
    }

    for (uint8_t i = idx; i + 1 < songData.header.sectionCount; i++)
    {
        songData.section[i] = songData.section[i + 1];
    }
    songData.header.sectionCount--;
    save();
}

#if TW_PATTERN_TOOLS // the original Tracker's flash is full
bool TwistedSong::duplicateSection(uint8_t& selected, uint16_t& songLength)
{
    uint8_t start, end;
    getSectionRange(selected, songLength, &start, &end);
    const int size = end - start + 1;
    if (songLength + size > SONG_MAX || songData.header.sectionCount >= kMaxSections)
    {
        return false;
    }

    const int divider = findSectionStartingAt(start);
    for (uint8_t i = 0; i < songData.header.sectionCount; i++)
    {
        if (songData.section[i].startPos > end)
        {
            songData.section[i].startPos += size;
        }
    }
    TwistedSongFile::Section& copy = songData.section[songData.header.sectionCount++];
    memset(&copy, 0, sizeof(copy));
    strcpy(copy.name, divider >= 0 ? songData.section[divider].name : kUnnamedSection);
    copy.startPos = end + 1;
    sortSections();

    uint8_t* playlist = mtProject.song.playlist;
    DISABLE_GLOBAL_INTERRUPTS();
    memmove(&playlist[end + 1 + size], &playlist[end + 1], songLength - end - 1);
    memmove(&playlist[end + 1], &playlist[start], size);
    songLength += size;
    if (songLength < SONG_MAX)
    {
        playlist[songLength] = 0;
    }
    if (mtProject.song.playlistPos > end)
    {
        newFileManager.setSongPos(mtProject.song.playlistPos + size);
    }
    else
    {
        newFileManager.setSongPos(mtProject.song.playlistPos); // what comes next may be another slot now
    }
    ENABLE_GLOBAL_INTERRUPTS();

    selected += size;
    save();
    return true;
}

bool TwistedSong::moveSection(bool later, uint8_t& selected, uint16_t songLength)
{
    // the section and the next one change places
    uint8_t first, middle, last;
    getSectionRange(selected, songLength, &first, &middle);
    if (!later)
    {
        if (first == 0)
        {
            return false;
        }
        getSectionRange(first - 1, songLength, &first, &middle);
    }
    if (middle + 1 >= songLength)
    {
        return false;
    }
    uint8_t next;
    getSectionRange(middle + 1, songLength, &next, &last);
    const int size = middle - first + 1, sizeNext = last - next + 1;

    int a = findSectionStartingAt(first);
    const int b = findSectionStartingAt(next);
    if (b < 0)
    {
        return false;
    }
    if (a < 0) // the slots before the first divider need one when they are no longer first
    {
        if (songData.header.sectionCount >= kMaxSections)
        {
            return false;
        }
        a = songData.header.sectionCount++;
        memset(&songData.section[a], 0, sizeof(songData.section[a]));
        strcpy(songData.section[a].name, kUnnamedSection);
    }
    songData.section[a].startPos = first + sizeNext;
    songData.section[b].startPos = first;
    sortSections();

    auto moved = [&](uint8_t pos) -> uint8_t
    { return pos < first || pos > last ? pos : pos <= middle ? pos + sizeNext : pos - size; };
    uint8_t* playlist = mtProject.song.playlist;
    DISABLE_GLOBAL_INTERRUPTS();
    std::rotate(&playlist[first], &playlist[next], &playlist[last + 1]);
    newFileManager.setSongPos(moved(mtProject.song.playlistPos));
    ENABLE_GLOBAL_INTERRUPTS();

    selected = moved(selected);
    save();
    return true;
}

#endif

int TwistedSong::getRepeats(uint8_t pos, uint16_t songLength, uint8_t* first)
{
    const uint8_t* playlist = mtProject.song.playlist;
    int from = pos, to = pos;
    while (from > 0 && playlist[from - 1] == playlist[pos] && findSectionStartingAt((uint8_t)from) < 0)
    {
        from--;
    }
    while (to + 1 < songLength && playlist[to + 1] == playlist[pos] && findSectionStartingAt((uint8_t)(to + 1)) < 0)
    {
        to++;
    }
    if (first != nullptr)
    {
        *first = (uint8_t)from;
    }
    return to - from + 1;
}

bool TwistedSong::setRepeats(uint8_t& selected, uint16_t& songLength, int count)
{
    uint8_t first;
    const int now = getRepeats(selected, songLength, &first), by = count - now;
    if (count < 1 || (by > 0 && (count > kMaxRepeats || songLength + by > SONG_MAX)))
    {
        return false;
    }
    if (by == 0)
    {
        return true;
    }
    for (uint8_t i = 0; i < songData.header.sectionCount; i++)
    {
        if (songData.section[i].startPos >= first + now)
        {
            songData.section[i].startPos += by;
        }
    }

    uint8_t* playlist = mtProject.song.playlist;
    const int end = first + now, playing = mtProject.song.playlistPos; // end: the slot after the last of them
    DISABLE_GLOBAL_INTERRUPTS();
    memmove(&playlist[end + by], &playlist[end], songLength - end);
    for (int i = end; i < end + by; i++)
    {
        playlist[i] = playlist[first];
    }
    for (int i = songLength + by; i < songLength; i++)
    {
        playlist[i] = 0;
    }
    songLength += by;
    if (songLength < SONG_MAX)
    {
        playlist[songLength] = 0;
    }
    // what plays goes on: after the row at its own slot, in a part that is gone as the last of the row
    newFileManager.setSongPos(playing >= end ? playing + by : std::min(playing, first + count - 1));
    ENABLE_GLOBAL_INTERRUPTS();

    selected = first;
    save();
    return true;
}

void TwistedSong::onSlotInserted(uint8_t newPos)
{
    bool changed = false;
    for (uint8_t i = 0; i < songData.header.sectionCount; i++)
    {
        if (songData.section[i].startPos >= newPos && songData.section[i].startPos < SONG_MAX - 1)
        {
            songData.section[i].startPos++;
            changed = true;
        }
    }

    if (changed)
    {
        save();
    }
}

void TwistedSong::onSlotDeleted(uint8_t deletedPos, uint8_t newSongLength)
{
    bool changed = false;

    for (uint8_t i = 0; i < songData.header.sectionCount; i++)
    {
        if (songData.section[i].startPos > deletedPos)
        {
            songData.section[i].startPos--;
            changed = true;
        }
    }

    // drop dividers that now point past the end or onto the same slot as another
    uint8_t write = 0;
    for (uint8_t read = 0; read < songData.header.sectionCount; read++)
    {
        bool keep = songData.section[read].startPos < newSongLength;
        if (keep && write > 0 && songData.section[write - 1].startPos == songData.section[read].startPos)
        {
            keep = false;
        }

        if (keep)
        {
            if (write != read)
            {
                songData.section[write] = songData.section[read];
            }
            write++;
        }
        else
        {
            changed = true;
        }
    }
    songData.header.sectionCount = write;

    if (changed)
    {
        save();
    }
}

//==================================================================================== variations

uint8_t TwistedSong::getParent(uint8_t pattern)
{
    return songData.variation[pattern].parent;
}

uint32_t TwistedSong::getOwnMask(uint8_t pattern)
{
    return songData.variation[pattern].ownMask;
}

bool TwistedSong::hasChildren(uint8_t pattern)
{
    if (pattern == 0)
    {
        return false;
    }

    for (int i = PATTERN_INDEX_MIN; i <= PATTERN_INDEX_MAX; i++)
    {
        if (songData.variation[i].parent == pattern)
        {
            return true;
        }
    }
    return false;
}

void TwistedSong::link(uint8_t child, uint8_t parent)
{
    if (child == parent || child == 0)
    {
        return;
    }

    // never allow a loop (parent chain reaching the child)
    uint8_t p = parent;
    for (int guard = 0; p != 0 && guard <= PATTERN_INDEX_MAX; guard++)
    {
        if (p == child)
        {
            return;
        }
        p = songData.variation[p].parent;
    }

    songData.variation[child].parent = parent;
    songData.variation[child].ownMask = 0;
    save();
}

void TwistedSong::unlink(uint8_t child)
{
    if (songData.variation[child].parent == kNoParent)
    {
        return;
    }
    songData.variation[child].parent = kNoParent;
    songData.variation[child].ownMask = 0;
    save();
}

void TwistedSong::addOwnMask(uint8_t pattern, uint32_t mask)
{
    uint32_t before = songData.variation[pattern].ownMask;
    songData.variation[pattern].ownMask |= mask;
    if (before != songData.variation[pattern].ownMask)
    {
        save();
    }
}

void TwistedSong::forgetPattern(uint8_t pattern)
{
    bool changed = false;

    if (songData.variation[pattern].parent != kNoParent)
    {
        songData.variation[pattern].parent = kNoParent;
        songData.variation[pattern].ownMask = 0;
        changed = true;
    }

    // children of a forgotten pattern keep their current notes as their own
    for (int i = PATTERN_INDEX_MIN; i <= PATTERN_INDEX_MAX; i++)
    {
        if (songData.variation[i].parent == pattern)
        {
            songData.variation[i].parent = kNoParent;
            songData.variation[i].ownMask = 0;
            changed = true;
        }
    }

    if (changed)
    {
        save();
    }
}

//==================================================================================== block colours

uint8_t TwistedSong::getBlockColour(uint8_t pattern, uint8_t track)
{
    if (track >= kAllTracks)
    {
        return kNoColour;
    }
    uint8_t packed = songData.blockColour[pattern][track / 2];
    return (track & 1) ? (packed >> 4) : (packed & 0x0F);
}

bool TwistedSong::setBlockColour(uint8_t pattern, uint8_t track, uint8_t colour)
{
    if (track >= kAllTracks || pattern == 0 || colour > kBlockColourCount)
    {
        return false;
    }

    uint8_t& packed = songData.blockColour[pattern][track / 2];
    uint8_t before = packed;
    if (track & 1)
    {
        packed = (packed & 0x0F) | (colour << 4);
    }
    else
    {
        packed = (packed & 0xF0) | colour;
    }
    return packed != before;
}

void TwistedSong::copyBlockColours(uint8_t srcPattern, uint8_t srcTrack, uint8_t destPattern,
                                   uint8_t destTrack, uint8_t tracksNum)
{
    bool changed = false;
    for (uint8_t i = 0; i < tracksNum; i++)
    {
        if (srcTrack + i >= kAllTracks || destTrack + i >= kAllTracks)
        {
            break;
        }
        changed |= setBlockColour(destPattern, destTrack + i, getBlockColour(srcPattern, srcTrack + i));
    }

    if (changed)
    {
        save();
    }
}

void TwistedSong::clearBlockColours(uint8_t pattern, uint8_t track, uint8_t tracksNum)
{
    bool changed = false;
    for (uint8_t i = 0; i < tracksNum && track + i < kAllTracks; i++)
    {
        changed |= setBlockColour(pattern, track + i, kNoColour);
    }

    if (changed)
    {
        save();
    }
}

const uint8_t* TwistedSong::getBlockColourTable()
{
    return &songData.blockColour[0][0];
}

void TwistedSong::saveChanges()
{
    save();
}
