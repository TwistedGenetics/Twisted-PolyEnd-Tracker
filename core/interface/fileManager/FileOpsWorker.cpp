#include "FileOpsWorker.h"
#include "FileRecovery.h"

#include "fileManager.h"
#include "util_string.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <strings.h>

static bool targetIsFolder(FileSystem* fs, const char* path)
{
    const bool folder = fs->nesDir_open(path);
    fs->nesDir_close();
    return folder;
}

void FileOpsWorker::init(FileSystem* fileSystem,
                         uint8_t* scratchMem,
                         uint32_t scratchBytes,
                         uint8_t* ioBuf)
{
    fs = fileSystem;
    ioBuffer = ioBuf;
    if (scratchMem != nullptr && scratchBytes >= sizeof(ScratchLayout))
    {
        scratch = reinterpret_cast<ScratchLayout*>(scratchMem);
    }
    else
    {
        scratch = nullptr;
    }
    reset();
}

void FileOpsWorker::reset()
{
    closeOpenFiles();
    opType = OpType::kNone;
    state = State::kIdle;
    srcRootDir[0] = '\0';
    dstRootDir[0] = '\0';
    activeProjPath[0] = '\0';
    totalItems = 0;
    currentItemIdx = 0;
    completedItems = 0;
    skippedItems = 0;
    stickyCollisionAction = CollisionAction::kNone;
    numbered = false;
    pendingSrcPath[0] = '\0';
    pendingDstPath[0] = '\0';
    pendingItemName[0] = '\0';
    pendingIsFolder = false;
    dirDepth = 0;
    scanActive = false;
    scanItemIdx = 0;
    totalBytes = 0;
    bytesCompleted = 0;
    totalFiles = 0;
    totalFolders = 0;
    spaceNeeded = 0;
    collisionKeepsTarget = false;
    filesCompleted = 0;
    currentItemLabel[0] = '\0';
    collisionTargetName[0] = '\0';
    errorMsg[0] = '\0';
}

void FileOpsWorker::normalizePath(const char* inPath, char* outPath, int outSize)
{
    if (outPath == nullptr || outSize <= 0)
    {
        return;
    }
    outPath[0] = '\0';
    if (inPath == nullptr)
    {
        return;
    }

    while (*inPath == '/')
    {
        ++inPath;
    }

    polystrncpy(outPath, inPath, outSize);
    int len = static_cast<int>(strlen(outPath));
    while (len > 0 && outPath[len - 1] == '/')
    {
        outPath[--len] = '\0';
    }
    // Twisted (TWP-087): the panes make "Projects//Name". Unless both sides look alike, the checks for the open project and for a
    // folder that goes into itself don't see it - and the card library then loses that folder
    int to = 0;
    for (int from = 0; from < len; ++from)
    {
        if (outPath[from] != '/' || to == 0 || outPath[to - 1] != '/')
        {
            outPath[to++] = outPath[from];
        }
    }
    outPath[to] = '\0';
}

bool FileOpsWorker::joinPath(const char* dir, const char* name, char* outPath, int outSize)
{
    if (outPath == nullptr || outSize <= 0 || name == nullptr || name[0] == '\0')
    {
        return false;
    }

    char normDir[kMaxFilePathLen + 1];
    normalizePath(dir, normDir, sizeof(normDir));

    while (*name == '/')
    {
        ++name;
    }
    if (name[0] == '\0')
    {
        return false;
    }

    int written = 0;
    if (normDir[0] == '\0')
    {
        written = snprintf(outPath, static_cast<size_t>(outSize), "%s", name);
    }
    else
    {
        written = snprintf(outPath, static_cast<size_t>(outSize), "%s/%s", normDir, name);
    }

    return written > 0 && written < outSize;
}

