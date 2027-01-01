#include "AutoBackupService.h"
#ifdef FEATURE_SYNTH

#include "Platform.h"
#include "Tracker.h"
#include "TwistedCrash.h"
#include "core/interface.h"
#include "core/interfacePopups.h"
#include "fileManager.h"
#include "fileManager/AutoBackup.h"
#include "fileManager/FileManagerModule.h"
#include "mtSequencer.h"
#include "sampleEditor/sampleEditor.h"
#include "sampleRecorder/sampleRecorder.h"

extern uint8_t externalRamScratchBuff[];

#define TW_TEXT_(x) #x
#define TW_TEXT(x) TW_TEXT_(x)

namespace auto_backup_service
{
uint8_t menuOnSave = 0, menuMinutes = 0;
namespace
{
// Above the SD preview's 320 KB and below the text viewer's part (386 KB). The File Manager and the Sample Editor's effects use
// it too: letGo() when they start, and nothing runs while they are on the screen
constexpr uint32_t kOffset = 324 * 1024;
static_assert(kOffset + AutoBackup::kMemory <= 386 * 1024);

AutoBackup backup;
uint32_t changes = 0;
uint32_t msNow() { return Tracker::getInstance()->getPlatform()->getTimer()->millis(); }
bool loaded = false;
constexpr uint8_t kMinutes[] = { 0, 5, 10, 15, 30 };
} // namespace

void showSettings()
{
    menuOnSave = backup.get().onSave;
    menuMinutes = 0;
    for (uint8_t i = 0; i < sizeof(kMinutes); i++)
        if (kMinutes[i] == backup.get().minutes)
            menuMinutes = i;
}

void setFromMenu()
{
    AutoBackup::Settings s;
    s.onSave = menuOnSave != 0;
    s.minutes = kMinutes[menuMinutes < sizeof(kMinutes) ? menuMinutes : 0];
    if (!backup.store(newFileManager.getFileSystem(), s))
        mtPopups.show(0, "Can't write on the card");
}

void service(bool mayUseCard, bool savingWorkspace)
{
    FileSystem* const fs = newFileManager.getFileSystem();
    if (!fs->isSdCardInserted())
    {
        letGo();
        loaded = false;
        return;
    }
    if (!loaded && mayUseCard)
    {
        backup.load(fs);
        showSettings();
        loaded = true;
    }
    if (backup.get().minutes == 0 && !backup.get().onSave && !backup.isBusy())
        return;
    char path[kMaxFilePathLen + 1] = "";
    if ((mtProject.values.projectNotSavedFlag & 2) == 0 && newFileManager.getCurrentProjectName()[0] != '\0')
        newFileManager.getCurrentProjectPathWithName(path, sizeof(path));
    AutoBackup::Now now{};
    now.ms = msNow();
    now.saving = savingWorkspace;
    now.changes = changes;
    now.savedPath = path;
    now.mayRun = mayUseCard && !twSafeBoot && !sequencer.isPlay() && !sequencer.isRec() && !mtInterface.isOnScreenModule(&fileManagerModule) &&
                 !mtInterface.isOnScreenModule(&sampleEditor) && !mtInterface.isOnScreenModule(&sampleRecorder);
    const auto tellPath = [](const char* dir, const char* finalPath) { newFileManager.updateProjectFileMetadata(dir, finalPath); };
    if (backup.service(fs, now, externalRamScratchBuff + kOffset, { tellPath, TW_TEXT(FW_VER_MAJOR) "." TW_TEXT(FW_VER_MINOR) "." TW_TEXT(FW_VER_PATCH) }) != AutoBackup::Said::kNothing)
        mtPopups.show(0, backup.line1(), backup.line2());
}

void opened() { backup.opened(msNow()); }
void saved() { backup.saved(changes); }
void letGo() { backup.letGo(); }
void changed() { changes++; }
} // namespace auto_backup_service
#endif
