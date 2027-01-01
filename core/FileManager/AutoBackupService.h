#pragma once
// Twisted (TG-170, 171): gives the automatic backups (interface/fileManager/AutoBackup.h) the Tracker's idle time
#include "config.h"
#ifdef FEATURE_SYNTH
namespace auto_backup_service
{
void service(bool mayUseCard, bool savingWorkspace); // every time round the main loop
void opened();  // a project has been loaded
void saved();   // the workspace has been copied to the project
void letGo();   // before anything else uses the card, or the File Manager's memory
void changed(); // the open project is not as it was
void showSettings(); // into the Config menu's two values
void setFromMenu();
extern uint8_t menuOnSave, menuMinutes;
} // namespace auto_backup_service
#else
namespace auto_backup_service
{
inline void service(bool, bool) {}
inline void opened() {}
inline void saved() {}
inline void letGo() {}
inline void changed() {}
} // namespace auto_backup_service
#endif