bool FileOpsWorker::isProtectedPath(const char* relPath, const char* activeProjectPath)
{
    char norm[kMaxFilePathLen + 1];
    normalizePath(relPath, norm, sizeof(norm));
    if (norm[0] == '\0')
    {
        return true;
    }

    // Root-level system directories cannot be deleted, moved, or renamed
    static const char* const kProtectedRoots[] = {
        "System",
        ".system",
        "Workspace",
        "Firmware",
        "System Volume Information",
    };

    for (const char* root : kProtectedRoots)
    {
        if (strcasecmp(norm, root) == 0)
        {
            return true;
        }
    }

    // Internal Workspace contents are always protected (live project state).
    // Contents inside /System and /.system are user-manageable; only the root folders are protected.
    if (strncasecmp(norm, "Workspace/", 10) == 0)
    {
        return true;
    }

    // Currently loaded project (itself, any ancestor, or any file inside it)
    if (activeProjectPath != nullptr && activeProjectPath[0] != '\0')
    {
        char normProj[kMaxFilePathLen + 1];
        normalizePath(activeProjectPath, normProj, sizeof(normProj));
        if (normProj[0] != '\0')
        {
            size_t pathLen = strlen(norm);
            size_t projLen = strlen(normProj);

            if (strcasecmp(norm, normProj) == 0)
            {
                return true;
            }
            // Path is an ancestor of active project
            if (pathLen < projLen && strncasecmp(normProj, norm, pathLen) == 0 &&
                normProj[pathLen] == '/')
            {
                return true;
            }
            // Path is inside active project (allow managing the non-audio nforead marker)
            if (projLen < pathLen && strncasecmp(norm, normProj, projLen) == 0 &&
                norm[projLen] == '/')
            {
                if (strcasecmp(norm + projLen + 1, "nforead") == 0)
                {
                    return false;
                }
                return true;
            }
        }
    }

    return false;
}

bool FileOpsWorker::isInWorkspace(const char* dir)
{
    char norm[kMaxFilePathLen + 1];
    normalizePath(dir, norm, sizeof(norm));
    return strcasecmp(norm, "Workspace") == 0 || strncasecmp(norm, "Workspace/", 10) == 0;
}

bool FileOpsWorker::isSelfOrDescendant(const char* srcPath, const char* dstDir)
{
    char normSrc[kMaxFilePathLen + 1];
    char normDst[kMaxFilePathLen + 1];
    normalizePath(srcPath, normSrc, sizeof(normSrc));
    normalizePath(dstDir, normDst, sizeof(normDst));

    if (normSrc[0] == '\0')
    {
        return true;
    }
    if (strcasecmp(normSrc, normDst) == 0)
    {
        return true;
    }

    size_t srcLen = strlen(normSrc);
    if (strlen(normDst) > srcLen && strncasecmp(normDst, normSrc, srcLen) == 0 &&
        normDst[srcLen] == '/')
    {
        return true;
    }
    return false;
}

bool FileOpsWorker::makeAutoRenamePath(FileSystem* fs,
                                       const char* dstDir,
                                       const char* origName,
                                       bool isFolder,
                                       char* outPath,
                                       int outSize)
{
    if (fs == nullptr || origName == nullptr || origName[0] == '\0')
    {
        return false;
    }

    char base[kMaxFileNameLen + 1]{};
    const char* ext = "";

    if (!isFolder)
    {
        const char* dot = strrchr(origName, '.');
        if (dot != nullptr && dot != origName)
        {
            size_t baseLen = static_cast<size_t>(dot - origName);
            if (baseLen > kMaxFileNameLen)
            {
                baseLen = kMaxFileNameLen;
            }
            memcpy(base, origName, baseLen);
            base[baseLen] = '\0';
            ext = dot;
        }
        else
        {
            polystrncpy(base, origName, sizeof(base));
        }
    }
    else
    {
        polystrncpy(base, origName, sizeof(base));
    }

    // A project's folder can't have a longer name than a project; and the end of a name is never cut off
    char orig[kMaxFilePathLen + 1];
    const bool project = isFolder && joinPath(dstDir, origName, orig, sizeof(orig)) && isProject(fs, orig);
    const size_t longest = project ? kMaxProjectNameLen : static_cast<size_t>(kMaxFileNameLen);
    if (strlen(ext) + 5 > longest)
    {
        return false;
    }
    base[std::min(sizeof(base) - 1, longest - 4 - strlen(ext))] = '\0';

    char candidateName[kMaxFileNameLen + 16]{};
    for (int idx = 1; idx <= 999; ++idx)
    {
        snprintf(candidateName, sizeof(candidateName), "%s_%d%s", base, idx, ext);
        if (!joinPath(dstDir, candidateName, outPath, outSize))
        {
            return false;
        }
        if (!fs->exists(outPath))
        {
            return true;
        }
    }
    return false;
}

