#include "GrooveStore.h"

#if TW_PATTERN_TOOLS

#include "SdPaths.h"
#include "fileManager.h"

#include <cr_section_macros.h>
#include <string.h>
#include <tuple>

namespace GrooveStore
{
namespace
{
constexpr char kFolder[] = "Grooves", kFile[] = "Grooves/My Grooves.twg", kNew[] = "Grooves/My Grooves.new";

struct File
{
    char id[4]; // TWGR
    uint8_t version, used, rest[2];
    PatternTools::Groove groove[kSlots];
    uint32_t check;
};
static_assert(sizeof(File) == 8 + kSlots * 32 + 4);
__NOINIT(EXTERNAL_RAM) File store;
bool ready = false;

uint32_t checkOf(const File& f)
{
    const auto* p = reinterpret_cast<const uint8_t*>(&f);
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < offsetof(File, check); i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

bool valid(const File& f)
{
    if (memcmp(f.id, "TWGR", 4) != 0 || f.version != 1 || f.check != checkOf(f))
        return false;
    for (const auto& g : f.groove)
        for (int i = 0; i < PatternTools::Groove::kPlaces; i++)
            if ((g.late[i] >= PatternTools::kTicks && g.late[i] != g.kNothing) || g.accent[i] == 0 || (g.accent[i] > 200 && g.accent[i] != g.kNothing))
                return false;
    return true;
}

bool read(FileSystem* fs, const char* path, File& to)
{
    if (!fs->exists(path))
        return false;
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    const bool done = fs->readFile(&to, sizeof(to), file) == (int32_t)sizeof(to);
    fs->closeFile(file);
    return done && valid(to);
}

void empty()
{
    memset(&store, 0, sizeof(store));
    memcpy(store.id, "TWGR", 4);
    store.version = 1;
    for (auto& g : store.groove)
        memset(&g, PatternTools::Groove::kNothing, sizeof(g));
}
} // namespace

void load()
{
    if (ready)
        return;
    FileSystem* fs = newFileManager.getFileSystem();
    // The new file is only there after a power cut between the two last steps of put()
    if (!read(fs, kFile, store) && !read(fs, kNew, store))
        empty();
    ready = true;
}

const PatternTools::Groove* get(int slot)
{
    return ready && slot >= 0 && slot < kSlots && (store.used >> slot & 1) ? &store.groove[slot] : nullptr;
}

int firstEmpty()
{
    for (int i = 0; i < kSlots; i++)
        if (get(i) == nullptr)
            return i;
    return -1;
}

bool put(int slot, const PatternTools::Groove& groove)
{
    if (!ready || slot < 0 || slot >= kSlots)
        return false;
    store.groove[slot] = groove;
    store.used |= (uint8_t)(1 << slot);
    store.check = checkOf(store);
    FileSystem* fs = newFileManager.getFileSystem();
    SdPaths::ensureDir(fs, kFolder);
    auto [open, file] = fs->openFile(kNew, FileSystem::FileOpenMode::kWriteCreateNew);
    if (!open)
        return false;
    const bool done = fs->writeFile(&store, sizeof(store), file) == (int32_t)sizeof(store);
    fs->closeFile(file);
    if (!done)
    {
        fs->remove(kNew);
        return false;
    }
    return (!fs->exists(kFile) || fs->remove(kFile)) && fs->rename(kNew, kFile);
}
} // namespace GrooveStore

#endif // TW_PATTERN_TOOLS
