#pragma once
// Twisted (TG-086, 087): patterns that are kept beside the song. Eight snapshots belong to the project and lie in its patterns
// folder; eight clips are for all projects ("Pattern Clips" on the card). Older firmware ignores both.
#include "PatternTools.h"
#if TW_PATTERN_TOOLS
namespace PatternStore
{
constexpr int kSlots = 8;
enum class Shelf : uint8_t { snapshots, clips };
void open(Shelf shelf);                 // looks at what there is
bool has(Shelf shelf, int slot);
int firstEmpty(Shelf shelf);            // -1: none
// held: what of the pattern was selected. false: the card is full or missing; what the slot had is still there
bool put(Shelf shelf, int slot, const PatternTools::Pattern& pattern, const PatternTools::Area& held);
bool get(Shelf shelf, int slot, PatternTools::Pattern& to, PatternTools::Area& held); // false: empty or damaged
void copySnapshots(const char* fromProject, const char* toProject); // folders with "patterns" in them: open and save
} // namespace PatternStore
#endif
