#pragma once
// Twisted (TG-086, 087): patterns that are kept beside the song. Eight snapshots belong to the project and lie in its patterns
// folder; eight clips are for all projects ("Pattern Clips" on the card). Older firmware ignores both.
#include "PatternTools.h"
#if TW_PATTERN_TOOLS
namespace PatternStore
{
constexpr int kSlots = 8;
constexpr int kFrozen = 48;
// frozen: what stood in the place of a frozen sample, with the project (TG-119). Not by its instrument: that can be copied, moved
// and replaced. By the content of its sample
struct Frozen
{
    uint32_t mark = 0, length = 0; // of the sample; mark: of all of its sound
    uint8_t instrument = 0, track = 0, step = 0, pattern = 0; // where its note was put
    uint8_t synths = 0, spare[3] = {}; // a bit for each part whose sound is kept
    SynthPartSettings part[3] = {};
};
enum class Shelf : uint8_t { snapshots, clips, frozen };
void open(Shelf shelf);                 // looks at what there is
bool has(Shelf shelf, int slot);
int firstEmpty(Shelf shelf);            // -1: none
// held: what of the pattern was selected. false: the card is full or missing; what the slot had is still there
bool put(Shelf shelf, int slot, const PatternTools::Pattern& pattern, const PatternTools::Area& held, const Frozen* frozen = nullptr);
bool get(Shelf shelf, int slot, PatternTools::Pattern& to, PatternTools::Area& held, Frozen* frozen = nullptr); // false: empty or damaged
uint32_t soundMark(int instrument, uint8_t* io, uint32_t size); // of the audio in its file, whatever else is in there. 0: not readable
bool sameFile(FileSystem* fs, const char* a, const char* b);
bool frozenAt(int slot, Frozen& to); // without its pattern. false: empty, or not whole
// The files with the sound of a frozen synth part, and with what that needs (ProjectSounds.h); in the workspace, without .patch
void frozenPatch(char (&to)[48], int slot, int part);
void frozenSounds(char (&to)[48], int slot);
// Folders with "patterns" in them: open and save. Each slot arrives with all that belongs to it or stays as it was there.
// false: not all of them. keepFrozen: a freeze that only the destination has stays
bool copySnapshots(const char* fromProject, const char* toProject, bool keepFrozen = false);
} // namespace PatternStore
#endif
