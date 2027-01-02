#include "KeyZoneStore.h"

#ifdef PLATFORM_IMX

#include "KeyZones.h"
#include "breakLab/breakLabMemory.h"
#include "core/interfacePopups.h"
#include "elapsedMillis.h"
#include "fileManager.h"
#include "fileManagerDefs.h"
#include "mtStructs.h"

#include <cstddef>
#include <cstring>
#include <tuple>

namespace key_zone_store
{
namespace
{
constexpr const char* kFile = cWorkspaceTwistedZonesFilePath;
constexpr char kNew[] = ".new";
struct Entry
{
    uint8_t head, rest;
    key_zones::Map map;
};
struct Head
{
    char id[4]; // TWKZ
    uint16_t version, count;
    uint32_t check; // of the fields above and of all entries
};
bool dirty = false, told = false;
elapsedMillis since;

uint32_t add(uint32_t sum, const void* data, size_t n)
{
    for (const auto* b = static_cast<const uint8_t*>(data); n > 0; n--)
        sum = (sum ^ *b++) * 16777619u;
    return sum;
}

// take: false only looks whether it is whole
bool read(FileSystem* fs, const char* path, bool take)
{
    if (!fs->exists(path))
        return false;
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    Head h;
    bool ok = fs->readFile(&h, sizeof(h), file) == (int32_t)sizeof(h) && memcmp(h.id, "TWKZ", 4) == 0 && h.version == 1 && h.count <= key_zones::kHeads;
    uint32_t sum = add(2166136261u, &h, offsetof(Head, check));
    for (int i = 0; ok && i < h.count; i++)
    {
        Entry e;
        ok = fs->readFile(&e, sizeof(e), file) == (int32_t)sizeof(e) && e.head < key_zones::kHeads && e.map.valid();
        sum = ok ? add(sum, &e, sizeof(e)) : sum;
        if (ok && take && mtProject.instrument[e.head].isActive == 1)
            key_zones::set(e.head, e.map);
    }
    fs->closeFile(file);
    return ok && h.check == sum;
}
bool named(char (&to)[300], const char* path) { return snprintf(to, sizeof(to), "%s%s", path, kNew) < (int)sizeof(to); }
} // namespace

void load()
{
    FileSystem* fs = newFileManager.getFileSystem();
    dirty = told = false;
    key_zones::clearAll();
    char other[300];
    if (read(fs, kFile, false))
        (void)read(fs, kFile, true);
    else if (named(other, kFile) && read(fs, other, false)) // the power went before it got its name
        (void)read(fs, other, true);
}

void changed()
{
    dirty = true;
    since = 0;
}

void service()
{
    if (!dirty || since < 1500)
        return;
    if (!flush() && !told)
    {
        told = true;
        mtPopups.show(1, "Zones not saved", "Card full or faulty. They stay in memory");
    }
}

bool flush()
{
    if (!dirty)
        return true;
    since = 0;
    FileSystem* fs = newFileManager.getFileSystem();
    Head h{ { 'T', 'W', 'K', 'Z' }, 1, 0, 0 };
    for (int i = 0; i < key_zones::kHeads; i++)
        h.count += key_zones::isHead(i);
    char making[300];
    if (!named(making, kFile))
        return false;
    if (h.count == 0)
        return dirty = (fs->exists(kFile) && !fs->remove(kFile)) || (fs->exists(making) && !fs->remove(making)), !dirty;
    if (fs->exists(making) && !fs->exists(kFile) && read(fs, making, false)) // the only whole one
        (void)fs->rename(making, kFile);
    auto [open, file] = fs->openFile(making, FileSystem::FileOpenMode::kWriteCreateNew);
    if (!open)
        return false;
    h.check = add(2166136261u, &h, offsetof(Head, check));
    bool ok = true;
    for (int pass = 0; pass < 2; pass++) // the sum is at the front
    {
        ok = ok && (pass == 0 || fs->writeFile(&h, sizeof(h), file) == (int32_t)sizeof(h));
        for (int i = 0; ok && i < key_zones::kHeads; i++)
        {
            if (!key_zones::isHead(i))
                continue;
            const Entry e{ (uint8_t)i, 0, key_zones::get(i) };
            if (pass == 0)
                h.check = add(h.check, &e, sizeof(e));
            else
                ok = fs->writeFile(&e, sizeof(e), file) == (int32_t)sizeof(e);
        }
    }
    fs->closeFile(file);
    ok = ok && read(fs, making, false);
    if (!ok)
        return (void)fs->remove(making), false; // the one before stays
    if ((fs->exists(kFile) && !fs->remove(kFile)) || !fs->rename(making, kFile))
        return false; // load() finds the new one
    dirty = told = false;
    return true;
}

bool copy(const char* from, const char* to)
{
    FileSystem* fs = newFileManager.getFileSystem();
    if (strcmp(from, kFile) == 0 && !flush())
        return false;
    char other[300];
    const bool isNew = !fs->exists(from) && named(other, from) && read(fs, other, false);
    return BreakLabMemory::copyFile(isNew ? other : from, to);
}

bool write(const char* path, const key_zones::Map& map)
{
    FileSystem* fs = newFileManager.getFileSystem();
    Head h{ { 'T', 'W', 'K', 'Z' }, 1, 1, 0 };
    const Entry e{ 0, 0, map };
    h.check = add(add(2166136261u, &h, offsetof(Head, check)), &e, sizeof(e));
    auto [open, file] = fs->openFile(path, FileSystem::FileOpenMode::kWriteCreateNew);
    if (!open)
        return false;
    const bool ok = fs->writeFile(&h, sizeof(h), file) == (int32_t)sizeof(h) && fs->writeFile(&e, sizeof(e), file) == (int32_t)sizeof(e);
    fs->closeFile(file);
    return ok && read(fs, path, false);
}

bool read(const char* path, key_zones::Map& map)
{
    FileSystem* fs = newFileManager.getFileSystem();
    if (!read(fs, path, false))
        return false;
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    Head h;
    Entry e;
    const bool ok = fs->readFile(&h, sizeof(h), file) == (int32_t)sizeof(h) && h.count == 1 && fs->readFile(&e, sizeof(e), file) == (int32_t)sizeof(e);
    fs->closeFile(file);
    if (ok)
        map = e.map;
    return ok;
}
} // namespace key_zone_store
#endif