// "Name", then "Name_1", "Name_2"... A number that was deleted is not used again while there are higher ones
bool FileOpsWorker::numberedPath(FileSystem* fs, const char* dir, const char* wanted, char* path, int pathSize)
{
    char base[kMaxProjectNameLen + 1], entry[kMaxFilePathLen + 1], name[kMaxProjectNameLen + 16];
    polystrncpy(base, wanted, kMaxProjectNameLen - 4 + 1);
    const size_t length = strlen(base);
    if (!joinPath(dir, wanted, path, pathSize))
    {
        return false;
    }
    int highest = fs->exists(path) ? 0 : -1;
    if (!fs->nesDir_open(dir))
    {
        return false;
    }
    uint8_t isDir = 0, isHidden = 0;
    uint32_t size = 0;
    while (fs->nesDir_readItem(entry, &isDir, &isHidden, &size))
    {
        if (strncasecmp(entry, base, length) != 0 || entry[length] != '_')
        {
            continue;
        }
        int number = 0;
        const char* c = entry + length + 1;
        for (; *c >= '0' && *c <= '9' && number <= 999; ++c)
        {
            number = number * 10 + *c - '0';
        }
        if (*c == '\0' && number <= 999 && number > highest)
        {
            highest = number;
        }
    }
    fs->nesDir_close();
    if (highest < 0)
    {
        return true; // the first one has the project's own name
    }
    if (highest < 999)
    {
        snprintf(name, sizeof(name), "%s_%d", base, highest + 1);
        return joinPath(dir, name, path, pathSize) && !fs->exists(path);
    }
    return makeAutoRenamePath(fs, dir, base, false, path, pathSize); // what is free below
}

bool FileOpsWorker::startBatch(OpType op,
                               const char* srcDir,
                               const char* dstDir,
                               const BatchItem* items,
                               int itemCount,
                               const char* activeProjectPath)
{
    reset();
    if (fs == nullptr || scratch == nullptr || ioBuffer == nullptr || items == nullptr ||
        itemCount <= 0)
    {
        failWith("Invalid operation setup");
        return false;
    }

    FileRecovery::recover(fs); // what a failing card left last time

    opType = op;
    normalizePath(srcDir, srcRootDir, sizeof(srcRootDir));
    if (dstDir != nullptr)
    {
        normalizePath(dstDir, dstRootDir, sizeof(dstRootDir));
    }
    if (activeProjectPath != nullptr)
    {
        normalizePath(activeProjectPath, activeProjPath, sizeof(activeProjPath));
    }

    totalItems = (itemCount > kMaxBatchItems) ? kMaxBatchItems : itemCount;
    for (int i = 0; i < totalItems; ++i)
    {
        scratch->items[i] = items[i];
    }

    state = State::kRunning;
    currentItemIdx = 0;
    completedItems = 0;
    skippedItems = 0;
    scanActive = (op == OpType::kCopy);
    scanItemIdx = 0;
    totalBytes = 0;
    bytesCompleted = 0;
    totalFiles = 0;
    totalFolders = 0;
    spaceNeeded = 0;
    collisionKeepsTarget = false;
    filesCompleted = 0;
    uint64_t freeBytes = 0;
    if (!scanActive || !fs->getFreeSpace(freeBytes, clusterBytes))
    {
        clusterBytes = 0;
    }
    return true;
}

int FileOpsWorker::getDisplayCurrentIndex() const
{
    if (opType == OpType::kCopy && !scanActive && totalFiles > 0)
    {
        int cur = filesCompleted + 1;
        return (cur > totalFiles) ? totalFiles : cur;
    }
    if (totalItems <= 0)
    {
        return 0;
    }
    int cur = completedItems + 1;
    return (cur > totalItems) ? totalItems : cur;
}

int FileOpsWorker::getDisplayTotalCount() const
{
    if (opType == OpType::kCopy && !scanActive && totalFiles > 0)
    {
        return totalFiles;
    }
    return totalItems;
}

int FileOpsWorker::getProgressPercent() const
{
    if (totalItems <= 0)
    {
        return 0;
    }
    if (state == State::kDone)
    {
        return 100;
    }
    if (scanActive)
    {
        return 0;
    }

    if (opType == OpType::kCopy && totalBytes > 0)
    {
        uint64_t pct = (bytesCompleted * 100ULL) / totalBytes;
        if (pct > 99ULL)
        {
            pct = 99ULL;
        }
        return static_cast<int>(pct);
    }

    uint64_t basePct = (static_cast<uint64_t>(completedItems) * 100ULL) /
                       static_cast<uint64_t>(totalItems);
    if (basePct > 99ULL)
    {
        basePct = 99ULL;
    }
    return static_cast<int>(basePct);
}

void FileOpsWorker::cancel()
{
    if (state == State::kRunning || state == State::kWaitCollision)
    {
        closeOpenFiles();
        dirDepth = 0;
        FileRecovery::finish(fs);
        state = State::kCancelled;
    }
}

