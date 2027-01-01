#pragma once
// Twisted (TG-126, 127, 133): what the mixer has beyond the project file: ducking, and eight snapshots of the levels and mutes,
// with the macros of the synths (TG-110). And eight scenes of the Performance screen (TG-099).
// They are kept in <project>/patterns/twistedMixer, which other firmware ignores: the project file stays as it is.
// The file has two places that are written in turn, each with a number and a check sum: a power cut costs the last change at most.
#include "Ducking.h"

#include <cstddef>
#include <cstdint>

#ifndef TW_MIXER_SCENES
#ifdef PLATFORM_IMX
#define TW_MIXER_SCENES 1
#else
#define TW_MIXER_SCENES 0
#endif
#endif

namespace mixer_scenes
{
constexpr int kScenes = 8;
enum Mute : uint8_t { kReverb = 1, kDelay = 2, kDry = 4, kLineIn = 8 };
struct Scene
{
    uint8_t used, tracksMuted, othersMuted; // a bit each
    uint8_t track[8], reverb, delay, dry, lineIn;
    uint8_t rest;
    int16_t synth[3]; // 0.01 dB
    bool valid() const;
};
struct Performance // which value each effect has, and the tracks they are on for
{
    uint8_t used, row[12], free;
    uint16_t tracks;
    bool valid() const;
};
constexpr uint8_t kMacroMax = 128; // of a macro with a middle
enum class Brings : uint8_t { mixer, all, macros, count };
enum class When : uint8_t { now, bar, pattern, count };
constexpr uint8_t kFades[] = { 0, 1, 2, 4, 8, 16, 32, 64 }; // steps
struct Place
{
    char id[4]; // TWMX
    uint8_t version, when, fade, brings;
    uint32_t number; // the higher one counts
    ducking::Settings duck;
    Scene scene[kScenes];
    uint8_t macro[kScenes][3][6];
    Performance performance[kScenes];
    uint8_t eqInExports; // TG-121
    uint8_t free[512 - 13 - sizeof(ducking::Settings) - kScenes * (sizeof(Scene) + 18 + sizeof(Performance)) - 4];
    uint32_t check;
    bool valid() const;
};
static_assert(sizeof(Place) == 512 && sizeof(Scene) == 22 && sizeof(Performance) == 16 && sizeof(ducking::Settings) == 8);

void load();          // the workspace's file, when a project was opened
bool flush();         // what changed goes to the workspace's file; false: the card refused
bool copy(const char* from, const char* to); // project open and save

ducking::Settings duck();
void setDuck(const ducking::Settings& s);
When when();
int fade(); // into kFades
Brings brings();
void setBrings(Brings what);
void setRecall(When when, int fade);

bool used(int scene);
void store(int scene);
void clear(int scene);
bool recall(int scene);  // false: empty
int waiting();           // the scene that is about to come, -1: none
int last();              // the one that came last, -1: none
void update();           // main loop

bool eqInExports(); // off until the player switches it on: exports stay as they were
void setEqInExports(bool on);
const Performance* performanceScene(int i); // nullptr: empty
void storePerformanceScene(int i, const uint8_t (&row)[12], uint16_t tracks);
} // namespace mixer_scenes
