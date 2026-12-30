#include "SystemFolder.h"

#include "FileRecovery.h"
#include "util_string.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#if TW_SYSTEM_FOLDER
static const char kLayoutText[] = "The Tracker uses the folders in System. Delete this file to use the old folders again.\r\n";

void SystemFolder::start(FileSystem* fileSystem, bool isToSystem, uint8_t* ioBuffer)
{
    *this = SystemFolder();
    fs = fileSystem;
    io = ioBuffer;
    toSystem = isToSystem;
    FileRecovery::recover(fs);
    state = State::kLooking;
}

int SystemFolder::getPercent() const
{
    return count.bytes == 0 ? 0 : static_cast<int>(std::min<uint64_t>(100, bytesDone * 100 / count.bytes));
}

void SystemFolder::closeFiles()
{
    if (reading != nullptr)
        fs->closeFile(reading);
    if (other != nullptr)
        fs->closeFile(other);
    reading = other = nullptr;
    if (partOpen)
    {
        char part[kMaxFilePathLen + 1];
        if (FileRecovery::besideTarget(to, FileRecovery::kPartName, part))
            fs->remove(part);
        FileRecovery::end(fs);
        partOpen = false;
    }
}

void SystemFolder::fail(const char* text)
{
    closeFiles();
    FileRecovery::finish(fs);
    error = text;
    state = State::kError;
}

void SystemFolder::cancel()
{
    if (state == State::kLooking || state == State::kAsk || state == State::kCopying)
    {
        closeFiles();
        FileRecovery::finish(fs);
    }
    state = State::kIdle;
}

void SystemFolder::go()
{
    if (state != State::kAsk)
        return;
    if (count.spaceKnown && count.needed > count.freeBytes)
    {
        fail("Not enough space on the card");
        return;
    }
    folder = -1;
    depth = 0;
    work = Work::kNext;
    state = State::kCopying;
}

bool SystemFolder::enter()
{
    while (++folder < SdPaths::kFolderCount)
    {
        const char* source = toSystem ? SdPaths::kOld[folder] : SdPaths::kNew[folder];
        if (!fs->exists(source))
            continue;
        if (state == State::kCopying)
            SdPaths::ensureDir(fs, toSystem ? SdPaths::kNew[folder] : SdPaths::kOld[folder]);
        below[0] = '\0';
        index[0] = length[0] = 0;
        depth = 1;
        return true;
    }
    return false;
}

bool SystemFolder::nextFile()
{
    while (depth > 0 || enter())
    {
        const char* fromRoot = toSystem ? SdPaths::kOld[folder] : SdPaths::kNew[folder];
        const char* toRoot = toSystem ? SdPaths::kNew[folder] : SdPaths::kOld[folder];
        below[length[depth - 1]] = '\0';
        if (snprintf(from, sizeof(from), "%s%s", fromRoot, below) >= static_cast<int>(sizeof(from)))
        {
            fail("A folder name is too long");
            return false;
        }
        char name[kMaxFilePathLen + 1];
        uint8_t isDir = 0, isHidden = 0;
        uint32_t bytes = 0;
        bool there = fs->nesDir_open(from);
        if (!there)
        {
            fail("Can't read a folder");
            return false;
        }
        for (uint16_t i = 0; there && i <= index[depth - 1]; i++)
            there = fs->nesDir_readItem(name, &isDir, &isHidden, &bytes);
        fs->nesDir_close();
        if (!there)
        {
            depth--;
            continue;
        }
        index[depth - 1]++;
        if (strcmp(name, ".") == 0 || strcmp(name, "..") == 0 || strcmp(name, FileRecovery::kPartName) == 0 ||
            strcmp(name, FileRecovery::kOldName) == 0)
            continue;

        const size_t at = length[depth - 1];
        const int n = snprintf(below + at, sizeof(below) - at, "/%s", name);
        if (n < 0 || at + n >= sizeof(below) ||
            snprintf(from, sizeof(from), "%s%s", fromRoot, below) >= static_cast<int>(sizeof(from)) ||
            snprintf(to, sizeof(to), "%s%s", toRoot, below) >= static_cast<int>(sizeof(to)))
        {
            fail("A file name is too long");
            return false;
        }
        if (isDir == 0)
        {
            size = bytes;
            return true;
        }
        if (depth == kMaxDepth)
        {
            fail("Too many folders inside each other");
            return false;
        }
        if (state == State::kCopying && !fs->exists(to) && !fs->mkdir(0, to))
        {
            fail("Can't make a folder");
            return false;
        }
        length[depth] = static_cast<uint16_t>(at + n);
        index[depth] = 0;
        depth++;
    }
    return false;
}

void SystemFolder::step()
{
    if (state == State::kCopying)
    {
        stepCopy();
        return;
    }
    if (state != State::kLooking)
        return;
    if (nextFile())
    {
        uint64_t freeBytes = 0;
        uint32_t cluster = 0;
        if (count.files++ == 0 && fs->getFreeSpace(freeBytes, cluster))
        {
            count.freeBytes = freeBytes;
            count.spaceKnown = true;
        }
        count.bytes += size;
        const bool there = fs->exists(to);
        if (there && fs->getFileSize(to) == size)
            return;
        there ? count.different++ : count.fresh++;
        count.needed += size + 128 * 1024; // the largest usual cluster
    }
    else if (state == State::kLooking)
        state = State::kAsk;
}