void FileOpsWorker::closeOpenFiles()
{
    if (fs != nullptr)
    {
        if (srcFileHandle != nullptr)
        {
            fs->closeFile(srcFileHandle);
            srcFileHandle = nullptr;
        }
        if (dstFileHandle != nullptr)
        {
            fs->closeFile(dstFileHandle);
            dstFileHandle = nullptr;
        }
    }
    removePart();
    fileCopyActive = false;
    currentFileSize = 0;
    currentFileCopied = 0;
}

void FileOpsWorker::removePart()
{
    const char* target = folderTarget[0] != '\0' ? folderTarget : copyTarget;
    if (target[0] == '\0')
    {
        return;
    }
    char part[kMaxFilePathLen + 1];
    bool clean = true;
    if (FileRecovery::besideTarget(target, FileRecovery::kPartName, part))
    {
        folderTarget[0] != '\0' ? fs->removeDirWithFiles(part) : fs->remove(part);
        clean = !fs->exists(part);
    }
    copyTarget[0] = '\0';
    folderTarget[0] = '\0';
    folderDepth = 0;
    FileRecovery::end(fs, clean);
}

// The part file is complete and closed: it takes the target's place. In a part folder it has its own name already
bool FileOpsWorker::finishFileCopy()
{
    if (folderTarget[0] != '\0')
    {
        newFileManager.updatePtiInstrumentName(copyTarget);
    }
    else
    {
        char part[kMaxFilePathLen + 1];
        FileRecovery::besideTarget(copyTarget, FileRecovery::kPartName, part);
        newFileManager.updatePtiInstrumentName(part, copyTarget);
        if (!FileRecovery::takePlace(fs, part, copyTarget))
        {
            return false;
        }
        FileRecovery::end(fs);
    }
    copyTarget[0] = '\0';
    return true;
}

bool FileOpsWorker::startFolderCopy(const char* srcPath, const char* dstPath)
{
    if (dirDepth >= kMaxDirDepth)
    {
        failWith("Folder nesting too deep");
        return false;
    }
    DirFrame& frame = scratch->dirStack[dirDepth];
    polystrncpy(frame.srcDir, srcPath, sizeof(frame.srcDir));
    frame.entryIndex = 0;
    if (folderTarget[0] == '\0' && !fs->exists(dstPath))
    {
        if (!FileRecovery::begin(fs, FileRecovery::Step::kCopy, dstPath))
        {
            failWith("Can't write on the card");
            return false;
        }
        if (!FileRecovery::besideTarget(dstPath, FileRecovery::kPartName, frame.dstDir) ||
            !fs->mkdir(0, frame.dstDir, true))
        {
            FileRecovery::end(fs);
            failWith("Create folder failed");
            return false;
        }
        polystrncpy(folderTarget, dstPath, sizeof(folderTarget));
        folderDepth = dirDepth + 1;
    }
    else
    {
        polystrncpy(frame.dstDir, dstPath, sizeof(frame.dstDir));
        if (!fs->exists(dstPath) && !fs->mkdir(0, dstPath, true))
        {
            failWith("Create folder failed");
            return false;
        }
    }
    ++dirDepth;
    return true;
}

// Everything in the folder on top of the stack is there
bool FileOpsWorker::finishFolderCopy()
{
    const DirFrame& frame = scratch->dirStack[dirDepth - 1];
    if (folderTarget[0] != '\0')
    {
        // A project in it gets the name and path that it will have
        const size_t partLength = strlen(scratch->dirStack[folderDepth - 1].dstDir);
        char finalDir[kMaxFilePathLen + 1];
        const int n = snprintf(finalDir, sizeof(finalDir), "%s%s", folderTarget, frame.dstDir + partLength);
        if (n < 0 || n >= static_cast<int>(sizeof(finalDir)))
        {
            return false;
        }
        newFileManager.updateProjectFileMetadata(frame.dstDir, finalDir);
        if (isProject(fs, frame.srcDir) && !isProject(fs, frame.dstDir))
        {
            return false;
        }
        if (dirDepth == folderDepth)
        {
            if (!FileRecovery::takePlace(fs, frame.dstDir, folderTarget))
            {
                return false;
            }
            folderTarget[0] = '\0';
            folderDepth = 0;
            FileRecovery::end(fs);
        }
    }
    --dirDepth;
    return true;
}

bool FileOpsWorker::keepsTarget() const
{
    const bool folder = targetIsFolder(fs, pendingDstPath);
    return folder != pendingIsFolder || isProject(fs, pendingDstPath) || (folder && opType == OpType::kMove);
}

