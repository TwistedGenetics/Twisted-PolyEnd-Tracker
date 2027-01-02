#ifndef SOURCE_PATTERNTOOLS_H_
#define SOURCE_PATTERNTOOLS_H_

// Twisted (TG-022, 023, 071 to 077, 080, 085): changes to the selected part of a pattern. Each one is made from an untouched
// copy, so that a setting can be turned back and forth without losing anything. Nothing here runs in the audio interrupt.
// tools/song/test_pattern_tools.cpp runs the same source on a computer.

#include "mtSequencer.h"

#include <stdint.h>

// The original Tracker's flash is full
#ifndef TW_PATTERN_TOOLS
#ifdef PLATFORM_IMX
#define TW_PATTERN_TOOLS 1
#else
#define TW_PATTERN_TOOLS 0
#endif
#endif

namespace PatternTools
{
using Pattern = Sequencer::strPattern;
using Step = Pattern::strTrack::strStep;

struct Area
{
    uint8_t firstTrack, lastTrack, firstStep, lastStep;
};

enum Part : uint8_t
{
    kNotes = 1, // note and instrument
    kVolume = 2,
    kEffects = 4,
    kTiming = 8,
    kRhythm = 16, // mutate: which steps have a note
    kAll = 15,
};

constexpr int kTicks = 48; // in a step

// Later in its step by so many 1/48, whether set as the step's micro-move or as the effect
int ticksOf(const Step& step);
void setTicks(Step& step, int ticks);

// In all of these `to` is a copy of `from` when they begin. Only the area changes; a track with its own length is
// worked on up to its end.
void rotate(Pattern& to, const Pattern& from, const Area& area, int steps, uint8_t parts);
void shift(Pattern& to, const Pattern& from, const Area& area, int ticks);
// amount 0 to 100 %, take: another roll of the dice. volumeOf: how loud an instrument plays without a volume, 0 to 100
void humanise(Pattern& to, const Pattern& from, const Area& area, int amount, uint32_t take, uint8_t parts, int (*volumeOf)(uint8_t instrument));
void mutate(Pattern& to, const Pattern& from, const Area& area, int amount, uint32_t take, uint8_t locked, int (*volumeOf)(uint8_t instrument));

// Hits per step at the start and at the end of the roll, as places in this list
constexpr int kRates = 10;
extern const char* const kRateNames[kRates];
enum class Fade : uint8_t { none, in, out };
// Returns the tracks written: a track needs a note in the area to repeat
int roll(Pattern& to, const Pattern& from, const Area& area, int startRate, int endRate, Fade fade, int (*volumeOf)(uint8_t instrument));

// ---- groove (TG-073, 074): for each 1/16 of a bar, how late a note is and how loud. Places without a note say nothing.
struct Groove
{
    static constexpr int kPlaces = 16;
    static constexpr uint8_t kNothing = 255;
    uint8_t late[kPlaces];   // 0 to 47: 1/48 of a step
    uint8_t accent[kPlaces]; // 1 to 200 %: 100 leaves the volume alone
};
constexpr int kGrooves = 10;
extern const char* const kGrooveNames[kGrooves];
void readyGroove(Groove& groove, int which);
// From the notes of the area, all its tracks together. Returns the notes used; under 2 there is no groove
int takeGroove(Groove& groove, const Pattern& from, const Area& area, int (*volumeOf)(uint8_t instrument));
// 100 %: every note exactly where the groove has it. parts: kTiming, kVolume
void applyGroove(Pattern& to, const Pattern& from, const Area& area, const Groove& groove, int amount, uint8_t parts, int (*volumeOf)(uint8_t instrument));

// ---- breaks (TG-022): blocks of 1, 2, 4 or 8 steps change places, on all tracks of the area alike
enum class Hold : uint8_t { none, one, backbeat }; // what stays: nothing, the first beat of a bar, beats 1, 2 and 4
// repeats: how often a new block says again what was just played, 0 to 100 %
void rearrange(Pattern& to, const Pattern& from, const Area& area, int block, int amount, int repeats, uint32_t take, Hold hold);
// Quiet notes on empty steps beside the hits of the same track (TG-023). level: % of the note they come from
void ghosts(Pattern& to, const Pattern& from, const Area& area, int amount, int level, int late, uint32_t take, int (*volumeOf)(uint8_t instrument));
// Other slices for the notes of sliced instruments (TG-081, 082); other notes stay. even: any slice; played: the slices of the
// area, the more often the likelier; near: up to four places away, the nearer the likelier
enum class Choice : uint8_t { even, played, near };
struct Slices
{
    int count = 0;     // 0: not sliced
    bool notes = true; // Beat Slice: the note is the slice. Else (Slice) the step effect is
    int selected = 0;  // Slice: what plays without the effect
};
void slices(Pattern& to, const Pattern& from, const Area& area, int amount, uint32_t take, Choice choice, Hold hold, Slices (*slicesOf)(uint8_t instrument));
// Single notes become rolls of one step (TG-079): up to `most` hits, a place in kRatchets. where: 0 any note, 1 between the
// beats, 2 the last beat of a bar
constexpr int kRatchets = 6;
// Some notes only play in some passes of the pattern, with the sequencer's own Chance effect. Notes that have one keep it
constexpr int kConditions = 10; // the last one: any of the first
extern const char* const kConditionNames[kConditions];
void conditions(Pattern& to, const Pattern& from, const Area& area, int amount, uint32_t take, int which, int where);
// A snapshot: the area as it was in `other`, with the tracks' own lengths if it is all the steps. The pattern keeps its length
void bringBack(Pattern& to, const Pattern& from, const Pattern& other, const Area& area);
// A clip: what `held` names in `clip`, from the area's first track and step on. fill: again and again up to the area's end.
// A track only goes to one of its kind (samples, or MIDI and synths). Returns the tracks written
int paste(Pattern& to, const Pattern& from, const Pattern& clip, const Area& held, const Area& area, bool fill);
extern const char* const kRatchetNames[kRatchets];
void ratchets(Pattern& to, const Pattern& from, const Area& area, int amount, uint32_t take, int most, int where);
// From one pattern to another (TG-085): at 100 % the area is the other's. block: steps that change together, on every track
// by itself or on all alike
void morph(Pattern& to, const Pattern& from, const Pattern& other, const Area& area, int amount, int block, bool together, uint32_t take);

// Freeze (TG-119, 135): what an area plays becomes one sample on one track
struct FreezePlan
{
    int8_t track = -1;    // where the sample goes: a selected sample track, or an empty one. -1: none
    uint8_t synths = 0;   // the synth parts that play in it, a bit each
    bool samples = false; // sample instruments play as well
    bool notes() const { return synths != 0 || samples; }
};
FreezePlan freezePlan(const Pattern& p, const Area& area, int sampleTracks); // how many of them the project shows
// Notes for the MIDI ports stay, and so do tempo, swing, pattern break and controllers
void freeze(Pattern& to, const Pattern& from, const Area& area, int track, uint8_t instrument);
// Back where they were. What was changed there since is gone: changedSince() says how many steps
void unfreeze(Pattern& to, const Pattern& from, const Pattern& before, const Area& area, int track);
void clearStep(Pattern& p, int track, int step);
int changedSince(const Pattern& now, const Pattern& before, const Area& area, int track, uint8_t instrument);
// The notes that were frozen, on other tracks that are empty there, and the frozen note at noteStep of noteTrack goes. false: no room
bool unfreezeBeside(Pattern& to, const Pattern& from, const Pattern& before, const Area& area, int noteTrack, int noteStep, int sampleTracks, int allTracks);
// The sample is as loud as what it takes the place of: the lowest volume of an instrument that reaches `room` (1: as loud; 2: 6 dB
// more, so that the sample can be written 6 dB lower) behind a track and mix with the gain `behind`. gain: for the sample
int freezeVolume(float behind, float room, float& gain);
} // namespace PatternTools

#endif // SOURCE_PATTERNTOOLS_H_