// Another file has the name: it gets a number, the one that is in use now gets the name
bool SystemFolder::putAside()
{
    const char* slash = strrchr(to, '/');
    const char* dot = strrchr(to, '.');
    const int base = static_cast<int>((dot != nullptr && slash != nullptr && dot > slash + 1 ? dot : to + strlen(to)) - to);
    char aside[kMaxFilePathLen + 1];
    for (int i = 1; i < 1000; i++)
    {
        const int n = snprintf(aside, sizeof(aside), "%.*s_%d%s", base, to, i, to + base);
        if (n < 0 || n >= static_cast<int>(sizeof(aside)))
            return false;
        if (fs->exists(aside))
            continue;
        const bool ok = FileRecovery::begin(fs, FileRecovery::Step::kMove, aside, to) && fs->rename(to, aside);
        FileRecovery::end(fs);
        setAside += ok;
        return ok;
    }
    return false;
}

bool SystemFolder::startCopy()
{
    char part[kMaxFilePathLen + 1];
    auto [isOpen, source] = fs->openFile(from, FileSystem::FileOpenMode::kRead);
    if (!isOpen)
        return false;
    reading = source;
    if (!FileRecovery::besideTarget(to, FileRecovery::kPartName, part) ||
        !FileRecovery::begin(fs, FileRecovery::Step::kCopy, to))
        return false;
    partOpen = true;
    auto [isMade, target] = fs->openFile(part, FileSystem::FileOpenMode::kWriteCreateNew);
    if (!isMade)
        return false;
    other = target;
    done = 0;
    work = Work::kCopy;
    return true;
}

bool SystemFolder::prepare()
{
    if (!fs->exists(to))
        return startCopy();
    const bool isFolder = fs->nesDir_open(to);
    fs->nesDir_close();
    if (isFolder || fs->getFileSize(to) != size)
        return putAside() && startCopy();
    auto [isOpen, a] = fs->openFile(from, FileSystem::FileOpenMode::kRead);
    if (!isOpen)
        return false;
    reading = a;
    auto [isOpen2, b] = fs->openFile(to, FileSystem::FileOpenMode::kRead);
    if (!isOpen2)
        return false;
    other = b;
    done = 0;
    work = Work::kCompare;
    return true;
}

void SystemFolder::stepCopy()
{
    if (work == Work::kNext)
    {
        if (nextFile())
        {
            if (!prepare())
                fail("Can't copy a file");
        }
        else if (state == State::kCopying)
            finishAll();
        return;
    }

    const bool compares = work == Work::kCompare;
    const uint32_t piece = std::min(size - done, compares ? kIoBytes / 2 : kIoBytes);
    bool same = true;
    if (piece > 0)
    {
        if (fs->readFile(io, piece, reading) != static_cast<int32_t>(piece))
        {
            fail("Can't read a file");
            return;
        }
        if (compares)
        {
            if (fs->readFile(io + kIoBytes / 2, piece, other) != static_cast<int32_t>(piece))
            {
                fail("Can't read a file");
                return;
            }
            same = memcmp(io, io + kIoBytes / 2, piece) == 0;
        }
        else if (fs->writeFile(io, piece, other) != static_cast<int32_t>(piece))
        {
            fail("Can't write: card full?");
            return;
        }
        done += piece;
    }

    if (compares)
    {
        if (same && done < size)
            return;
        closeFiles();
        work = Work::kNext;
        if (same)
            bytesDone += size;
        else if (!putAside() || !startCopy())
            fail("Can't copy a file");
        return;
    }
    if (done < size)
        return;

    char part[kMaxFilePathLen + 1];
    fs->closeFile(reading);
    fs->closeFile(other);
    reading = other = nullptr;
    if (!FileRecovery::besideTarget(to, FileRecovery::kPartName, part) || fs->getFileSize(part) != size ||
        !FileRecovery::takePlace(fs, part, to))
    {
        fail("Can't copy a file");
        return;
    }
    partOpen = false;
    FileRecovery::end(fs);
    bytesDone += size;
    copied++;
    work = Work::kNext;
}

void SystemFolder::finishAll()
{
    bool ok;
    if (toSystem)
    {
        SdPaths::ensureDir(fs, "System");
        ok = FileRecovery::replaceFile(fs, SdPaths::kLayoutFile, kLayoutText, sizeof(kLayoutText) - 1);
    }
    else
        ok = !fs->exists(SdPaths::kLayoutFile) || fs->remove(SdPaths::kLayoutFile);
    FileRecovery::finish(fs);
    SdPaths::reset();
    if (!ok)
    {
        fail("Can't write on the card");
        return;
    }
    state = State::kDone;
}
#endif // TW_SYSTEM_FOLDER
