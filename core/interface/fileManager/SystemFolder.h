#pragma once
// Twisted (CE-024): copies the Tracker's own folders from the root of the card into /System, or back. Copies only: nothing
// is deleted or replaced. The firmware changes over with one small file at the very end (SdPaths::kLayoutFile), so whatever
// stops it before that (power, Cancel, a full card) leaves the card working as before, and the next run goes on.
#include "SdPaths.h"
#include "config.h"

// The Original Tracker has no room for it in its flash (1 MB). It understands both layouts, but does not migrate
#if defined(PLATFORM_IMX) || defined(TW_HOST_TEST)
#define TW_SYSTEM_FOLDER 1
#else
#define TW_SYSTEM_FOLDER 0
#endif

class SystemFolder
{
  public:
    enum class State : uint8_t
    {
        kIdle,
        kLooking, // step() counts
        kAsk,     // counts() are complete: go() or cancel()
        kCopying,
        kDone,
        kError
    };
    struct Counts
    {
        int files = 0;     // in the folders that are used now
        int fresh = 0;     // not on the other side yet
        int different = 0; // there, with another size. Same size: compared while copying
        uint64_t bytes = 0;
        uint64_t needed = 0;
        uint64_t freeBytes = 0;
        bool spaceKnown = false;
    };
    static constexpr uint32_t kIoBytes = 32 * 1024;

    // toSystem false: back to the old folders. ioBuffer: kIoBytes, 32-bit aligned
    void start(FileSystem* fileSystem, bool toSystem, uint8_t* ioBuffer);
    void step(); // one piece of work, at most kIoBytes
    void go();
    void cancel();

    State getState() const { return state; }
    const Counts& counts() const { return count; }
    bool isToSystem() const { return toSystem; }
    int getCopied() const { return copied; }
    int getSetAside() const { return setAside; } // different ones that got a number
    int getPercent() const;
    const char* getError() const { return error; }

  private:
    static constexpr int kMaxDepth = 8;
    enum class Work : uint8_t
    {
        kNext,
        kCompare,
        kCopy
    };
    bool enter();    // the next of the folders. false: none left
    bool nextFile(); // from and to. false: end, or error
    void stepCopy();
    bool prepare();
    bool startCopy();
    bool putAside();
    void closeFiles();
    void fail(const char* text);
    void finishAll();

    FileSystem* fs = nullptr;
    uint8_t* io = nullptr;
    State state = State::kIdle;
    Work work = Work::kNext;
    bool toSystem = true;
    bool partOpen = false;
    Counts count;
    int copied = 0;
    int setAside = 0;
    uint64_t bytesDone = 0;
    const char* error = "";

    int folder = -1;
    int depth = 0; // 0: go to the next of the folders
    uint16_t index[kMaxDepth]{};
    uint16_t length[kMaxDepth]{}; // of "below" in each depth
    char below[kMaxFilePathLen + 1]{};
    char from[kMaxFilePathLen + 1]{};
    char to[kMaxFilePathLen + 1]{};
    uint32_t size = 0;
    uint32_t done = 0;
    FileSystem::FileHandle reading = nullptr;
    FileSystem::FileHandle other = nullptr;
};
