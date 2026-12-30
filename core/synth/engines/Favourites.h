#pragma once
// Twisted (TG-156): the favourites of every browser, in one file on the card: /Crafty/Favourites.txt. Main loop only.
//
// A line is "+ kind name" (made a favourite) or "- kind name" (no longer); the last line about a name counts. Lines are only
// ever added, so an interrupted write can lose no more than itself. Kinds: "table" (a wavetable's path) and "preset" (a CRAFTY
// preset's id, 8 hex digits). A new engine's browser needs only a kind of its own.
#include <cstdint>

class FileSystem;

namespace twisted_favourites
{
constexpr int kMax = 1024;

void load(FileSystem* fs);                     // reads the file, once (again after a failure)
bool has(const char* kind, const char* name);  // any case
enum class Set
{
    kOk,
    kFull,
    kNotSaved, // the card could not be written: nothing changed
};
Set set(FileSystem* fs, const char* kind, const char* name, bool on);
int count();
uint32_t version(); // changes with every change
} // namespace twisted_favourites