bool FileOpsWorker::isProject(FileSystem* fs, const char* path)
{
    char file[kMaxFilePathLen + 1];
    return joinPath(path, "project.mt", file, sizeof(file)) && fs->exists(file);
}

const char* FileOpsWorker::renameItem(const char* path, const char* newName, const char* activeProjectPath)
{
    char from[kMaxFilePathLen + 1], to[kMaxFilePathLen + 1];
    normalizePath(path, from, sizeof(from));
    const size_t length = strlen(newName);
    if (length == 0 || length > kMaxFileNameLen || strpbrk(newName, "/\\:*?\"<>|") != nullptr || newName[0] == ' ' ||
        newName[length - 1] == ' ' || newName[length - 1] == '.')
    {
        return "This name is not possible";
    }
    if (isProtectedPath(from, activeProjectPath))
    {
        return "This item is in use or protected";
    }
    if (!FileRecovery::besideTarget(from, newName, to))
    {
        return "Name too long";
    }
    if (strcmp(from, to) == 0)
    {
        return nullptr;
    }
    const bool sameEntry = strcasecmp(from, to) == 0; // only capitals change: one entry, nothing to put back
    if (!sameEntry && fs->exists(to))
    {
        return "This name is taken";
    }
    FileRecovery::recover(fs);
    if (!sameEntry && !FileRecovery::begin(fs, FileRecovery::Step::kMove, to, from))
    {
        return "Can't write on the card";
    }
    const bool ok = fs->rename(from, to);
    if (!sameEntry)
    {
        FileRecovery::end(fs);
        FileRecovery::finish(fs);
    }
    if (!ok)
    {
        return "Rename failed";
    }
    newFileManager.updateProjectFileMetadata(to); // each does nothing if it isn't one
    newFileManager.updatePtiInstrumentName(to);
    FileRecovery::finish(fs);
    return nullptr;
}

void FileOpsWorker::failWith(const char* msg)
{
    closeOpenFiles();
    dirDepth = 0;
    polystrncpy(errorMsg, (msg != nullptr) ? msg : "Operation failed", sizeof(errorMsg));
    if (fs != nullptr)
    {
        FileRecovery::finish(fs);
    }
    state = State::kError;
}

void FileOpsWorker::step()
{
    if (state != State::kRunning)
    {
        return;
    }

    if (scanActive)
    {
        stepScan();
        return;
    }

    if (fileCopyActive)
    {
        stepActiveFileCopy();
        return;
    }

    if (dirDepth > 0)
    {
        stepDirCopy();
        return;
    }

    if (currentItemIdx >= totalItems)
    {
        FileRecovery::finish(fs);
        state = State::kDone;
        return;
    }

    beginNextTopItem();
}

static uint64_t onCard(uint32_t bytes, uint32_t clusterBytes)
{
    return clusterBytes == 0 ? bytes : (static_cast<uint64_t>(bytes) + clusterBytes - 1) / clusterBytes * clusterBytes;
}

// Asked before anything is written. What a copy replaces is deleted only after it, so it doesn't count as free
bool FileOpsWorker::enoughSpace()
{
    uint64_t freeBytes = 0;
    uint32_t cluster = 0;
    return !fs->getFreeSpace(freeBytes, cluster) || spaceNeeded + 4ull * cluster <= freeBytes;
}

