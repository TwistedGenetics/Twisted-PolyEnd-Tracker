#pragma once
// Twisted (TG-177): a project keeps the DX7 voices, CRAFTY user banks and presets that its synth parts play, and which wavetable
// files, by their content. Its patches only hold places and numbers, which a new bank on the card, or another card, can change.
//
// The file lies beside the patterns; other firmware ignores it. When a project was opened and the card's lists have been read,
// put() compares: what has moved gets its new place, what the card doesn't have plays from here. record() writes what the parts
// play now. Main loop only. Neither writes to a patch file.
#include "ProjectEngines.h"

namespace project_sounds
{
inline constexpr char kFileName[] = "patterns/twistedSounds"; // below a project's folder
constexpr int kMost = 15;                                      // 3 parts with at most 5 each
constexpr uint32_t kWorkBytes = 32 * 1024 - 256;               // 4 byte aligned

struct Entry
{
    project_engines::Ref ref; // here: its content or, of a wavetable file, its path and mark are known
    int32_t type = -1;        // the synth
    float raw = 0;            // of the parameter in the patch
    bool isSet = false;       // the parameter itself
    uint32_t at = 0;          // the content's place in the file. 0: none
};

// The three synth parts as they are, or as patch files have them
struct Parts
{
    virtual ~Parts() = default;
    // false: no such part. Returns up to kMaxParams parameters
    virtual bool read(int part, int& type, float* value, bool* set, int& count) = 0;
    virtual void write(int part, int param, float value) = 0;
};

int load(FileSystem* fs, const char* file, Entry* out, int max); // -1: none, or damaged
bool content(FileSystem* fs, const char* file, const Entry& e, uint8_t* to);
struct Source
{
    virtual ~Source() = default;
    uint8_t* buffer = nullptr; // kMostContent
    virtual bool content(int entry, uint8_t* to) = 0;
};
bool save(FileSystem* fs, const char* file, const Entry* entries, int count, Source& source);

struct Result
{
    int moved = 0, kept = 0, lost = 0;
};
Result put(FileSystem* fs, const char* file, Parts& parts, void* work);
bool record(FileSystem* fs, const char* file, Parts& parts, void* work);
} // namespace project_sounds
