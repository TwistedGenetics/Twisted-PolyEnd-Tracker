#ifndef SOURCE_PATTERNTOOLS_H_
#define SOURCE_PATTERNTOOLS_H_

// Twisted (TG-071, 072, 075 to 077, 080): changes to the selected part of a pattern. Each one is made from an untouched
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
} // namespace PatternTools

#endif // SOURCE_PATTERNTOOLS_H_
