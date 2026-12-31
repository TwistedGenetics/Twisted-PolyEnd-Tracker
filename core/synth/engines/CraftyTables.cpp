// Twisted: CRAFTY's wavetable files. Every WAV under /Crafty/Wavetables (sub-folders too) gets a number that
// never changes, kept in /Crafty/TableIndex.txt (one path a line: line n is number n). A CRAFTY patch's
// "Table 1 File" / "Table 2 File" hold those numbers, so saved patches and projects find their tables again.
// The folders are walked in the file manager's idle time in short steps; the names live in external RAM.
//
// TG-111: the list in use stays complete and in order while a new walk goes on, and is replaced only when that walk has
// read everything (TWP-078). A number is given out only once it is safely in the index file (TWP-079).
#ifdef FEATURE_SYNTH

#include "CraftyTables.h"

#include "BrowseStep.h"
#include "Favourites.h"
#include "Platform.h"
#include "Tracker.h"
#include "cr_section_macros.h"
#include "TwistedCrash.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace
{
constexpr const char* kRoot = "/Crafty/Wavetables";
constexpr const char* kIndexFile = "/Crafty/TableIndex.txt";
constexpr int kMax = twisted_tables::kMaxTables;
constexpr uint32_t kPoolBytes = 200 * 1024;
constexpr int kHash = 8192;
constexpr int kMaxFolders = 512;
constexpr uint32_t kFolderPoolBytes = 32 * 1024;
constexpr uint32_t kRewalkMs = 20000;
// one step of the scan, at most
constexpr uint32_t kStepUs = 2000;
constexpr int kStepItems = 24;  // folder entries
constexpr int kStepLines = 64;  // index lines written
constexpr int kStepReads = 4;   // index reads of 1 KB
constexpr int kStepSort = 32;   // files put in order

enum : uint8_t
{
    kPresent = 1, // in the list in use
    kSeen = 2,    // found by the walk under way
};

__NOINIT(EXTERNAL_RAM) char namePool[kPoolBytes];
__NOINIT(EXTERNAL_RAM) uint32_t nameOff[kMax + 1];
__NOINIT(EXTERNAL_RAM) uint16_t hashTab[kHash];
__NOINIT(EXTERNAL_RAM) uint16_t orderMem[2][kMax]; // the list in use, and the next one being made
__NOINIT(EXTERNAL_RAM) uint8_t marks[kMax + 1];
__NOINIT(EXTERNAL_RAM) char folderPool[kFolderPoolBytes];
__NOINIT(EXTERNAL_RAM) uint32_t folderOff[kMaxFolders];
__NOINIT(EXTERNAL_RAM) char lineBuf[1024];
__NOINIT(EXTERNAL_RAM) char indexLine[300]; // a line of the index that goes on in the next read

int count = 0;      // numbers 1..count are in use
int saved = 0;      // numbers 1..saved are in the index file: only these are given out
int current = 0;    // orderMem[current] is the list in use
int listed = 0;     // its files
int nextCount = 0;  // the files of the next list so far
int sortId = 0;
uint32_t poolUsed = 0;
int folders = 0, folderNext = 0;
uint32_t folderUsed = 0;
uint32_t indexPos = 0;   // how much of the index file has been read
uint32_t indexBytes = 0; // its size when it was last read or written: another size is another card's
int indexLen = 0;
bool indexCut = false; // its last line has no end (an interrupted write)
bool indexLoaded = false;
bool writeFailed = false; // no new numbers until the next start
bool folderOpen = false;
bool requested = true;
bool walkedOnce = false;
bool full = false; // more files, folders or names than fit
const char* failed = nullptr;
uint32_t lastWalkMs = 0;

enum class Stage : uint8_t
{
    kIdle,
    kStart,
    kIndex,
    kWalk,
    kSave,
    kSort,
};
Stage stage = Stage::kIdle;

uint32_t nowMs()
{
    return Tracker::getInstance()->getPlatform()->getTimer()->millis();
}
uint32_t nowUs()
{
    return Tracker::getInstance()->getPlatform()->getTimer()->micros();
}

uint32_t hashOf(const char* s)
{
    uint32_t h = 2166136261u;
    for (; *s; s++)
    {
        char c = *s;
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
        h = (h ^ static_cast<uint8_t>(c)) * 16777619u;
    }
    return h;
}

const char* nameOf(int id)
{
    return (id >= 1 && id <= count) ? namePool + nameOff[id] : nullptr;
}

int find(const char* path)
{
    for (uint32_t h = hashOf(path) & (kHash - 1);; h = (h + 1) & (kHash - 1))
    {
        const int id = hashTab[h];
        if (id == 0)
            return 0;
        if (strcasecmp(nameOf(id), path) == 0)
            return id;
    }
}

int add(const char* path)
{
    const uint32_t len = static_cast<uint32_t>(std::strlen(path)) + 1;
    if (len < 2)
        return 0;
    if (count >= kMax || poolUsed + len > kPoolBytes)
    {
        full = true;
        return 0;
    }
    const int id = ++count;
    nameOff[id] = poolUsed;
    std::memcpy(namePool + poolUsed, path, len);
    poolUsed += len;
    marks[id] = 0;
    uint32_t h = hashOf(path) & (kHash - 1);
    while (hashTab[h] != 0)
        h = (h + 1) & (kHash - 1);
    hashTab[h] = static_cast<uint16_t>(id);
    return id;
}

void reset()
{
    count = saved = listed = nextCount = 0;
    poolUsed = 0;
    std::memset(hashTab, 0, sizeof(hashTab));
    std::memset(marks, 0, sizeof(marks));
}

bool isWav(const char* name)
{
    const size_t n = std::strlen(name);
    return n > 4 && strcasecmp(name + n - 4, ".wav") == 0 && name[0] != '.';
}

void pushFolder(const char* rel)
{
    const uint32_t len = static_cast<uint32_t>(std::strlen(rel)) + 1;
    if (folders >= kMaxFolders || folderUsed + len > kFolderPoolBytes)
    {
        full = true;
        return;
    }
    folderOff[folders++] = folderUsed;
    std::memcpy(folderPool + folderUsed, rel, len);
    folderUsed += len;
}

// ------------------------------------------------------------------ the order: by folder, then by name
size_t folderLen(const char* p)
{
    const char* s = std::strrchr(p, '/');
    return s ? static_cast<size_t>(s - p) : 0;
}
int letter(char c) // a sub-folder follows its own folder: '/' comes before every other letter
{
    return c == '/' ? 1 : c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : static_cast<uint8_t>(c);
}
int compareFolders(const char* a, size_t la, const char* b, size_t lb)
{
    for (size_t i = 0; i < la && i < lb; i++)
        if (const int d = letter(a[i]) - letter(b[i]); d != 0)
            return d;
    return la < lb ? -1 : la > lb ? 1 : 0;
}
int comparePaths(const char* a, const char* b)
{
    const size_t la = folderLen(a), lb = folderLen(b);
    const int d = compareFolders(a, la, b, lb);
    return d ? d : strcasecmp(a + la, b + lb);
}
// where this path is, or would be, in the first n files of a list
int positionOf(const uint16_t* list, int n, const char* path)
{
    int lo = 0, hi = n;
    while (lo < hi)
    {
        const int mid = (lo + hi) / 2;
        if (comparePaths(nameOf(list[mid]), path) < 0)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}
const uint16_t* list()
{
    return orderMem[current];
}
bool onCard(int id)
{
    return id >= 1 && id <= count && (marks[id] & kPresent);
}
// the files [first, end) of the folder that this path is in
void folderOf(const char* path, int& first, int& end)
{
    const size_t len = folderLen(path);
    auto bound = [&](bool after)
    {
        int lo = 0, hi = listed;
        while (lo < hi)
        {
            const int mid = (lo + hi) / 2;
            const char* p = nameOf(list()[mid]);
            const int d = compareFolders(p, folderLen(p), path, len);
            if (d < 0 || (after && d == 0))
                lo = mid + 1;
            else
                hi = mid;
        }
        return lo;
    };
    first = bound(false);
    end = bound(true);
}

// ------------------------------------------------------------------ the scan, a step at a time
void closeFolder(FileSystem* fs)
{
    if (folderOpen)
        fs->scanDir_close();
    folderOpen = false;
}

void giveUp(FileSystem* fs, const char* why) // the list in use stays as it is
{
    closeFolder(fs);
    failed = why;
    stage = Stage::kIdle;
    requested = true; // again later
    lastWalkMs = nowMs();
}

uint32_t indexSize(FileSystem* fs)
{
    return fs->exists(kIndexFile) ? static_cast<uint32_t>(fs->getFileSize(kIndexFile)) : 0;
}

void startScan(FileSystem* fs)
{
    if (!fs->exists("/Crafty"))
        fs->mkdir(0, "/Crafty");
    if (!fs->exists(kRoot))
        fs->mkdir(0, kRoot);
    full = false;
    if (indexLoaded && !writeFailed && indexSize(fs) != indexBytes)
        indexLoaded = walkedOnce = false; // another card, or the file was edited: its numbers count
    if (!indexLoaded)
    {
        reset();
        indexPos = 0;
        indexLen = 0;
        indexCut = writeFailed = false;
        indexBytes = indexSize(fs);
        stage = Stage::kIndex;
        return;
    }
    for (int id = 1; id <= count; id++)
        marks[id] &= static_cast<uint8_t>(~kSeen);
    folders = folderNext = 0;
    folderUsed = 0;
    pushFolder("");
    stage = Stage::kWalk;
}

void takeIndexLine()
{
    if (indexLen > 0)
    {
        indexLine[indexLen] = 0;
        if (find(indexLine) == 0) // a repeated line keeps its first number
            add(indexLine);
        indexLen = 0;
    }
}

// the index file: one path a line. Any read that fails gives out no numbers at all
void readIndex(FileSystem* fs)
{
    if (indexPos < indexBytes)
    {
        auto [isOpen, fh] = fs->openFile(kIndexFile, FileSystem::FileOpenMode::kRead);
        bool ok = isOpen;
        if (isOpen)
        {
            ok = fs->seekFile(indexPos, fh);
            for (int k = 0; ok && k < kStepReads && indexPos < indexBytes; k++)
            {
                const int want = static_cast<int>(std::min<uint32_t>(sizeof(lineBuf), indexBytes - indexPos));
                ok = fs->readFile(lineBuf, want, fh) == want;
                for (int i = 0; ok && i < want; i++)
                {
                    const char c = lineBuf[i];
                    if (c == '\n' || c == '\r')
                        takeIndexLine();
                    else if (indexLen < static_cast<int>(sizeof(indexLine)) - 1)
                        indexLine[indexLen++] = c;
                    indexCut = c != '\n' && c != '\r';
                }
                if (ok)
                    indexPos += static_cast<uint32_t>(want);
            }
            fs->closeFile(fh);
        }
        if (!ok)
        {
            reset();
            giveUp(fs, "Index error");
        }
        return;
    }
    takeIndexLine();
    saved = count;
    indexLoaded = true;
    stage = Stage::kStart; // now the folders
}

// some entries of a folder: its WAVs get numbers, its sub-folders wait their turn
void walk(FileSystem* fs)
{
    if (!folderOpen)
    {
        if (folderNext >= folders)
        {
            stage = Stage::kSave;
            return;
        }
        twCrashCrumb(kCrumbTablesWalk);
        const char* rel = folderPool + folderOff[folderNext];
        char path[320];
        snprintf(path, sizeof(path), rel[0] ? "%s/%s" : "%s", kRoot, rel);
        if (!fs->scanDir_open(path))
        {
            giveUp(fs, "Read error");
            return;
        }
        folderOpen = true;
    }
    const char* rel = folderPool + folderOff[folderNext];
    const uint32_t began = nowUs();
    for (int n = 0; n < kStepItems && nowUs() - began < kStepUs; n++)
    {
        char name[300];
        char path[300];
        bool isDir = false, isHid = false;
        const FileSystem::DirRead got = fs->scanDir_next(name, isDir, isHid);
        // Not the same as its end: the rest is still there. (Also when a file was renamed or deleted meanwhile: the card's
        // side then closes the folder, as an open one could not be.)
        if (got == FileSystem::DirRead::kError)
        {
            giveUp(fs, "Read error");
            return;
        }
        if (got == FileSystem::DirRead::kEnd)
        {
            closeFolder(fs);
            folderNext++;
            return;
        }
        if (isHid || name[0] == '.' || name[0] == 0 || (!isDir && !isWav(name)))
            continue;
        if (snprintf(path, sizeof(path), rel[0] ? "%s/%s" : "%s%s", rel, name) >= static_cast<int>(sizeof(path)))
        {
            full = true;
            continue;
        }
        if (isDir)
        {
            pushFolder(path);
            continue;
        }
        int id = find(path);
        if (id == 0 && !writeFailed)
            id = add(path);
        if (id != 0)
            marks[id] |= kSeen;
    }
}

void startSort()
{
    nextCount = 0;
    sortId = 1;
    bool same = true; // most walks find what the last one found
    for (int id = 1; id <= count && same; id++)
        same = id > saved || ((marks[id] & kSeen) != 0) == ((marks[id] & kPresent) != 0);
    if (same)
        sortId = -1;
    stage = Stage::kSort;
}

// the new names, at the end of the index file
void saveNew(FileSystem* fs)
{
    if (saved >= count || writeFailed)
    {
        startSort();
        return;
    }
    auto [isOpen, fh] = fs->openFile(kIndexFile, fs->exists(kIndexFile) ? FileSystem::FileOpenMode::kWriteAppend
                                                                        : FileSystem::FileOpenMode::kWriteCreateNew);
    bool ok = isOpen;
    int id = saved;
    uint32_t wrote = 0;
    if (isOpen)
    {
        if (indexCut) // finish the line that was cut short, or the next name would join it
        {
            ok = fs->writeFile("\r\n", 2, fh) == 2;
            wrote += 2;
        }
        while (ok && id < count && id < saved + kStepLines)
        {
            const char* n = nameOf(++id);
            const int len = static_cast<int>(std::strlen(n));
            ok = fs->writeFile(n, len, fh) == len && fs->writeFile("\r\n", 2, fh) == 2;
            wrote += static_cast<uint32_t>(len) + 2;
        }
        fs->closeFile(fh);
    }
    const uint32_t size = indexSize(fs);
    if (!ok || size != indexBytes + wrote)
    {
        writeFailed = true; // these files stay out of the list: their numbers would not last
        return;
    }
    indexCut = false;
    indexBytes = size;
    saved = id;
}

void sort()
{
    uint16_t* next = orderMem[1 - current];
    if (sortId > 0)
    {
        const uint32_t began = nowUs();
        for (int n = 0; sortId <= saved && n < kStepSort && nowUs() - began < kStepUs; sortId++)
        {
            if (!(marks[sortId] & kSeen))
                continue;
            n++;
            const int at = positionOf(next, nextCount, nameOf(sortId));
            std::memmove(next + at + 1, next + at, static_cast<size_t>(nextCount - at) * sizeof(next[0]));
            next[at] = static_cast<uint16_t>(sortId);
            nextCount++;
        }
        if (sortId <= saved)
            return;
        // complete: it takes the place of the old one at once
        for (int id = 1; id <= count; id++)
            marks[id] = static_cast<uint8_t>(id <= saved && (marks[id] & kSeen) ? kSeen | kPresent : 0);
        current = 1 - current;
        listed = nextCount;
    }
    failed = writeFailed ? "Index not saved" : nullptr;
    walkedOnce = true;
    lastWalkMs = nowMs();
    stage = Stage::kIdle;
}

uint32_t rndState = 0;
uint32_t rnd()
{
    if (rndState == 0)
        rndState = Tracker::getInstance()->getPlatform()->getTimer()->micros() | 1u;
    rndState ^= rndState << 13;
    rndState ^= rndState >> 17;
    rndState ^= rndState << 5;
    return rndState;
}
} // namespace

namespace twisted_tables
{
void requestScan()
{
    requested = true;
}

void service(FileSystem* fs)
{
    switch (stage)
    {
        case Stage::kIdle:
            if (!requested)
                return;
            if ((walkedOnce || failed) && nowMs() - lastWalkMs < kRewalkMs)
                return; // looked very recently: the next request walks again
            requested = false;
            stage = Stage::kStart;
            return;
        case Stage::kStart: startScan(fs); return;
        case Stage::kIndex: readIndex(fs); return;
        case Stage::kWalk: walk(fs); return;
        case Stage::kSave: saveNew(fs); return;
        case Stage::kSort: sort(); return;
    }
}

const char* path(int id)
{
    return nameOf(id);
}

int idOf(const char* path)
{
    return walkedOnce && path && path[0] ? find(path) : 0;
}

int reserve(const char* path)
{
    if (!walkedOnce || scanning() || path == nullptr || path[0] == 0)
        return 0;
    const int id = find(path);
    if (id != 0)
        return id;
    return writeFailed || std::strlen(path) >= sizeof(indexLine) ? 0 : add(path); // the next walk writes it down
}

void rescanNow()
{
    requested = true;
    lastWalkMs = nowMs() - kRewalkMs;
}

int total()
{
    return count;
}

bool isPresent(int id)
{
    return onCard(id);
}

bool known()
{
    return walkedOnce;
}

bool scanning()
{
    return stage != Stage::kIdle || (requested && !failed);
}

const char* trouble()
{
    return failed ? failed : full ? "List full" : nullptr;
}

Place place(int id)
{
    Place p;
    if (!onCard(id))
        return p;
    int first, end;
    folderOf(nameOf(id), first, end);
    p.number = positionOf(list(), listed, nameOf(id)) - first + 1;
    p.count = end - first;
    return p;
}

int stepFile(int id, int delta)
{
    const char* p = nameOf(id);
    if (p == nullptr || listed == 0 || delta == 0)
        return id;
    int first, end;
    folderOf(p, first, end);
    if (first == end)
        return id; // its folder has gone: only another folder can be chosen
    int at = positionOf(list(), listed, p) + delta;
    if (!onCard(id) && delta > 0)
        at--; // the file is missing: its place is already the next one's
    return list()[std::clamp(at, first, end - 1)];
}

int stepFolder(int id, int delta)
{
    if (listed == 0 || delta == 0)
        return id;
    int first = 0, end = 0; // Off: before the first folder
    bool off = nameOf(id) == nullptr;
    if (!off)
        folderOf(nameOf(id), first, end);
    for (; delta > 0; delta--)
    {
        if (end >= listed)
            break;
        off = false;
        first = end;
        int f;
        folderOf(nameOf(list()[first]), f, end);
    }
    for (; delta < 0 && !off; delta++)
    {
        if (first == 0)
        {
            off = true;
            break;
        }
        int e;
        folderOf(nameOf(list()[first - 1]), first, e);
        end = e;
    }
    if (off)
        return 0;
    if (nameOf(id) != nullptr && first < end && onCard(id))
    {
        const int at = positionOf(list(), listed, nameOf(id));
        if (at >= first && at < end)
            return id; // no other folder that way
    }
    return first < listed ? list()[first] : id;
}

int stepFavourite(int id, int delta)
{
    int at = nameOf(id) ? positionOf(list(), listed, nameOf(id)) : -1;
    if (nameOf(id) && !onCard(id) && delta > 0)
        at--;
    const int way = delta > 0 ? 1 : -1;
    int last = id;
    for (at += way; delta != 0 && at >= 0 && at < listed; at += way)
        if (twisted_favourites::has("table", nameOf(list()[at])))
        {
            last = list()[at];
            delta -= way;
        }
    return last;
}

Place placeInFavourites(int id)
{
    Place p;
    for (int i = 0; i < listed; i++)
        if (twisted_favourites::has("table", nameOf(list()[i])))
        {
            p.count++;
            if (list()[i] == id)
                p.number = p.count;
        }
    return p;
}

void shorten(const char* s, size_t n, char* out, size_t outLen)
{
    const size_t room = outLen - 1;
    if (n <= room)
    {
        std::memcpy(out, s, n);
        out[n] = 0;
        return;
    }
    const size_t tail = (room - 1) / 2, head = room - 1 - tail;
    std::memcpy(out, s, head);
    out[head] = '~';
    std::memcpy(out + head + 1, s + n - tail, tail);
    out[room] = 0;
}

void folderText(int id, char* out, size_t outLen)
{
    const char* p = nameOf(id);
    if (p == nullptr)
        snprintf(out, outLen, id <= 0 ? "Off (Bank)" : "-");
    else if (folderLen(p) == 0)
        snprintf(out, outLen, "(Main folder)");
    else
        shorten(p, folderLen(p), out, outLen);
}

void fileText(int id, char* out, size_t outLen)
{
    const char* p = nameOf(id);
    if (p == nullptr)
    {
        if (id <= 0)
            snprintf(out, outLen, "-");
        else
            snprintf(out, outLen, "File %d", id);
        return;
    }
    const size_t from = folderLen(p) ? folderLen(p) + 1 : 0;
    size_t n = std::strlen(p + from);
    if (n > 4 && strcasecmp(p + from + n - 4, ".wav") == 0)
        n -= 4;
    shorten(p + from, n, out, outLen);
}

int random()
{
    return listed > 0 ? list()[rnd() % static_cast<uint32_t>(listed)] : 0;
}

void fullPath(int id, char* out, size_t outLen)
{
    const char* p = nameOf(id);
    snprintf(out, outLen, "%s/%s", kRoot, p ? p : "");
}
#ifdef TWISTED_HOST_TEST
void restart() // a power cycle
{
    stage = Stage::kIdle;
    requested = true;
    indexLoaded = walkedOnce = writeFailed = full = folderOpen = indexCut = false;
    failed = nullptr;
    indexBytes = 0;
    reset();
}
#endif
} // namespace twisted_tables

#endif
