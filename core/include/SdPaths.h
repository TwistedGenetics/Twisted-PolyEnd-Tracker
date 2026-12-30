#pragma once
// Twisted (CE-023): where the Tracker's own folders are. CE 1.1.1 keeps them in /System, all firmware before that in the
// root of the card. Which one is used:
//   1. /System, once kLayoutFile is there: it is written when everything has been copied (SystemFolder, CE-024)
//   2. else the old folder, if the card has it
//   3. else the one in /System, if the card has it (a card made for CE 1.1.1)
//   4. else the old one
// Not moved: /Crafty and the DX folders (projects and presets name files in them), trackerConfig, and the user's folders
#include "Platform.h"

namespace SdPaths
{
enum Folder : uint8_t
{
    kEffects,
    kEnvelopes,
    kFonts,
    kImages,
    kSnapshots,
    kThemes,
    kPatches,
    kFolderCount
};
inline constexpr const char* kOld[kFolderCount] = { "Effects",   "Envelopes", "Fonts",  "Images",
                                                    "Snapshots", "Themes",    "Patches" };
inline constexpr const char* kNew[kFolderCount] = { "System/Effects", "System/Envelopes", "System/Fonts",
                                                    "System/Images",  "System/Snapshots", "System/Themes",
                                                    "System/Synths/Patches" };
inline constexpr char kLayoutFile[] = "System/TWLAYOUT.TXT";

const char* dir(FileSystem* fs, Folder folder); // no '/' at either end
bool isSystemInUse(FileSystem* fs);
void ensureDir(FileSystem* fs, const char* path); // with the folders above it
void reset();                                     // another card, or the layout has changed
} // namespace SdPaths
