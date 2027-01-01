#include "breakLabMemory.h"

#if TW_BREAK_MEMORY

#include "fileManager.h"
#include "fileManagerDefs.h"
#include "KeepStreaming.h"

#include <tuple>

bool BreakLabMemory::read(int instrument)
{
    FileSystem* fs = newFileManager.getFileSystem();
    if (!fs->exists(cWorkspaceBreakLabFilePath))
        return false;
    auto [open, file] = fs->openFile(cWorkspaceBreakLabFilePath);
    if (!open)
        return false;
    const uint32_t at = instrument * sizeof(BreakLabMemory);
    const bool there = fs->getFileSize(file) >= at + sizeof(BreakLabMemory) && fs->seekFile(at, file) &&
                       fs->readFile(this, sizeof(BreakLabMemory), file) == (int32_t)sizeof(BreakLabMemory);
    fs->closeFile(file);
    return there && valid();
}

bool BreakLabMemory::write(int instrument) const
{
    FileSystem* fs = newFileManager.getFileSystem();
    auto [open, file] = fs->openFile(cWorkspaceBreakLabFilePath, FileSystem::FileOpenMode::kWriteOpen);
    if (!open)
        return false;
    // Places before this one that were never written hold whatever the card had there: valid() refuses them
    const bool done = fs->seekFile(instrument * sizeof(BreakLabMemory), file) &&
                      fs->writeFile(this, sizeof(BreakLabMemory), file) == (int32_t)sizeof(BreakLabMemory);
    fs->closeFile(file);
    return done;
}

bool BreakLabMemory::copyFile(const char* from, const char* to)
{
    FileSystem* fs = newFileManager.getFileSystem();
    if (!fs->exists(from))
        return !fs->exists(to) || fs->remove(to);
    auto [openFrom, source] = fs->openFile(from);
    if (!openFrom)
        return false;
    auto [openTo, dest] = fs->openFile(to, FileSystem::FileOpenMode::kWriteCreateNew);
    bool done = openTo;
    alignas(4) uint8_t buffer[512]; // a sector: it goes straight to the card
    while (done)
    {
        const int32_t n = fs->readFile(buffer, sizeof(buffer), source);
        if (n <= 0)
        {
            done = n == 0;
            break;
        }
        done = fs->writeFile(buffer, n, dest) == n;
        keepStreaming();
    }
    if (openTo)
        fs->closeFile(dest);
    fs->closeFile(source);
    return done;
}

#endif // TW_BREAK_MEMORY
