#ifndef INTERFACE_FILEMANAGER_FILEOPSWORKER_H_
#define INTERFACE_FILEMANAGER_FILEOPSWORKER_H_

#include "Platform.h"
#include "config.h"

#include <cstdint>

class FileOpsWorker
{
  public:
    enum class OpType : uint8_t
    {
        kNone = 0,
        kCopy,
        kMove,
        kDelete
    };

    enum class State : uint8_t
    {
        kIdle = 0,
        kRunning,
        kWaitCollision,
        kDone,
        kCancelled,
        kError
    };

    enum class CollisionAction : uint8_t
    {
        kNone = 0,
        kOverwrite,
        kSkip,
        kAutoRename,
        kCancel
    };

    struct BatchItem
    {
        char name[kMaxFileNameLen + 1];
        bool isFolder;
    };

    struct DirFrame
    {
        char srcDir[kMaxFilePathLen + 1];
        char dstDir[kMaxFilePathLen + 1];
        uint32_t entryIndex;
    };

    static constexpr int kMaxBatchItems = kMaxFilesListLength;
    static constexpr int kMaxDirDepth = 16;
    static constexpr size_t kMaxProjectNameLen = 32; // PROJECT_NAME_SIZE - 1
    static constexpr uint32_t kCopyIoBufBytes = 32 * 1024;

    struct ScratchLayout
    {
        BatchItem items[kMaxBatchItems];
        DirFrame dirStack[kMaxDirDepth];
    };

    void init(FileSystem* fileSystem, uint8_t* scratchMem, uint32_t scratchBytes, uint8_t* ioBuf);

    bool startBatch(OpType op,
                    const char* srcDir,
                    const char* dstDir,
                    const BatchItem* items,
                    int itemCount,
                    const char* activeProjectPath);

    void step();
    void resolveCollision(CollisionAction action, bool applyToAll);
    void numberAll() { numbered = true; } // TG-005, after startBatch: never ask, never replace; the newest copy has the highest number
    void cancel();
    void reset();
    // A new name in the same folder. nullptr: done. Else the reason, for the screen
    const char* renameItem(const char* path, const char* newName, const char* activeProjectPath);

    State getState() const { return state; }
    OpType getOpType() const { return opType; }
    bool isScanning() const { return scanActive; }
    int getCompletedCount() const { return completedItems; }
    int getTotalCount() const { return totalItems; }
    int getSkippedCount() const { return skippedItems; }
    int getDisplayCurrentIndex() const;
    int getDisplayTotalCount() const;
    int getProgressPercent() const;
    const char* getCurrentItemName() const { return currentItemLabel; }
    const char* getCollisionTargetName() const { return collisionTargetName; }
    const char* getErrorMessage() const { return errorMsg; }
    // A project is there, or a whole folder would go: then only another name, or skip
    bool isOverwriteOffered() const { return !collisionKeepsTarget; }

    static bool isProtectedPath(const char* relPath, const char* activeProjectPath);
    static bool isProject(FileSystem* fs, const char* path); // is never replaced by a copy or a move
    static bool isInWorkspace(const char* dir); // the open project: nothing is put there
    static bool isSelfOrDescendant(const char* srcPath, const char* dstDir);
    static void normalizePath(const char* inPath, char* outPath, int outSize);
    static bool joinPath(const char* dir, const char* name, char* outPath, int outSize);
    static bool numberedPath(FileSystem* fs, const char* dir, const char* wanted, char* path, int pathSize);
    static bool makeAutoRenamePath(FileSystem* fs,
                                   const char* dstDir,
                                   const char* origName,
                                   bool isFolder,
                                   char* outPath,
                                   int outSize);

  private:

    void stepScan();
    void beginNextTopItem();
    void executeResolvedTopItem(const char* srcPath, const char* dstPath, bool isFolder);
    void stepActiveFileCopy();
    void stepDirCopy();
    bool startFileCopy(const char* srcPath, const char* dstPath);
    // Twisted: a new file or folder is written under another name beside its target (FileRecovery::kPartName) and takes
    // the target's place only when every byte is there. Until then nothing that was on the card is touched.
    bool finishFileCopy();
    bool startFolderCopy(const char* srcPath, const char* dstPath);
    bool finishFolderCopy();
    bool enoughSpace();
    bool keepsTarget() const;
    void removePart();
    void closeOpenFiles();
    void failWith(const char* msg);

    FileSystem* fs = nullptr;
    ScratchLayout* scratch = nullptr;
    uint8_t* ioBuffer = nullptr;

    OpType opType = OpType::kNone;
    State state = State::kIdle;

    char srcRootDir[kMaxFilePathLen + 1]{};
    char dstRootDir[kMaxFilePathLen + 1]{};
    char activeProjPath[kMaxFilePathLen + 1]{};

    int totalItems = 0;
    int currentItemIdx = 0;
    int completedItems = 0;
    int skippedItems = 0;

    CollisionAction stickyCollisionAction = CollisionAction::kNone;
    char pendingSrcPath[kMaxFilePathLen + 1]{};
    char pendingDstPath[kMaxFilePathLen + 1]{};
    char pendingItemName[kMaxFileNameLen + 1]{};
    bool pendingIsFolder = false;
    bool numbered = false;

    int dirDepth = 0;

    // Pre-scan state for byte-weighted copy progress
    bool scanActive = false;
    int scanItemIdx = 0;
    uint64_t totalBytes = 0;
    uint64_t bytesCompleted = 0;
    int totalFiles = 0;
    int totalFolders = 0;
    uint64_t spaceNeeded = 0;
    uint32_t clusterBytes = 0;
    int filesCompleted = 0;

    bool fileCopyActive = false;
    FileSystem::FileHandle srcFileHandle = nullptr;
    FileSystem::FileHandle dstFileHandle = nullptr;
    uint64_t currentFileSize = 0;
    uint64_t currentFileCopied = 0;
    char copyTarget[kMaxFilePathLen + 1]{}; // empty: no part file on the card
    char folderTarget[kMaxFilePathLen + 1]{}; // empty: no part folder; else the name it will get
    int folderDepth = 0;                      // of the part folder in dirStack

    char currentItemLabel[64]{};
    bool collisionKeepsTarget = false;
    char collisionTargetName[kMaxFileNameLen + 1]{};
    char errorMsg[64]{};
};

#endif /* INTERFACE_FILEMANAGER_FILEOPSWORKER_H_ */
