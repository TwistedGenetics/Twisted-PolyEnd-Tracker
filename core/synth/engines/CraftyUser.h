#pragma once
// Twisted: CRAFTY's user wavetables. Serum / Vital wavetables (or single-cycle WAVs) in the SD card's
// /Crafty/Wavetables folder become CRAFTY's USER banks, and a Crafty Synth user file
// (/Crafty/Crafty Synth.user, from the plugin) brings its user presets and banks too.
// The folder is read in the file manager's idle time, one file per call.

#include <cstdint>

// a wavetable file, as the editor's Status row tells it (TG-111)
enum class TableState : uint8_t
{
    kOff,
    kLoading,
    kLoaded,
    kMissing,
    kNotWav,
    kBadFormat,
    kReadError,
    kSilent,
    kScanning,
    kNoVoice,
};

namespace polysynth
{
class Patch;
}

#ifdef FEATURE_SYNTH
// For the synth screens (TG-112, 113, 181). All false or -1 for another synth's patch
bool twistedCraftyTables(const polysynth::Patch& patch, int ids[2]); // its wavetable files. 0: the bank
int twistedCraftyTableOfParam(const polysynth::Patch& patch, int paramId); // table 0 or 1, for its file, bank and position
// The wave as the oscillator reads it: -127 to 127. place: 0 to 127 in the table. waves: how many the table has
bool twistedCraftyWave(const polysynth::Patch& patch, int table, int8_t* points, int count, uint8_t& place, uint8_t& waves);
float twistedCraftyFilterKind(const polysynth::Patch& patch); // CRAFTY: 0 low, 0.5 band, 1 high pass; -1: none of them (TG-116)
void twistedCraftyService();     // call from the main loop when the file manager is idle
void twistedCraftyRequestScan(); // read the folder again (a CRAFTY instrument was made)
void twistedCraftyBuildTables(); // every main-loop pass: build the wavetable banks the voices are waiting for
TableState twistedCraftyTableState(int id, int table); // table 0 or 1
int twistedCraftyRandomTable();                               // any wavetable file on the card (0: none)
const uint8_t* twistedCraftyUserArea(); // CR_USER_BYTES; nullptr: not read yet (TG-165)
void twistedCraftyReadAgain();          // the user file was changed
bool twistedCraftyUserSettled();        // and has been read
uint32_t twistedCraftyGeneration();     // counts the times that it was read
void twistedCraftyPlace(uint32_t at, const uint8_t* bytes, uint32_t n); // in memory only (TG-177). nullptr: empty again
#else
inline TableState twistedCraftyTableState(int, int) { return TableState::kOff; }
inline int twistedCraftyRandomTable() { return 0; }
inline void twistedCraftyBuildTables() {}
inline void twistedCraftyService() {}
inline void twistedCraftyRequestScan() {}
#endif