void FileOpsWorker::stepScan()
{
    // Scan up to 16 entries per tick to compute total byte size & file count quickly
    for (int budget = 0; budget < 16; ++budget)
    {
        if (dirDepth > 0)
        {
            DirFrame& frame = scratch->dirStack[dirDepth - 1];
            if (!fs->nesDir_open(frame.srcDir))
            {
                failWith("Can't read a folder");
                return;
            }

            char entryName[kMaxFilePathLen + 1]{};
            uint8_t isDir = 0;
            uint8_t isHid = 0;
            uint32_t entrySize = 0;
            uint32_t idx = 0;
            bool found = false;

            while (fs->nesDir_readItem(entryName, &isDir, &isHid, &entrySize))
            {
                if (strcmp(entryName, ".") == 0 || strcmp(entryName, "..") == 0)
                {
                    continue;
                }
                if (idx == frame.entryIndex)
                {
                    found = true;
                    break;
                }
                ++idx;
            }
            fs->nesDir_close();

            if (!found)
            {
                --dirDepth;
                continue;
            }

            ++frame.entryIndex;

            if (isDir)
            {
                if (dirDepth < kMaxDirDepth)
                {
                    char childSrc[kMaxFilePathLen + 1];
                    if (joinPath(frame.srcDir, entryName, childSrc, sizeof(childSrc)))
                    {
                        DirFrame& nextFrame = scratch->dirStack[dirDepth++];
                        polystrncpy(nextFrame.srcDir, childSrc, sizeof(nextFrame.srcDir));
                        nextFrame.dstDir[0] = '\0';
                        nextFrame.entryIndex = 0;
                        spaceNeeded += clusterBytes;
                    }
                }
            }
            else
            {
                totalBytes += static_cast<uint64_t>(entrySize);
                spaceNeeded += onCard(entrySize, clusterBytes);
                ++totalFiles;
            }
            continue;
        }

        if (scanItemIdx >= totalItems)
        {
            scanActive = false;
            if (!enoughSpace())
            {
                failWith("Not enough space on the card");
            }
            return;
        }

        const BatchItem& item = scratch->items[scanItemIdx++];
        char itemPath[kMaxFilePathLen + 1];
        if (!joinPath(srcRootDir, item.name, itemPath, sizeof(itemPath)))
        {
            continue;
        }

        if (item.isFolder)
        {
            if (!isSelfOrDescendant(itemPath, dstRootDir))
            {
                dirDepth = 1;
                polystrncpy(scratch->dirStack[0].srcDir, itemPath, sizeof(scratch->dirStack[0].srcDir));
                scratch->dirStack[0].dstDir[0] = '\0';
                scratch->dirStack[0].entryIndex = 0;
                spaceNeeded += clusterBytes;
            }
        }
        else
        {
            const uint32_t size = fs->getFileSize(itemPath);
            totalBytes += static_cast<uint64_t>(size);
            spaceNeeded += onCard(size, clusterBytes);
            ++totalFiles;
        }
    }
}

void FileOpsWorker::beginNextTopItem()
{
    const BatchItem& item = scratch->items[currentItemIdx];
    polystrncpy(pendingItemName, item.name, sizeof(pendingItemName));
    pendingIsFolder = item.isFolder;
    polystrncpy(currentItemLabel, item.name, sizeof(currentItemLabel));

    if (!joinPath(srcRootDir, item.name, pendingSrcPath, sizeof(pendingSrcPath)))
    {
        failWith("Source path too long");
        return;
    }

    if (opType == OpType::kDelete)
    {
        if (isProtectedPath(pendingSrcPath, activeProjPath))
        {
            ++skippedItems;
            ++completedItems;
            ++currentItemIdx;
            return;
        }

        bool ok;
        if (item.isFolder)
        {
            // Under another name first: a power cut never leaves a project or folder with half of its files
            char old[kMaxFilePathLen + 1];
            ok = FileRecovery::besideTarget(pendingSrcPath, FileRecovery::kOldName, old) &&
                 FileRecovery::begin(fs, FileRecovery::Step::kDelete, pendingSrcPath) &&
                 fs->rename(pendingSrcPath, old) && fs->removeDirWithFiles(old);
            if (ok)
            {
                FileRecovery::end(fs);
            } // else the next start finishes it
        }
        else
        {
            ok = fs->remove(pendingSrcPath);
        }
        if (!ok)
        {
            failWith("Delete failed");
            return;
        }

        ++completedItems;
        ++currentItemIdx;
        return;
    }

    // Copy or Move
    if (opType == OpType::kMove && isProtectedPath(pendingSrcPath, activeProjPath))
    {
        failWith("Protected item");
        return;
    }

    if (isInWorkspace(dstRootDir))
    {
        failWith("The open project is protected");
        return;
    }

    if (item.isFolder && isSelfOrDescendant(pendingSrcPath, dstRootDir))
    {
        failWith("Cannot copy/move into self");
        return;
    }

    if (!joinPath(dstRootDir, item.name, pendingDstPath, sizeof(pendingDstPath)))
    {
        failWith("Target path too long");
        return;
    }

    if (numbered)
    {
        if (!numberedPath(fs, dstRootDir, pendingItemName, pendingDstPath, sizeof(pendingDstPath)))
        {
            failWith("No number left: delete old backups");
            return;
        }
        executeResolvedTopItem(pendingSrcPath, pendingDstPath, pendingIsFolder);
        return;
    }

    // Copying onto exact same path (e.g. same-dir Paste) -> auto-rename or collision
    const bool samePath = (strcasecmp(pendingSrcPath, pendingDstPath) == 0);
    if (opType == OpType::kMove && samePath)
    {
        ++skippedItems;
        ++completedItems;
        ++currentItemIdx;
        return;
    }

    if (fs->exists(pendingDstPath))
    {
        if (samePath && opType == OpType::kCopy)
        {
            // Same-directory duplicate: auto-rename immediately
            char renamedDst[kMaxFilePathLen + 1];
            if (!makeAutoRenamePath(fs,
                                    dstRootDir,
                                    pendingItemName,
                                    pendingIsFolder,
                                    renamedDst,
                                    sizeof(renamedDst)))
            {
                failWith("Auto-rename failed");
                return;
            }
            polystrncpy(pendingDstPath, renamedDst, sizeof(pendingDstPath));
            executeResolvedTopItem(pendingSrcPath, pendingDstPath, pendingIsFolder);
            return;
        }

        // "Replace all" doesn't mean a project, or a whole folder by a move: those are asked about one by one
        if (stickyCollisionAction != CollisionAction::kNone &&
            !(stickyCollisionAction == CollisionAction::kOverwrite && keepsTarget()))
        {
            resolveCollision(stickyCollisionAction, true);
            return;
        }

        polystrncpy(collisionTargetName, pendingItemName, sizeof(collisionTargetName));
        collisionKeepsTarget = keepsTarget();
        state = State::kWaitCollision;
        return;
    }

    executeResolvedTopItem(pendingSrcPath, pendingDstPath, pendingIsFolder);
}

