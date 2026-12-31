#ifndef FILEMANAGER_GROOVESTORE_H_
#define FILEMANAGER_GROOVESTORE_H_

// Twisted (TG-074): four grooves of your own, for all projects: Grooves/My Grooves.twg on the card. A new file is written
// beside the old one and takes its place, so a power cut leaves one of the two whole.
#include "PatternTools.h"

#if TW_PATTERN_TOOLS
namespace GrooveStore
{
constexpr int kSlots = 4;
void load();                                                   // from the card, when the tool is opened
const PatternTools::Groove* get(int slot);                     // nullptr: empty
bool put(int slot, const PatternTools::Groove& groove);        // false: not on the card; it stays until the Tracker is switched off
int firstEmpty();                                              // -1: none is
} // namespace GrooveStore
#endif

#endif
