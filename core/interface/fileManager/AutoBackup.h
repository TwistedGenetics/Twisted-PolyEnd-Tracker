#ifndef INTERFACE_FILEMANAGER_AUTOBACKUP_H_
#define INTERFACE_FILEMANAGER_AUTOBACKUP_H_

// Twisted (TG-170, 171): backups without being asked, after a save and every so many minutes. The same backups as with
// Project Tools: numbered, each file once, nothing is ever deleted.
//
// Playback comes first: it only works while nothing plays, a step at a time, and gives way at once. What has arrived on the card
// stays, so the next try goes on from there. It has no memory of its own: it borrows the File Manager's, which is free while
// that screen is closed. Whoever needs that memory, the card or the project calls letGo() first.
#include "ProjectJob.h"

class AutoBackup
{
  public:
    static constexpr char kSettings[] = "Project Backups/Settings.txt"; // none: off
    static constexpr uint32_t kMemory = sizeof(ProjectJob) + ProjectJob::kIoBytes;
    static constexpr uint32_t kQuietMs = 3000;      // after playback, a save or a change of the project
    static constexpr uint32_t kTryAgainMs = 60000;  // after an error

    struct Settings
    {
        bool onSave = false;
        uint8_t minutes = 0; // 0: off, 5, 10, 15, 30
    };
    struct Now // what the Tracker is doing
    {
        uint32_t ms;
        bool mayRun;       // nothing plays or records, no other file operation, the memory is free, the card is in
        bool saving;       // the workspace is being saved: wait, it is soon over
        uint32_t changes;  // another number after every change of the project
        const char* savedPath; // of the open project; "": never saved
    };
    enum class Said : uint8_t
    {
        kNothing,
        kDone,
        kFailed
    };

    void load(FileSystem* fs);
    bool store(FileSystem* fs, const Settings& s);
    const Settings& get() const { return settings; }

    void opened(uint32_t ms); // another project: the minutes start again
    void saved(uint32_t changes) // Now::changes at that time
    {
        wantSaved = settings.onSave;
        savedAt = changes;
    }
    // memory: kMemory bytes, 32-bit aligned
    Said service(FileSystem* fs, const Now& now, void* memory, const ProjectJob::Host& host);
    void letGo();
    bool isBusy() const { return job != nullptr; }
    const char* line1() const { return said[0]; }
    const char* line2() const { return said[1]; }

  private:
    Settings settings;
    ProjectJob* job = nullptr;
    bool ofWorkspace = false; // the job that runs
    bool wantSaved = false;
    uint32_t quietSince = 0, timerFrom = 0, notBefore = 0;
    uint32_t seen = 0, backedUp = 0, savedAt = 0, jobOf = 0; // values of Now::changes
    bool waits = false;
    static char said[2][80];
};

#endif