void FileOpsWorker::resolveCollision(CollisionAction action, bool applyToAll)
{
    if (state != State::kWaitCollision && state != State::kRunning)
    {
        return;
    }

    if (action == CollisionAction::kCancel)
    {
        cancel();
        return;
    }

    if (action == CollisionAction::kOverwrite && keepsTarget())
    {
        state = State::kWaitCollision; // another name, or skip
        return;
    }

    if (applyToAll)
    {
        stickyCollisionAction = action;
    }

    state = State::kRunning;

    if (action == CollisionAction::kSkip)
    {
        if (opType == OpType::kCopy && !pendingIsFolder)
        {
            bytesCompleted += static_cast<uint64_t>(fs->getFileSize(pendingSrcPath));
            ++filesCompleted;
        }
        ++skippedItems;
        ++completedItems;
        ++currentItemIdx;
        return;
    }

    if (action == CollisionAction::kAutoRename)
    {
        char renamedDst[kMaxFilePathLen + 1];
        if (!makeAutoRenamePath(fs,
                                dstRootDir,
                                pendingItemName,
                                pendingIsFolder,
                                renamedDst,
                                sizeof(renamedDst)))
        {
            failWith("Auto-rename failed");
            return;
        }
        polystrncpy(pendingDstPath, renamedDst, sizeof(pendingDstPath));
        executeResolvedTopItem(pendingSrcPath, pendingDstPath, pendingIsFolder);
        return;
    }

    // Overwrite
    if (isProtectedPath(pendingDstPath, activeProjPath))
    {
        failWith("Target is protected");
        return;
    }

    executeResolvedTopItem(pendingSrcPath, pendingDstPath, pendingIsFolder);
}

void FileOpsWorker::executeResolvedTopItem(const char* srcPath, const char* dstPath, bool isFolder)
{
    if (opType == OpType::kMove)
    {
        const bool moved = FileRecovery::begin(fs, FileRecovery::Step::kMove, dstPath, srcPath) &&
                           FileRecovery::takePlace(fs, srcPath, dstPath);
        FileRecovery::end(fs);
        if (!moved)
        {
            failWith("Move failed");
            return;
        }
        if (isFolder)
        {
            newFileManager.updateProjectFileMetadata(dstPath);
        }
        else
        {
            newFileManager.updatePtiInstrumentName(dstPath);
        }
        ++completedItems;
        ++currentItemIdx;
        return;
    }

    // Copy
    if (!isFolder)
    {
        if (!startFileCopy(srcPath, dstPath))
        {
            failWith("File copy failed");
            return;
        }
        return;
    }

    startFolderCopy(srcPath, dstPath);
}

