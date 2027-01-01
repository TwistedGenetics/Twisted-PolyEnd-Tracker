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
    return true;
}

// Returns how many entries, 0: none, or damaged
int read(const char* path, Entry* to, int most)
{
    FileSystem* fs = newFileManager.getFileSystem();
    if (!fs->exists(path))
        return 0;
    auto [open, file] = fs->openFile(path);
    if (!open)
        return 0;
    File f{};
    bool ok = fs->readFile(&f, sizeof(f), file) == (int32_t)sizeof(f) && memcmp(f.id, "TWSL", 4) == 0 && f.version == 1 && f.more == kMore && f.entries <= most;
    const size_t size = f.entries * sizeof(Entry);
    ok = ok && fs->readFile(to, size, file) == (int32_t)size && sum(to, size) == f.check;
    fs->closeFile(file);
    return ok ? f.entries : 0;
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

void beforeSave(int i)
{
    if (i < 0 || i >= kSampleInstrumentsCount || (mtProject.instrument[i].sliceNumber <= kFileSlices && !any))
        return;
    uint8_t* const whole = reinterpret_cast<uint8_t*>(newFileManager.getScratchPattern()); // 16 KB, within this call only
    Entry* const list = entriesIn(whole);
    int n = any ? read(cWorkspaceMoreSlicesFilePath, list, kMostEntries) : 0;
    int mine = 0, last = -1, fits = -1;
    for (int k = 0; k < n; k++)
        if (list[k].instrument == i)
        {
            mine++;
            last = k;
            fits = list[k].mark == inFile[i] ? k : fits;
        }
    // Below 48 no entry can fit it, so the old one may stay: the file that it belongs to is still there
    if (mtProject.instrument[i].sliceNumber < kFileSlices || (mtProject.instrument[i].sliceNumber == kFileSlices && mine == 0))
        return;
    const Entry now = entryOf(i);
    if (last >= 0 && memcmp(&list[last], &now, sizeof(now)) == 0)
        return;
    int to = 0; // out with all of it but that of the file as it is now, then the new one behind that
    for (int k = 0; k < n; k++)
        if (list[k].instrument != i || k == fits)
            list[to++] = list[k];
    n = to;
    if (n < kMostEntries)
        list[n++] = now;
    any = true;
    (void)write(cWorkspaceMoreSlicesFilePath, whole, n);
}

void saved(int i) { inFile[i] = markOf(mtProject.instrument[i]); }

void reloaded(int i)
{
    saved(i);
    Entry* const list = reinterpret_cast<Entry*>(newFileManager.getScratchPattern());
    for (int k = 0, n = any ? read(cWorkspaceMoreSlicesFilePath, list, kMostEntries) : 0; k < n; k++)
        if (list[k].instrument == i)
            (void)take(i, list[k]); // the last one that fits
}

void opened()
{
    for (int i = 0; i < kSampleInstrumentsCount; i++)
        saved(i);
    any = newFileManager.getFileSystem()->exists(cWorkspaceMoreSlicesFilePath);
    if (!any)
        return;
    Entry* const list = reinterpret_cast<Entry*>(newFileManager.getScratchPattern());
    const int n = read(cWorkspaceMoreSlicesFilePath, list, kMostEntries);
    bool had[kSampleInstrumentsCount] = {}, done[kSampleInstrumentsCount] = {};
    for (int k = 0; k < n; k++)
    {
        const int i = list[k].instrument;
        if (i >= kSampleInstrumentsCount)
            continue;
        had[i] |= mtProject.instrument[i].isActive && mtProject.instrument[i].sliceNumber == kFileSlices;
        done[i] = take(i, list[k]) || done[i];
    }
    for (int i = 0; i < kSampleInstrumentsCount; i++)
        if (had[i] && !done[i])
        {
            static char text[40]; // drawn later
            snprintf(text, sizeof(text), "Instrument %d: only 48 slices", i + 1);
            mtPopups.show(0, text, "Its file was changed elsewhere, or not saved");
            break;
        }
}

bool exported(int i, const char* pti)
{
    char path[kMaxFilePathLen + 1];
    if (!pathBeside(pti, path, sizeof(path)))
        return true;
    FileSystem* fs = newFileManager.getFileSystem();
    if (mtProject.instrument[i].sliceNumber <= kFileSlices)
        return !fs->exists(path) || fs->remove(path); // of an older export of this name
    alignas(4) uint8_t buffer[sizeof(File) + sizeof(Entry)];
    entriesIn(buffer)[0] = entryOf(i);
    return write(path, buffer, 1);
}

void imported(int i, const char* pti)
{
    char path[kMaxFilePathLen + 1];
    Entry e;
    if (pathBeside(pti, path, sizeof(path)) && read(path, &e, 1) == 1)
        (void)take(i, e);
}

void warn(int before, int now)
{
    if (before <= kFileSlices && now > kFileSlices)
        mtPopups.show(0, "More than 48 slices", "Older firmware plays only the first 48");
}
#else
void beforeSave(int) {}
void saved(int) {}
void opened() {}
void reloaded(int) {}
bool exported(int, const char*) { return true; }
void imported(int, const char*) {}
void warn(int, int) {}
#endif
} // namespace MoreSlices
