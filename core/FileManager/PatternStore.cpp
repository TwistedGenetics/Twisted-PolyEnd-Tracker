#include "PatternStore.h"

#if TW_PATTERN_TOOLS

#include "SdPaths.h"
#include "breakLab/breakLabMemory.h"
#include "fileManager.h"
#include "fileManagerDefs.h"

#include <cstdio>
#include <cstring>
#include <tuple>

namespace PatternStore
{
namespace
{
using PatternTools::Area;
using PatternTools::Pattern;
constexpr char kClipFolder[] = "Pattern Clips";
struct Head
{
    char id[4]; // TWPT
    uint8_t version, rest[3];
    Area held;
    uint32_t size, check; // of the pattern; check: also of the fields above
};
static_assert(sizeof(Head) == 20);
uint64_t used[3] = {};
int slotsOf(Shelf shelf) { return shelf == Shelf::frozen ? kFrozen : kSlots; }

uint32_t checkOf(const Head& h, const Pattern& p)
{
    uint32_t sum = 2166136261u;
    const auto add = [&sum](const void* data, size_t n)
    {
        for (const auto* b = static_cast<const uint8_t*>(data); n > 0; n--)
            sum = (sum ^ *b++) * 16777619u;
    };
    add(&h, offsetof(Head, check));
    add(&p, sizeof(p));
    return sum;
}

using Path = char[PATCH_SIZE + 32];
void pathOf(Path& to, Shelf shelf, int slot, const char* project, const char* end = "")
{
    if (shelf == Shelf::clips)
        snprintf(to, sizeof(Path), "%s/Clip %d.twp%s", kClipFolder, slot + 1, end);
    else
        snprintf(to, sizeof(Path), shelf == Shelf::frozen ? "%s/patterns/frozen_%d%s" : "%s/patterns/snapshot_%d%s", project, slot + 1, end);
}

bool readHead(FileSystem* fs, const char* path, Head& h)
{
    if (!fs->exists(path))
        return false;
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    const bool ok = fs->readFile(&h, sizeof(h), file) == (int32_t)sizeof(h);
    fs->closeFile(file);
    return ok;
}

bool read(FileSystem* fs, const char* path, Pattern& to, Area& held)
{
    if (!fs->exists(path))
        return false;
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    Head h;
    bool ok = fs->readFile(&h, sizeof(h), file) == (int32_t)sizeof(h) && memcmp(h.id, "TWPT", 4) == 0 && h.version == 1 && h.size == sizeof(Pattern);
    ok = ok && fs->readFile(&to, sizeof(to), file) == (int32_t)sizeof(to);
    fs->closeFile(file);
    ok = ok && h.check == checkOf(h, to) && h.held.firstTrack <= h.held.lastTrack && h.held.lastTrack < kAllTracks && h.held.firstStep <= h.held.lastStep &&
         h.held.lastStep <= Sequencer::MAXSTEP;
    if (ok)
        held = h.held;
    return ok;
}
} // namespace

void open(Shelf shelf)
{
    FileSystem* fs = newFileManager.getFileSystem();
    uint64_t& u = used[(int)shelf];
    u = 0;
    for (int i = 0; i < slotsOf(shelf); i++)
    {
        Path path, making;
        pathOf(path, shelf, i, cWorkspacePath);
        pathOf(making, shelf, i, cWorkspacePath, ".new"); // there alone after a power cut: whole between the last two steps of put(), else torn
        bool there = fs->exists(path);
        if (!there && fs->exists(making))
        {
            Area held;
            there = read(fs, making, *newFileManager.getSecondScratchPattern(), held);
            if (!there)
                fs->remove(making);
        }
        u |= (uint64_t)there << i;
    }
}

bool has(Shelf shelf, int slot) { return slot >= 0 && slot < slotsOf(shelf) && (used[(int)shelf] >> slot & 1); }

int firstEmpty(Shelf shelf)
{
    for (int i = 0; i < slotsOf(shelf); i++)
        if (!has(shelf, i))
            return i;
    return -1;
}

bool put(Shelf shelf, int slot, const Pattern& pattern, const Area& held, uint32_t mark)
{
    if (slot < 0 || slot >= slotsOf(shelf))
        return false;
    FileSystem* fs = newFileManager.getFileSystem();
    if (shelf == Shelf::clips)
        SdPaths::ensureDir(fs, kClipFolder);
    Path path, making;
    pathOf(path, shelf, slot, cWorkspacePath);
    pathOf(making, shelf, slot, cWorkspacePath, ".new");
    if (!fs->exists(path) && fs->exists(making) && !fs->rename(making, path)) // the only one there is
        return false;
    if (fs->exists(making) && !fs->remove(making))
        return false;
    Head h = { { 'T', 'W', 'P', 'T' }, 1, { (uint8_t)mark, (uint8_t)(mark >> 8), (uint8_t)(mark >> 16) }, held, sizeof(Pattern), 0 };
    h.check = checkOf(h, pattern);
    auto [open, file] = fs->openFile(making, FileSystem::FileOpenMode::kWriteCreateNew);
    if (!open)
        return false;
    const bool done = fs->writeFile(&h, sizeof(h), file) == (int32_t)sizeof(h) && fs->writeFile(&pattern, sizeof(pattern), file) == (int32_t)sizeof(pattern);
    fs->closeFile(file);
    if (!done)
    {
        fs->remove(making);
        return false;
    }
    if (fs->exists(path) && !fs->remove(path))
        return false;
    used[(int)shelf] |= 1ull << slot; // from here on get() finds it under one of the two names
    fs->rename(making, path);
    return true;
}

bool get(Shelf shelf, int slot, Pattern& to, Area& held)
{
    if (!has(shelf, slot))
        return false;
    FileSystem* fs = newFileManager.getFileSystem();
    Path path;
    pathOf(path, shelf, slot, cWorkspacePath);
    if (read(fs, path, to, held))
        return true;
    pathOf(path, shelf, slot, cWorkspacePath, ".new");
    return read(fs, path, to, held);
}

uint32_t markOf(Shelf shelf, int slot)
{
    Path path;
    Head h;
    for (const char* end : { "", ".new" })
    {
        pathOf(path, shelf, slot, cWorkspacePath, end);
        if (has(shelf, slot) && readHead(newFileManager.getFileSystem(), path, h) && memcmp(h.id, "TWPT", 4) == 0 && h.version == 1)
            return h.rest[0] | h.rest[1] << 8 | h.rest[2] << 16;
    }
    return ~0u;
}

static void copyAll(Shelf shelf, const char* fromProject, const char* toProject)
{
    FileSystem* fs = newFileManager.getFileSystem();
    for (int i = 0; i < slotsOf(shelf); i++)
    {
        Path from, making, to;
        pathOf(from, shelf, i, fromProject);
        pathOf(making, shelf, i, fromProject, ".new");
        pathOf(to, shelf, i, toProject);
        Head a, b;
        const char* const source = !fs->exists(from) && fs->exists(making) ? making : from;
        if (readHead(fs, source, a) && readHead(fs, to, b) && memcmp(&a, &b, sizeof(a)) == 0) // saving often: most are the same
            continue;
        BreakLabMemory::copyFile(source, to);
    }
}
void copySnapshots(const char* fromProject, const char* toProject)
{
    copyAll(Shelf::snapshots, fromProject, toProject);
    copyAll(Shelf::frozen, fromProject, toProject);
}
} // namespace PatternStore

#endif