bool FileOpsWorker::startFileCopy(const char* srcPath, const char* dstPath)
{
    if (targetIsFolder(fs, dstPath)) // a file never replaces a folder
    {
        return false;
    }
    auto [srcOk, srcH] = fs->openFile(srcPath, FileSystem::kRead);
    if (!srcOk || srcH == nullptr)
    {
        return false;
    }

    char part[kMaxFilePathLen + 1];
    const bool inPartFolder = folderTarget[0] != '\0';
    if (inPartFolder)
    {
        polystrncpy(part, dstPath, sizeof(part));
    }
    else if (!FileRecovery::besideTarget(dstPath, FileRecovery::kPartName, part) ||
             !FileRecovery::begin(fs, FileRecovery::Step::kCopy, dstPath))
    {
        fs->closeFile(srcH);
        return false;
    }
    polystrncpy(copyTarget, dstPath, sizeof(copyTarget));
    auto [dstOk, dstH] = fs->openFile(part, FileSystem::kWriteCreateNew);
    if (!dstOk || dstH == nullptr)
    {
        fs->closeFile(srcH);
        return false;
    }

    srcFileHandle = srcH;
    dstFileHandle = dstH;
    currentFileSize = fs->getFileSize(srcFileHandle);
    currentFileCopied = 0;
    fileCopyActive = true;
    return true;
}

void FileOpsWorker::stepActiveFileCopy()
{
    int32_t bytesRead = fs->readFile(ioBuffer, kCopyIoBufBytes, srcFileHandle);
    if (bytesRead < 0)
    {
        failWith("Read error");
        return;
    }

    if (bytesRead > 0)
    {
        int32_t bytesWritten = fs->writeFile(ioBuffer, static_cast<size_t>(bytesRead), dstFileHandle);
        if (bytesWritten != bytesRead)
        {
            failWith("Write error (SD full?)");
            return;
        }
        currentFileCopied += static_cast<uint64_t>(bytesRead);
        bytesCompleted += static_cast<uint64_t>(bytesRead);
    }

    if (bytesRead < static_cast<int32_t>(kCopyIoBufBytes))
    {
        if (currentFileCopied != currentFileSize) // Polyend's version took any short read for the end of the file
        {
            failWith("Read error");
            return;
        }
        fs->closeFile(srcFileHandle);
        fs->closeFile(dstFileHandle);
        srcFileHandle = nullptr;
        dstFileHandle = nullptr;
        char part[kMaxFilePathLen + 1];
        polystrncpy(part, copyTarget, sizeof(part));
        if (folderTarget[0] == '\0')
        {
            FileRecovery::besideTarget(copyTarget, FileRecovery::kPartName, part);
        }
        if (fs->getFileSize(part) != currentFileSize || !finishFileCopy())
        {
            failWith("Write error (SD full?)");
            return;
        }
        fileCopyActive = false;
        ++filesCompleted;
        if (dirDepth == 0)
        {
            ++completedItems;
            ++currentItemIdx;
        }
    }
}

void FileOpsWorker::stepDirCopy()
{
    DirFrame& frame = scratch->dirStack[dirDepth - 1];

    if (!fs->nesDir_open(frame.srcDir))
    {
        failWith("Can't read a folder"); // Polyend's version counted it as copied
        return;
    }

    char entryName[kMaxFilePathLen + 1]{};
    uint8_t isDir = 0;
    uint8_t isHid = 0;
    uint32_t entrySize = 0;
    uint32_t idx = 0;
    bool found = false;

    while (fs->nesDir_readItem(entryName, &isDir, &isHid, &entrySize))
    {
        if (strcmp(entryName, ".") == 0 || strcmp(entryName, "..") == 0)
        {
            continue;
        }
        if (idx == frame.entryIndex)
        {
            found = true;
            break;
        }
        ++idx;
    }
    fs->nesDir_close();

    if (!found)
    {
        if (!finishFolderCopy())
        {
            failWith("Create folder failed");
            return;
        }
        if (dirDepth == 0)
        {
            ++completedItems;
            ++currentItemIdx;
        }
        return;
    }

    ++frame.entryIndex;

    char childSrc[kMaxFilePathLen + 1];
    char childDst[kMaxFilePathLen + 1];
    if (!joinPath(frame.srcDir, entryName, childSrc, sizeof(childSrc)) ||
        !joinPath(frame.dstDir, entryName, childDst, sizeof(childDst)))
    {
        failWith("Nested path too long");
        return;
    }

    polystrncpy(currentItemLabel, entryName, sizeof(currentItemLabel));

    if (isDir)
    {
        // Folders are merged; a project that is there already stays, and the copy gets a number
        if (folderTarget[0] == '\0' && isProject(fs, childDst))
        {
            char other[kMaxFilePathLen + 1];
            if (!makeAutoRenamePath(fs, frame.dstDir, entryName, true, other, sizeof(other)))
            {
                failWith("Auto-rename failed");
                return;
            }
            polystrncpy(childDst, other, sizeof(childDst));
        }
        startFolderCopy(childSrc, childDst);
    }
    else
    {
        if (!startFileCopy(childSrc, childDst))
        {
            failWith("Subfile copy failed");
            return;
        }
    }
}
