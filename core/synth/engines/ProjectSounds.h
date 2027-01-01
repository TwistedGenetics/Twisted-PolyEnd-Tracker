#pragma once
// Twisted (TG-177): a project keeps the DX7 voices, CRAFTY user banks and presets that its synth parts play, and which wavetable
// files, by their content. Its patches only hold places and numbers, which a new bank on the card, or another card, can change.
//
// The file lies beside the patterns; other firmware ignores it. When a project was opened and the card's lists have been read,
// put() compares: what has moved gets its new place, what the card doesn't have plays from here. record() writes what the parts
// play now. Main loop only. Neither writes to a patch file.
//
// What is missing, or has other content by now, is never replaced in silence: the part plays a stand-in of the factory's (or a
// wavetable's own bank), the record keeps the original (standIn), and the sound comes back when the card has it again.
//
// The record is there twice (kTwin). Each is written under another name, read again, and only then takes its place, so at every
// moment one whole record has a name that best() looks for. A damaged one is never overwritten: kDamaged, not kNone.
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
    bool standIn = false;     // `raw` is a stand-in: the sound of `ref` was not on the card
    bool hadBefore = false, beforeSet = false;
    float before = 0;         // `raw` until put() changed it: the patch file may not have been written since
};

// The three synth parts as they are, or as patch files have them
struct Parts
{
    virtual ~Parts() = default;
    // false: no such part. Returns up to kMaxParams parameters
    virtual bool read(int part, int& type, float* value, bool* set, int& count) = 0;
    virtual void write(int part, int param, float value) = 0;
};

enum class Health : uint8_t
{
    kNone,   // no record: a project that older firmware has saved
    kGood,
    kDamaged // there is one, but no whole one
};
inline constexpr char kTwin[] = ".bak", kMaking[] = ".new";
Health best(FileSystem* fs, const char* file, char* from, int size); // reads only. from: the whole one, if there is one
Health mend(FileSystem* fs, const char* file); // the same, and then `file` itself is whole again
bool clear(FileSystem* fs, const char* file); // no record
// opening: into the workspace, where nothing of another project may stay. Otherwise `to` keeps what it has unless a whole one comes
bool copy(FileSystem* fs, const char* from, const char* to, bool opening);

int load(FileSystem* fs, const char* file, Entry* out, int max); // this one file. -1: none, or damaged
bool content(FileSystem* fs, const char* file, const Entry& e, uint8_t* to);
struct Source
{
    virtual ~Source() = default;
    uint8_t* buffer = nullptr; // kMostContent
    virtual bool content(int entry, uint8_t* to) = 0;
};
bool save(FileSystem* fs, const char* file, const Entry* entries, int count, Source& source);

// The wavetable file that `r` means, by content, wherever it is on the card. whole: every byte counts. io: 4 KB
enum class Table : uint8_t
{
    kFound,
    kChanged, // another file has its path
    kMissing,
    kNotRead
};
Table findTable(FileSystem* fs, const project_engines::Ref& r, bool whole, uint8_t* io, int& id);
uint32_t wholeMark(FileSystem* fs, const char* path, uint8_t* io); // 0: can't be read

struct Result
{
    int moved = 0, kept = 0, lost = 0;
    bool damaged = false;
};
// opening: the project has just been opened. whole: every byte of its wavetables is compared, not only their marks
Result put(FileSystem* fs, const char* file, Parts& parts, void* work, bool opening = true, bool whole = true);
bool isPending(); // put() has changed a part and record() has not written it down yet
void forget();    // another project
bool record(FileSystem* fs, const char* file, Parts& parts, void* work);
} // namespace project_sounds
