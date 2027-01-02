#include "Multisample.h"

#ifdef PLATFORM_IMX

#include "KeepStreaming.h"
#include "KeyZoneStore.h"
#include "KeyZones.h"
#include "MoreSlices.h"
#include "breakLab/breakLabMemory.h"
#include "fileManager.h"
#include "fileManagerDefs.h"
#include "mtStructs.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <tuple>

namespace multisample
{
namespace
{
using key_zones::Map;
using Path = char[128];

struct Parts // the instruments of a map, each once
{
    uint8_t slot[key_zones::kZones + 1];
    int count = 0;
    int add(int instrument)
    {
        for (int i = 0; i < count; i++)
            if (slot[i] == instrument)
                return i;
        slot[count] = (uint8_t)instrument;
        return count++;
    }
};
bool isHere(int i) { return i >= 0 && i < kSampleInstrumentsCount && mtProject.instrument[i].isActive == 1; }

// The head first, then the others; the map with places in this list instead of instruments
Parts partsOf(int head, Map& map)
{
    Parts p;
    p.add(head);
    Map to{};
    for (int i = 0; i < map.count; i++)
    {
        if (!isHere(map.zone[i].instrument))
            continue;
        key_zones::Zone z = map.zone[i];
        z.instrument = (uint8_t)p.add(z.instrument);
        to.zone[to.count++] = z;
    }
    map = to;
    return p;
}

int room(int count, int wanted)
{
    const auto fits = [count](int at)
    {
        for (int i = at; i < at + count; i++)
            if (i < 0 || i >= kSampleInstrumentsCount || mtProject.instrument[i].isActive != 0)
                return false;
        return true;
    };
    for (int at = std::max(wanted, 0); at + count <= kSampleInstrumentsCount; at++)
        if (fits(at))
            return at;
    for (int at = 0; at + count <= kSampleInstrumentsCount; at++)
        if (fits(at))
            return at;
    return -1;
}

uint32_t freeMemory()
{
    const uint32_t used = newFileManager.getSampleMemorySize(0, kSampleInstrumentsCount - 1);
    return used < SAMPLE_MEMORY_SIZE ? SAMPLE_MEMORY_SIZE - used : 0;
}

void workspacePath(Path& to, int slot) { snprintf(to, sizeof(Path), cWorkspaceInstrumentFileFormatNew, slot + 1); }

// The instrument from its file in the workspace; its audio comes with the next reload
bool takeIn(int slot)
{
    FileSystem* fs = newFileManager.getFileSystem();
    Path path;
    workspacePath(path, slot);
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    strInstrumentFile header;
    memset(static_cast<void*>(&header), 0, sizeof(header));
    const uint32_t size = (uint32_t)fs->getFileSize(file);
    bool ok = fs->readFile(&header, sizeof(header), file) == (int32_t)sizeof(header);
    fs->closeFile(file);
    uint32_t offset = 0;
    strInstrument in;
    memset(static_cast<void*>(&in), 0, sizeof(in));
    ok = ok && newFileManager.loadInstrumentFormFileStruct(&in, &header, size, offset) && in.isActive == 1;
    if (ok)
        static_cast<strInstrument&>(mtProject.instrument[slot]) = in;
    return ok;
}

void giveUp(int first, int count)
{
    for (int i = first; i < first + count; i++)
    {
        Path path;
        workspacePath(path, i);
        mtProject.instrument[i].isActive = 0;
        if (newFileManager.getFileSystem()->exists(path))
            newFileManager.getFileSystem()->remove(path);
    }
}

// The slices above 48 into the project's own companion, where the reload looks for them. It uses the scratch pattern
bool slicesKept(int first, int count)
{
    for (int i = first; i < first + count; i++)
        if (!MoreSlices::beforeSave(i))
            return false;
    return true;
}

Result settled(int first, int count, Map map)
{
    if (!slicesKept(first, count))
    {
        giveUp(first, count);
        return { false, "Card full or faulty", -1 };
    }
    for (int i = 0; i < map.count; i++)
        map.zone[i].instrument = (uint8_t)(first + map.zone[i].instrument);
    for (int i = first; i < first + count; i++)
        newFileManager.setInstrumentStructChanged((uint8_t)i);
    key_zones::set(first, map);
    key_zone_store::changed();
    newFileManager.setProjectStructChanged();
    return { true, nullptr, first };
}
} // namespace

int onCard(int index, char (&name)[kNameSize])
{
    name[0] = '\0';
    FileSystem* fs = newFileManager.getFileSystem();
    if (!fs->exists(kFolder))
        return 0;
    constexpr int kMost = 200;
    int found = 0, listed = 1;
    char* none[1]; // the list itself is not needed: every name is refused
    fs->listDirContents(
      kFolder,
      FileSystem::DirContentType::kFolders,
      [&](const char* n)
      {
          if (n[0] == '.' || strlen(n) >= (size_t)kNameSize || found >= kMost)
              return false;
          if (found == index)
              snprintf(name, kNameSize, "%s", n);
          found++;
          return false;
      },
      nullptr,
      0,
      kNameSize,
      listed,
      none);
    return found;
}

Result save(int head, char (&name)[kNameSize])
{
    if (!isHere(head))
        return { false, "This instrument is empty", -1 };
    FileSystem* fs = newFileManager.getFileSystem();
    Map map = key_zones::get(head);
    const Parts parts = partsOf(head, map);
    // "Piano C4" and "Synth 3 C2 v1": what is before the note
    char stem[kNameSize - 4];
    snprintf(stem, sizeof(stem), "%s", mtProject.instrument[head].sample.file_name);
    if (char* const space = strrchr(stem, ' '); space != nullptr && space > stem && key_zones::levelInName(space + 1) != 0)
        *space = '\0';
    if (char* const space = strrchr(stem, ' '); space != nullptr && space > stem && key_zones::noteInName(space + 1) >= 0)
        *space = '\0';
    if (stem[0] == '\0')
        snprintf(stem, sizeof(stem), "Multisample");
    for (const char* folder : { "Instruments", kFolder })
        if (!fs->exists(folder))
            fs->mkdir(0, folder);
    Path dir;
    int n = 1;
    for (; n < 100; n++)
    {
        n == 1 ? snprintf(name, kNameSize, "%s", stem) : snprintf(name, kNameSize, "%s %d", stem, n);
        snprintf(dir, sizeof(dir), "%s/%s", kFolder, name);
        if (!fs->exists(dir))
            break;
    }
    if (n == 100)
        return { false, "There are 99 of that name", -1 };
    fs->mkdir(0, dir);
    bool ok = fs->exists(dir);
    for (int i = 0; ok && i < parts.count; i++)
    {
        Path path;
        // The place first: loading goes by it. The name after it is for people, and for Auto Map
        snprintf(path, sizeof(path), "%s/%02d %.28s.pti", dir, i + 1, mtProject.instrument[parts.slot[i]].sample.file_name);
        ok = newFileManager.saveInstrumentToPtiFile(parts.slot[i], path);
        keepStreaming();
    }
    Path zones;
    snprintf(zones, sizeof(zones), "%s/zones", dir);
    ok = ok && key_zone_store::write(zones, map);
    if (!ok)
    {
        fs->removeDirWithFiles(dir);
        return { false, "Card full or faulty", -1 };
    }
    return { true, nullptr, head };
}

Result load(const char* name, int wanted)
{
    FileSystem* fs = newFileManager.getFileSystem();
    Path dir, path;
    snprintf(dir, sizeof(dir), "%s/%s", kFolder, name);
    snprintf(path, sizeof(path), "%s/zones", dir);
    Map map{};
    if (!key_zone_store::read(path, map))
        return { false, "Its zones can't be read", -1 };
    int count = 1;
    for (int i = 0; i < map.count; i++)
        count = std::max(count, map.zone[i].instrument + 1);
    // the files by their number
    struct File
    {
        char name[64];
    };
    static_assert(sizeof(File) * (key_zones::kZones + 1) <= sizeof(Sequencer::strPattern));
    File* const files = reinterpret_cast<File*>(newFileManager.getScratchPattern());
    memset(static_cast<void*>(files), 0, sizeof(File) * (key_zones::kZones + 1));
    int listed = 1;
    char* none[1];
    fs->listDirContents(
      dir,
      FileSystem::DirContentType::kFiles,
      [&](const char* n)
      {
          const size_t length = strlen(n);
          if (length > 7 && length < sizeof(File) && n[0] >= '0' && n[0] <= '9' && n[1] >= '0' && n[1] <= '9' && n[2] == ' ' && strcasecmp(n + length - 4, ".pti") == 0)
              if (const int at = (n[0] - '0') * 10 + n[1] - '0' - 1; at >= 0 && at <= key_zones::kZones)
                  strcpy(files[at].name, n);
          return false;
      },
      nullptr,
      0,
      (int)sizeof(File),
      listed,
      none);
    uint32_t bytes = 0;
    for (int i = 0; i < count; i++)
    {
        snprintf(path, sizeof(path), "%s/%s", dir, files[i].name);
        if (files[i].name[0] == '\0' || !fs->exists(path))
            return { false, "One of its samples is missing", -1 };
        bytes += (uint32_t)fs->getFileSize(path);
    }
    if (bytes > freeMemory())
        return { false, "Not enough sample memory", -1 };
    const int first = room(count, wanted);
    if (first < 0)
        return { false, "Not enough free instruments in a row", -1 };
    for (int i = 0; i < count; i++)
    {
        Path to;
        snprintf(path, sizeof(path), "%s/%s", dir, files[i].name);
        workspacePath(to, first + i);
        if (BreakLabMemory::copyFile(path, to) && fs->getFileSize(to) == fs->getFileSize(path) && takeIn(first + i))
        {
            MoreSlices::imported(first + i, path);
            // its name without the number
            char* const file = mtProject.instrument[first + i].sample.file_name;
            if (strlen(file) > 3 && file[2] == ' ')
                memmove(file, file + 3, strlen(file + 3) + 1);
            continue;
        }
        giveUp(first, i + 1);
        return { false, "Card full or faulty", -1 };
    }
    return settled(first, count, map);
}

Result duplicate(int head)
{
    if (!isHere(head))
        return { false, "This instrument is empty", -1 };
    Map map = key_zones::get(head);
    const Parts parts = partsOf(head, map);
    uint32_t bytes = 0;
    for (int i = 0; i < parts.count; i++)
        bytes += newFileManager.getSampleMemorySize(parts.slot[i], parts.slot[i]);
    if (bytes > freeMemory())
        return { false, "Not enough sample memory", -1 };
    const int first = room(parts.count, head + 1);
    if (first < 0)
        return { false, "Not enough free instruments in a row", -1 };
    for (int i = 0; i < parts.count; i++)
    {
        Path to;
        workspacePath(to, first + i);
        if (newFileManager.saveInstrumentToPtiFile(parts.slot[i], to) && takeIn(first + i))
        {
            memcpy(mtProject.instrument[first + i].sample.file_name, mtProject.instrument[parts.slot[i]].sample.file_name, sizeof(mtProject.instrument[0].sample.file_name));
            MoreSlices::imported(first + i, to);
            if (char* const end = strrchr(to, '.'); end != nullptr) // they move into the project's companion
            {
                snprintf(end, sizeof(to) - (end - to), ".slices");
                if (newFileManager.getFileSystem()->exists(to))
                    newFileManager.getFileSystem()->remove(to);
            }
            keepStreaming();
            continue;
        }
        giveUp(first, i + 1);
        return { false, "Card full or faulty", -1 };
    }
    return settled(first, parts.count, map);
}
} // namespace multisample
#endif
