#include "MoreSlices.h"

#include "core/interfacePopups.h"
#include "fileManager.h"
#include "fileManagerDefs.h"
#include "fileManager/FileRecovery.h"

#include <algorithm>
#include <cr_section_macros.h>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace MoreSlices
{
#ifdef PLATFORM_IMX
namespace
{
constexpr int kMore = MAX_SLICE_NUMBER - kFileSlices;
struct Entry
{
    uint8_t instrument, count, selected, rest;
    uint32_t mark; // of the first 48
    uint16_t slice[kMore];
};
static_assert(sizeof(Entry) == 8 + 2 * kMore);
// For each instrument what it has (a count of 48: no more, although it had) and, while its file may still be the one before, also what it had: a power cut between the
// two files costs nothing
struct File
{
    char id[4]; // TWSL
    uint8_t version, entries, more, rest;
    uint32_t check; // of the entries
};
static_assert(sizeof(File) == 12);
constexpr int kMostEntries = 2 * kSampleInstrumentsCount;
static_assert(sizeof(File) + kMostEntries * sizeof(Entry) <= sizeof(Sequencer::strPattern));

uint32_t sum(const void* data, size_t size, uint32_t h = 2166136261u)
{
    for (const auto* b = static_cast<const uint8_t*>(data); size > 0; size--)
        h = (h ^ *b++) * 16777619u;
    return h;
}
uint32_t markOf(const strInstrument& in) { return sum(in.slices, sizeof(in.slices), in.sample.length * 2654435761u ^ 2166136261u); }

Entry entryOf(int i)
{
    const strProjectInstrument& in = mtProject.instrument[i];
    Entry e{ static_cast<uint8_t>(i), in.sliceNumber, in.selectedSlice, 0, markOf(in), {} };
    for (int k = kFileSlices; k < in.sliceNumber; k++)
        e.slice[k - kFileSlices] = in.moreSlices[k - kFileSlices];
    return e;
}
bool valid(const Entry& e)
{
    if (e.instrument >= kSampleInstrumentsCount || e.count < kFileSlices || e.count > MAX_SLICE_NUMBER || e.selected >= e.count)
        return false;
    for (int k = 1; k < e.count - kFileSlices; k++)
        if (e.slice[k] < e.slice[k - 1])
            return false;
    return true;
}
bool take(int i, const Entry& e)
{
    strProjectInstrument& in = mtProject.instrument[i];
    if (!in.isActive || in.sliceNumber < kFileSlices || e.mark != markOf(in) || !valid(e) || (e.count > kFileSlices && e.slice[0] < in.slices[kFileSlices - 1]))
        return false;
    memcpy(in.moreSlices, e.slice, sizeof(e.slice));
    in.sliceNumber = e.count;
    in.selectedSlice = e.selected;
    in.name[2] = 0; // it has them
    return true;
}

enum class Found : uint8_t { kNone, kWhole, kDamaged, kUnreadable };
// kDamaged: read to its end, and it is not what was written, or from another version. kUnreadable: the card did not give it;
// it may be whole, so nothing may be written over it. n: entries
Found read(const char* path, Entry* to, int most, int& n)
{
    n = 0;
    FileSystem* fs = newFileManager.getFileSystem();
    if (!fs->exists(path))
        return Found::kNone;
    const size_t length = fs->getFileSize(path);
    auto [open, file] = fs->openFile(path);
    if (!open)
        return Found::kUnreadable;
    File f{};
    const int32_t head = fs->readFile(&f, sizeof(f), file);
    Found found = head == (int32_t)sizeof(f) ? Found::kWhole : length < sizeof(f) && head >= 0 ? Found::kDamaged : Found::kUnreadable;
    const size_t size = f.entries * sizeof(Entry);
    if (found == Found::kWhole && (memcmp(f.id, "TWSL", 4) != 0 || f.version != 1 || f.more != kMore || f.entries > most || length != sizeof(f) + size))
        found = Found::kDamaged;
    if (found == Found::kWhole)
        found = fs->readFile(to, size, file) != (int32_t)size ? Found::kUnreadable : sum(to, size) != f.check ? Found::kDamaged : Found::kWhole;
    fs->closeFile(file);
    n = found == Found::kWhole ? f.entries : 0;
    return found;
}
bool write(const char* path, uint8_t* buffer, int entries) // the entries are in the buffer already, behind the head
{
    File f{ { 'T', 'W', 'S', 'L' }, 1, static_cast<uint8_t>(entries), kMore, 0, sum(buffer + sizeof(File), entries * sizeof(Entry)) };
    memcpy(buffer, &f, sizeof(f));
    return FileRecovery::replaceFile(newFileManager.getFileSystem(), path, buffer, sizeof(File) + entries * sizeof(Entry));
}
Entry* entriesIn(uint8_t* buffer) { return reinterpret_cast<Entry*>(buffer + sizeof(File)); }
bool any = false; // the workspace has the file
__NOINIT(EXTERNAL_RAM) uint32_t inFile[kSampleInstrumentsCount]; // the mark of each instrument's file in the workspace

bool pathBeside(const char* pti, char* to, int size) // the same name, .slices
{
    while (*pti == '/')
        pti++;
    const size_t n = strlen(pti);
    if (n > 4 && strcasecmp(pti + n - 4, ".pti") == 0)
        return snprintf(to, size, "%.*s.slices", static_cast<int>(n) - 4, pti) < size;
    return false;
}
} // namespace

namespace
{
const char* const kWhy[] = { "The file with the others is missing", "Its slices were changed elsewhere", "The file with the others is damaged", "The card can't read the others" };
void tell(int i, Found found)
{
    static char text[40]; // drawn later
    snprintf(text, sizeof(text), "Instrument %d: only 48 slices", i + 1);
    mtPopups.show(0, text, kWhy[static_cast<int>(found)]);
}
void tellNotSaved()
{
    mtPopups.show(0, "Slices 49 to 64 not saved", "Card full or faulty. Nothing was replaced");
}
bool lacksMore(const strInstrument& in) { return in.isActive && in.sliceNumber == kFileSlices && in.name[2] == kHasMore; }

// A damaged file is kept for a look, and what memory still has of all instruments begins a new one
int fromMemory(Entry* list, int except)
{
    FileSystem* fs = newFileManager.getFileSystem();
    char aside[sizeof(cWorkspaceMoreSlicesFilePath) + 4];
    snprintf(aside, sizeof(aside), "%s.bad", cWorkspaceMoreSlicesFilePath);
    if (!fs->exists(aside))
        fs->rename(cWorkspaceMoreSlicesFilePath, aside);
    int n = 0;
    for (int k = 0; k < kSampleInstrumentsCount; k++)
        if (k != except && mtProject.instrument[k].isActive && mtProject.instrument[k].sliceNumber > kFileSlices)
            list[n++] = entryOf(k);
    return n;
}
} // namespace

bool beforeSave(int i)
{
    if (i < 0 || i >= kSampleInstrumentsCount)
        return true;
    strProjectInstrument& in = mtProject.instrument[i];
    if (in.sliceNumber != kFileSlices || markOf(in) != inFile[i])
        in.name[2] = 0; // other slices than those that lack their rest. Above 48 writeInstrumentToFileStruct() says so itself
    if (in.sliceNumber <= kFileSlices && !any)
        return true;
    uint8_t* const whole = reinterpret_cast<uint8_t*>(newFileManager.getScratchPattern()); // 16 KB, within this call only
    Entry* const list = entriesIn(whole);
    int n = 0;
    const Found found = any ? read(cWorkspaceMoreSlicesFilePath, list, kMostEntries, n) : Found::kNone;
    if (found == Found::kUnreadable)
    {
        if (in.sliceNumber <= kFileSlices)
            return true; // its old entry fits nothing any more, or is still right
        tellNotSaved();
        return false;
    }
    int mine = 0, last = -1, fits = -1;
    if (found == Found::kDamaged)
        n = fromMemory(list, i);
    for (int k = 0; k < n; k++)
        if (list[k].instrument == i)
        {
            mine++;
            last = k;
            fits = list[k].mark == inFile[i] ? k : fits;
        }
    // Below 48 no entry can fit it, so the old one may stay: the file that it belongs to is still there
    if (found != Found::kDamaged && (in.sliceNumber < kFileSlices || (in.sliceNumber == kFileSlices && (mine == 0 || lacksMore(in)))))
        return true;
    const bool add = in.sliceNumber > kFileSlices || (in.sliceNumber == kFileSlices && mine != 0);
    const Entry now = entryOf(i);
    if (found == Found::kWhole && last >= 0 && memcmp(&list[last], &now, sizeof(now)) == 0)
        return true;
    int to = 0; // out with all of it but that of the file as it is now, then the new one behind that
    for (int k = 0; k < n; k++)
        if (list[k].instrument != i || k == fits)
            list[to++] = list[k];
    n = to;
    if (add && n < kMostEntries)
        list[n++] = now;
    if (!write(cWorkspaceMoreSlicesFilePath, whole, n))
    {
        if (in.sliceNumber <= kFileSlices && found != Found::kDamaged)
        {
            // Only a longer row that it no longer has would stay, and come back: the instrument must wait as well
            tellNotSaved();
            return false;
        }
        if (in.sliceNumber <= kFileSlices)
            return true;
        tellNotSaved();
        return false;
    }
    any = true;
    return true;
}

void saved(int i) { inFile[i] = markOf(mtProject.instrument[i]); }

void reloaded(int i)
{
    saved(i);
    Entry* const list = reinterpret_cast<Entry*>(newFileManager.getScratchPattern());
    int n = 0;
    const Found found = any ? read(cWorkspaceMoreSlicesFilePath, list, kMostEntries, n) : Found::kNone;
    for (int k = 0; k < n; k++)
        if (list[k].instrument == i)
            (void)take(i, list[k]); // the last one that fits
    if (lacksMore(mtProject.instrument[i]))
        tell(i, found);
}

void opened()
{
    for (int i = 0; i < kSampleInstrumentsCount; i++)
        saved(i);
    Entry* const list = reinterpret_cast<Entry*>(newFileManager.getScratchPattern());
    int n = 0;
    const Found found = read(cWorkspaceMoreSlicesFilePath, list, kMostEntries, n);
    any = found != Found::kNone;
    for (int k = 0; k < n; k++)
        if (list[k].instrument < kSampleInstrumentsCount)
            (void)take(list[k].instrument, list[k]);
    for (int i = 0; i < kSampleInstrumentsCount; i++)
        if (lacksMore(mtProject.instrument[i]))
        {
            tell(i, found);
            break;
        }
}

bool exportBegins(int i, const char* pti)
{
    char path[kMaxFilePathLen + 1];
    if (!pathBeside(pti, path, sizeof(path)))
        return mtProject.instrument[i].sliceNumber <= kFileSlices; // no place for the others: no export that lacks them
    alignas(4) uint8_t buffer[sizeof(File) + 2 * sizeof(Entry)];
    Entry* const list = entriesIn(buffer);
    int n = 0;
    Entry before[2];
    const Found found = read(path, before, 2, n);
    if (mtProject.instrument[i].sliceNumber <= kFileSlices && found == Found::kNone)
        return true;
    if (found == Found::kUnreadable)
    {
        tellNotSaved();
        return false;
    }
    int to = 0;
    if (n > 0)
        list[to++] = before[n - 1]; // that of the .pti which is there now
    list[to++] = entryOf(i); // a count of 48 or less: no more, although the earlier one had
    list[to - 1].instrument = 0;
    if (write(path, buffer, to))
        return true;
    tellNotSaved();
    return false;
}

void exported(int i, const char* pti)
{
    char path[kMaxFilePathLen + 1];
    if (mtProject.instrument[i].sliceNumber <= kFileSlices && pathBeside(pti, path, sizeof(path)) && newFileManager.getFileSystem()->exists(path))
        newFileManager.getFileSystem()->remove(path); // if not: it says the same
}

void imported(int i, const char* pti)
{
    char path[kMaxFilePathLen + 1];
    Entry e[2];
    int n = 0;
    Found found = Found::kNone;
    if (pathBeside(pti, path, sizeof(path)))
        found = read(path, e, 2, n);
    for (int k = 0; k < n; k++)
        (void)take(i, e[k]);
    if (lacksMore(mtProject.instrument[i]))
        tell(i, found);
}

bool toProject(const char* path, bool afterwards)
{
    FileSystem* fs = newFileManager.getFileSystem();
    uint8_t* const whole = reinterpret_cast<uint8_t*>(newFileManager.getScratchPattern());
    constexpr size_t kPart = (sizeof(File) + kMostEntries * sizeof(Entry) + 31) / 32 * 32;
    static_assert(3 * kPart <= sizeof(Sequencer::strPattern));
    Entry* const list = entriesIn(whole);
    Entry* const theirs = reinterpret_cast<Entry*>(whole + kPart);
    Entry* const here = reinterpret_cast<Entry*>(whole + 2 * kPart);
    int n = 0, had = 0, mine = 0;
    if (!afterwards)
    {
        const Found found = read(path, theirs, kMostEntries, had);
        if (found == Found::kUnreadable)
        {
            tellNotSaved();
            return false;
        }
        for (int i = 0; i < kSampleInstrumentsCount; i++) // the last of each
        {
            int last = -1;
            for (int k = 0; k < had; k++)
                last = theirs[k].instrument == i ? k : last;
            if (last >= 0)
                list[n++] = theirs[last];
        }
    }
    const Found found = read(cWorkspaceMoreSlicesFilePath, here, kMostEntries, mine);
    bool more = false;
    for (int i = 0; i < kSampleInstrumentsCount; i++)
    {
        const strProjectInstrument& in = mtProject.instrument[i];
        Entry e;
        bool there = false;
        if (in.isActive && in.sliceNumber >= kFileSlices && !lacksMore(in) && markOf(in) == inFile[i]) // as in the workspace's file
        {
            e = entryOf(i);
            there = true;
        }
        for (int k = 0; k < mine && !there; k++)
            if (here[k].instrument == i && here[k].mark == inFile[i])
            {
                e = here[k];
                there = true;
            }
        if (!there || (e.count <= kFileSlices && afterwards))
            continue;
        list[n++] = e;
        more |= e.count > kFileSlices;
    }
    (void)found;
    if (afterwards ? n == 0 : !more && had == 0)
        return !fs->exists(path) || fs->remove(path);
    if (write(path, whole, n))
        return true;
    if (!afterwards)
        tellNotSaved();
    return false;
}

bool fromProject(const char* path)
{
    FileSystem* fs = newFileManager.getFileSystem();
    if (fs->exists(cWorkspaceMoreSlicesFilePath) && !fs->remove(cWorkspaceMoreSlicesFilePath))
        return false;
    if (!fs->exists(path))
        return true;
    uint8_t* const whole = reinterpret_cast<uint8_t*>(newFileManager.getScratchPattern());
    const size_t most = sizeof(Sequencer::strPattern), size = std::min(fs->getFileSize(path), most); // as it is, also a damaged one: opened() says so
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    const bool ok = fs->readFile(whole, size, file) == (int32_t)size;
    fs->closeFile(file);
    return ok && FileRecovery::replaceFile(fs, cWorkspaceMoreSlicesFilePath, whole, size);
}

void warn(int before, int now)
{
    if (before <= kFileSlices && now > kFileSlices)
        mtPopups.show(0, "More than 48 slices", "Older firmware plays only the first 48");
}
#else
bool beforeSave(int) { return true; }
void saved(int) {}
void opened() {}
void reloaded(int) {}
bool exportBegins(int, const char*) { return true; }
void exported(int, const char*) {}
void imported(int, const char*) {}
bool toProject(const char*, bool) { return true; }
bool fromProject(const char*) { return true; }
void warn(int, int) {}
#endif
} // namespace MoreSlices
