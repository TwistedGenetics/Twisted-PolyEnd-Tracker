#include "SdPaths.h"

#include <cstdio>
#include <cstring>

namespace SdPaths
{
static uint16_t known; // bit per folder; bit 15: kLayoutFile was looked for
static uint16_t inSystem;

bool isSystemInUse(FileSystem* fs)
{
    if (fs == nullptr || !fs->isSdCardInserted())
        return false;
    if ((known & 0x8000u) == 0)
    {
        known = 0x8000u;
        inSystem = fs->exists(kLayoutFile) ? 0x8000u : 0;
    }
    return (inSystem & 0x8000u) != 0;
}

const char* dir(FileSystem* fs, Folder folder)
{
    const uint16_t bit = 1u << folder;
    if (isSystemInUse(fs))
        return kNew[folder];
    if (fs == nullptr || !fs->isSdCardInserted())
        return kOld[folder];
    if ((known & bit) == 0)
    {
        known |= bit;
        if (!fs->exists(kOld[folder]) && fs->exists(kNew[folder]))
            inSystem |= bit;
    }
    return (inSystem & bit) != 0 ? kNew[folder] : kOld[folder];
}

void ensureDir(FileSystem* fs, const char* path)
{
    char part[128];
    for (const char* slash = strchr(path, '/'); slash != nullptr; slash = strchr(slash + 1, '/'))
    {
        if (slash == path || slash - path >= static_cast<int>(sizeof(part)))
            continue;
        snprintf(part, sizeof(part), "%.*s", static_cast<int>(slash - path), path);
        if (!fs->exists(part))
            fs->mkdir(0, part);
    }
    if (!fs->exists(path))
        fs->mkdir(0, path);
}

void reset()
{
    known = inSystem = 0;
}
} // namespace SdPaths
