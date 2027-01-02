#pragma once
// Twisted (TG-177): when the open project's sounds are compared with the card and written down (engines/ProjectSounds.h)
#include "config.h"
#ifdef FEATURE_SYNTH
namespace project_sounds_service
{
void opened();  // a project has been loaded into the workspace
void changed(); // a synth part was saved there
void service(); // file manager idle time
void beforePatch(); // a patch is about to be written to the workspace: what put() changed in it is written down first
bool keep(const char* file); // what the parts play now is written down, and a copy of it as `file` (TG-119). false: not possible now
void restored(int part, const char* file); // the part has a sound that was kept so: where that is on this card now, or from the file
void beforeSave(); // the workspace is about to be copied to the project
bool projectOnly(int part); // the part plays a voice that only this project has
bool isLost(int part);      // the part plays a stand-in: its own sound is not on the card (TG-181)
} // namespace project_sounds_service
#else
namespace project_sounds_service
{
inline void opened() {}
inline void changed() {}
inline void service() {}
inline void beforePatch() {}
inline void beforeSave() {}
} // namespace project_sounds_service
#endif
