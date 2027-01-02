#pragma once
// Twisted (v1.27.0, TG-120): multisample instruments. One sample instrument, the head, hands its notes to others of the project by
// key and velocity; each plays with its own settings, as if its own note had been written. Nothing is mixed, copied or loaded: the
// samples are instruments like all others. Kept in <project>/patterns/twistedZones; other firmware plays the head for all notes.
#include <cstddef>
#include <cstdint>

namespace key_zones
{
constexpr int kZones = 16, kHeads = 48;
constexpr int kLowest = 0, kHighest = 127, kHome = 60; // kHome: the note that plays a sample as it was recorded
struct Zone
{
    uint8_t low, high;       // notes
    uint8_t soft, loud;      // 0 to 100, as in the volume column
    uint8_t root;            // the note that plays this sample as it was recorded
    uint8_t instrument;
    bool valid() const { return low <= high && high <= kHighest && soft <= loud && loud <= 100 && root <= kHighest && instrument < kHeads; }
    bool takes(int note, int level) const { return note >= low && note <= high && level >= soft && level <= loud; }
};
static_assert(sizeof(Zone) == 6);
struct Map
{
    uint8_t count;
    uint8_t spare;
    Zone zone[kZones];
    bool valid() const;
};

// ---- while it plays
#ifdef PLATFORM_IMX
extern uint32_t inUse[2]; // a bit for each head
void hand(uint8_t& instrument, int8_t& note, int level);
inline bool isHead(int instrument) { return instrument < kHeads && (inUse[instrument >> 5] >> (instrument & 31) & 1) != 0; }
inline void resolve(uint8_t& instrument, int8_t& note, int level)
{
    if (isHead(instrument))
        hand(instrument, note, level);
}
#else // the original Tracker's flash is full
inline bool isHead(int) { return false; }
inline void resolve(uint8_t&, int8_t&, int) {}
#endif

// ---- main loop
const Map& get(int head);
void set(int head, const Map& map); // count 0: an ordinary instrument again
void deleted(int instrument);       // it is no head any more, and nobody's zone
void clearAll();

// Builds the zones from roots and order: each sample reaches half way to its neighbours; samples of one root are velocity layers,
// the first the softest. Returns the count; more than kZones are left out
struct Source
{
    uint8_t instrument, root;
};
Map build(const Source* sources, int count);
// The note in a file name: "Piano C#4", "Bass_Eb2_soft", "Strings-A-1", "060 Choir". C4 is note 60. -1: none
int noteInName(const char* name);
// Order of loudness in a file name: pp, soft, v1 ... 0: says nothing
int levelInName(const char* name);
} // namespace key_zones
