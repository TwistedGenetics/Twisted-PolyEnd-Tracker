#include "breakLabMemory.h"

#if TW_BREAK_MEMORY

#include "fileManager.h"
#include "fileManagerDefs.h"
#include "KeepStreaming.h"

#include <cstring>
#include <tuple>

namespace
{
using Old = BreakLabRecord<48>;
template <class A, class B> void convert(const A& from, B& to) // from.count fits
{
    memset(static_cast<void*>(&to), 0, sizeof(to));
    to.id = B::kId;
    to.hash = from.hash;
    to.length = from.length;
    to.markers = from.markers;
    to.cut = from.cut;
    to.sensitivity = from.sensitivity;
    to.fade = from.fade;
    to.beats = from.beats;
    to.quantise = from.quantise;
    to.slice = from.slice;
    to.count = from.count;
    to.keepTime = from.keepTime;
    to.cycle = from.cycle;
    for (int i = 0; i < from.count; i++)
    {
        to.position[i] = from.position[i];
        to.gain[i] = from.gain[i];
        to.flags[i] = from.flags[i];
        to.shape[i] = from.shape[i];
    }
    to.seal();
}
bool readAt(const char* path, int instrument, void* to, uint32_t size)
{
    FileSystem* fs = newFileManager.getFileSystem();
    if (!fs->exists(path))
        return false;
    auto [open, file] = fs->openFile(path);
    if (!open)
        return false;
    const uint32_t at = instrument * size;
    const bool there = fs->getFileSize(file) >= at + size && fs->seekFile(at, file) && fs->readFile(to, size, file) == (int32_t)size;
    fs->closeFile(file);
    return there;
}
bool writeAt(const char* path, int instrument, const void* from, uint32_t size)
{
    FileSystem* fs = newFileManager.getFileSystem();
    auto [open, file] = fs->openFile(path, FileSystem::FileOpenMode::kWriteOpen);
    if (!open)
        return false;
    // Places before this one that were never written hold whatever the card had there: valid() refuses them
    const bool done = fs->seekFile(instrument * size, file) && fs->writeFile(from, size, file) == (int32_t)size;
    fs->closeFile(file);
    return done;
}
} // namespace

bool BreakLabMemory::read(int instrument)
{
    if (readAt(cWorkspaceBreakLab64FilePath, instrument, this, sizeof(*this)) && valid())
        return true;
    Old& old = reinterpret_cast<Old&>(*this); // it is smaller; not another one on the stack
    if (!readAt(cWorkspaceBreakLabFilePath, instrument, &old, sizeof(old)) || !old.valid())
        return false;
    const Old copy = old;
    convert(copy, *this);
    return true;
}

bool BreakLabMemory::write(int instrument) const
{
    if (count > 48)
        return writeAt(cWorkspaceBreakLab64FilePath, instrument, this, sizeof(*this));
    uint32_t there = 0;
    if (FileSystem* fs = newFileManager.getFileSystem(); fs->exists(cWorkspaceBreakLab64FilePath)) // it is asked first: no longer
    {
        auto [open, file] = fs->openFile(cWorkspaceBreakLab64FilePath, FileSystem::FileOpenMode::kWriteOpen);
        const uint32_t at = instrument * sizeof(*this);
        bool ok = open && (fs->getFileSize(file) < at + sizeof(*this) || (fs->seekFile(at, file) && fs->writeFile(&there, sizeof(there), file) == (int32_t)sizeof(there)));
        if (open)
            fs->closeFile(file);
        if (!ok)
            return false;
    }
    Old old;
    convert(*this, old);
    return writeAt(cWorkspaceBreakLabFilePath, instrument, &old, sizeof(old));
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
