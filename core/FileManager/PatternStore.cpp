#include "PatternStore.h"

#if TW_PATTERN_TOOLS

#include "KeepStreaming.h"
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

uint32_t checkOf(const Head& h, const Pattern& p, const Frozen* frozen = nullptr)
{
    uint32_t sum = 2166136261u;
    const auto add = [&sum](const void* data, size_t n)
    {
        for (const auto* b = static_cast<const uint8_t*>(data); n > 0; n--)
            sum = (sum ^ *b++) * 16777619u;
    };
    add(&h, offsetof(Head, check));
    add(&p, sizeof(p));
    if (frozen != nullptr)
        add(frozen, sizeof(*frozen));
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

// version 2: a Frozen behind the pattern
bool read(FileSystem* fs, const char* path, Pattern& to, Area& held, Frozen* frozen = nullptr)
{
    if (!fs->exists(path))
        return false;
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    Head h;
    bool ok = fs->readFile(&h, sizeof(h), file) == (int32_t)sizeof(h) && memcmp(h.id, "TWPT", 4) == 0 && (h.version == 1 || h.version == 2) && h.size == sizeof(Pattern);
    ok = ok && fs->readFile(&to, sizeof(to), file) == (int32_t)sizeof(to);
    Frozen extra;
    const bool more = ok && h.version == 2;
    ok = ok && (!more || fs->readFile(&extra, sizeof(extra), file) == (int32_t)sizeof(extra));
    fs->closeFile(file);
    ok = ok && (frozen == nullptr || more) && h.check == checkOf(h, to, more ? &extra : nullptr) && h.held.firstTrack <= h.held.lastTrack && h.held.lastTrack < kAllTracks && h.held.firstStep <= h.held.lastStep &&
         h.held.lastStep <= Sequencer::MAXSTEP;
    if (ok)
        held = h.held;
    if (ok && frozen != nullptr)
        *frozen = extra;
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

bool put(Shelf shelf, int slot, const Pattern& pattern, const Area& held, const Frozen* frozen)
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
    Head h = { { 'T', 'W', 'P', 'T' }, (uint8_t)(frozen != nullptr ? 2 : 1), {}, held, sizeof(Pattern), 0 };
    h.check = checkOf(h, pattern, frozen);
    auto [open, file] = fs->openFile(making, FileSystem::FileOpenMode::kWriteCreateNew);
    if (!open)
        return false;
    const bool done = fs->writeFile(&h, sizeof(h), file) == (int32_t)sizeof(h) && fs->writeFile(&pattern, sizeof(pattern), file) == (int32_t)sizeof(pattern) &&
                      (frozen == nullptr || fs->writeFile(frozen, sizeof(*frozen), file) == (int32_t)sizeof(*frozen));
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

bool get(Shelf shelf, int slot, Pattern& to, Area& held, Frozen* frozen)
{
    if (!has(shelf, slot))
        return false;
    FileSystem* fs = newFileManager.getFileSystem();
    Path path;
    pathOf(path, shelf, slot, cWorkspacePath);
    if (read(fs, path, to, held, frozen))
        return true;
    pathOf(path, shelf, slot, cWorkspacePath, ".new");
    return read(fs, path, to, held, frozen);
}

bool frozenAt(int slot, Frozen& to)
{
    FileSystem* fs = newFileManager.getFileSystem();
    Path path;
    for (const char* end : { "", ".new" })
    {
        pathOf(path, Shelf::frozen, slot, cWorkspacePath, end);
        Head h;
        if (!has(Shelf::frozen, slot) || !fs->exists(path))
            continue;
        auto [open, file] = fs->openFile(path);
        if (!open)
            continue;
        const bool ok = fs->readFile(&h, sizeof(h), file) == (int32_t)sizeof(h) && memcmp(h.id, "TWPT", 4) == 0 && h.version == 2 &&
                        fs->seekFile(sizeof(Head) + sizeof(Pattern), file) && fs->readFile(&to, sizeof(to), file) == (int32_t)sizeof(to);
        fs->closeFile(file);
        if (ok)
            return true;
    }
    return false;
}

void frozenPatch(char (&to)[48], int slot, int part) { snprintf(to, sizeof(to), "patterns/frozen_%d_%d", slot + 1, part + 1); }
void frozenSounds(char (&to)[48], int slot) { snprintf(to, sizeof(to), "patterns/frozen_%d.sounds", slot + 1); }

uint32_t soundMark(int instrument, uint8_t* io, uint32_t size)
{
    FileSystem* fs = newFileManager.getFileSystem();
    Path path;
    snprintf(path, sizeof(path), cWorkspaceSamplesFilesFormat, instrument + 1);
    auto [open, file] = fs->openFile(path);
    if (!open)
        return 0;
    const uint32_t whole = (uint32_t)fs->getFileSize(file);
    uint32_t head[3], at = 12, left = 0;
    bool ok = fs->readFile(head, 12, file) == 12 && memcmp(head, "RIFF", 4) == 0;
    while (ok && left == 0)
    {
        ok = at + 8 <= whole && fs->seekFile(at, file) && fs->readFile(head, 8, file) == 8;
        if (ok && memcmp(head, "data", 4) == 0)
            left = head[1] < whole - at - 8 ? head[1] : whole - at - 8, ok = left > 0;
        else
            ok = ok && head[1] < whole, at += 8 + head[1] + (head[1] & 1);
    }
    uint32_t sum = 2166136261u ^ left;
    while (ok && left > 0)
    {
        const uint32_t n = left < size ? left : size;
        ok = fs->readFile(io, n, file) == (int32_t)n;
        for (uint32_t i = 0; ok && i < n; i++)
            sum = (sum ^ io[i]) * 16777619u;
        left -= n;
        keepStreaming();
    }
    fs->closeFile(file);
    return !ok ? 0 : sum != 0 ? sum : 1;
}

bool sameFile(FileSystem* fs, const char* a, const char* b)
{
    if (!fs->exists(a) || !fs->exists(b) || fs->getFileSize(a) != fs->getFileSize(b))
        return false;
    auto [openA, x] = fs->openFile(a);
    if (!openA)
        return false;
    auto [openB, y] = fs->openFile(b);
    bool same = openB;
    for (int32_t n = 1; same && n > 0;)
    {
        uint8_t p[256], q[256];
        n = fs->readFile(p, sizeof(p), x);
        same = n >= 0 && fs->readFile(q, sizeof(q), y) == n && memcmp(p, q, n) == 0;
    }
    if (openB)
        fs->closeFile(y);
    fs->closeFile(x);
    return same;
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
        if (shelf == Shelf::frozen)
        {
            if (!fs->exists(from) && !fs->exists(making) && !fs->exists(to))
                continue;
            // First what it needs, then itself
            char name[48];
            Path x, y;
            for (int k = 0; k < 5; k++)
            {
                k < 3 ? frozenPatch(name, i, k) : frozenSounds(name, i);
                const char* const end = k < 3 ? ".patch" : k == 3 ? "" : ".bak";
                snprintf(x, sizeof(x), "%s/%s%s", fromProject, name, end);
                snprintf(y, sizeof(y), "%s/%s%s", toProject, name, end);
                if ((fs->exists(x) || fs->exists(y)) && !sameFile(fs, x, y)) // what is there and right is not written again
                    BreakLabMemory::copyFile(x, y);
            }
        }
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
