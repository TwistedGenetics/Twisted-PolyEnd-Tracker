#pragma once
// Twisted (TG-165): what a synth part's saved patch needs from the card. Project Check, Collect All & Save and Restore know
// nothing about any engine: they ask here. A new engine, or a kind of plugin, gets one entry in kEngines (ProjectEngines.cpp).
// Main loop only. Nothing here writes to a project.
#include "Platform.h"

#include <cstdint>

namespace project_engines
{
enum class Kind : uint8_t
{
    kTable,  // CRAFTY: a wavetable file, by its number in this card's list
    kBank,   // CRAFTY: a user bank, by its place in the user area
    kPreset, // CRAFTY: a user preset, by its place in the user area
    kVoice,  // DX7: a voice of a bank file, by the bank's place among the files of /DX7
    kKinds
};
const char* kindName(Kind k); // as in the manifest: "wavetable" ...
bool kindOf(const char* name, Kind& k);

constexpr int kMaxParams = 256;
constexpr int kMaxRefs = 48; // of all three parts and the frozen ones together
constexpr int kPathBytes = 168;

struct Ref
{
    uint8_t part = 0;
    Kind kind = Kind::kTable;
    bool here = false;     // on this card
    bool fromPreset = false; // the value comes from the preset below, the parameter itself is not set
    uint16_t param = 0;
    int32_t value = 0;     // the number or place, from 0
    uint32_t bytes = 0, mark = 0; // of its content
    uint32_t whole = 0;    // kTable: of every byte of the file (`mark` looks at 8 KB of it). 0: not known
    char name[48] = "";    // for the player
    char path[kPathBytes] = ""; // kTable: below /Crafty/Wavetables. kVoice: empty
};

// The lists that numbers refer to have been read since the start
bool ready();
const char* engineName(int type); // nullptr: this firmware has no such synth
// value[i], set[i]: the parameters of the patch file. Returns how many refs were added (at most max)
int find(FileSystem* fs, int type, const float* value, const bool* set, int count, Ref* out, int max);

// ---- content: what a bank, preset or voice is, apart from its place. A wavetable file is a file: 0 bytes here
constexpr uint32_t kMostContent = 4096;
uint32_t contentBytes(Kind kind);
bool content(Kind kind, int place, uint8_t* out);        // as this card has it now
int findContent(Kind kind, const uint8_t* bytes, int first = 0); // its place on this card, looked for at `first` first. -1: not here
float paramValue(const Ref& r, int place);               // the value that the parameter needs for this place

// ---- content that the card doesn't have and the project brings along (TG-177): in memory, for as long as the project is open.
// Nothing of the card moves, gets another number or is written
int keep(Kind kind, int part, const uint8_t* bytes); // its place. -1: no room
void forgetKept();
int emptyPlace(Kind kind, int part); // where nothing is, for what is missing: it never plays another sound. -1: none
bool isKept(Kind kind, int place);
uint32_t generation(); // changes when the lists were read again: places may have moved
void rescan(); // the card's banks and user file were changed
bool settled(); // and have been read
bool placesSettled(); // the banks, presets and voices are at their places. The walk through the wavetables may go on
bool playsKept(int type, float firstParam); // a preset or voice that the project brought along
} // namespace project_engines
