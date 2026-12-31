#pragma once
// Twisted: CRAFTY's wavetable files (see CraftyTables.cpp). Main loop only.
#include <cstddef>
#include <cstdint>

class FileSystem;

namespace twisted_tables
{
constexpr int kMaxTables = 4000;

void requestScan();               // walk /Crafty/Wavetables again (at most every 20 s)
void service(FileSystem* fs);     // file manager idle time: one short step
const char* path(int id);         // "Basses/Growl.wav", relative to /Crafty/Wavetables (nullptr: no such number)
bool isPresent(int id);           // on the card at the last complete walk
int idOf(const char* path);       // the number of a path (any case), 0: none. Only when known()
int reserve(const char* path);    // its number, a new one if it has none (also for a file that is missing). 0: not now, or no room
void rescanNow();                 // the next walk doesn't wait
int total();                      // the numbers in use are 1..total()
bool known();                     // walked at least once since start-up
bool scanning();                  // a walk is wanted or under way
const char* trouble();            // why files may be missing from the list ("Index error" ...), nullptr: nothing
int random();                     // any table on the card (0: none)
void fullPath(int id, char* out, size_t outLen);

// The browser (TG-111). Order: by folder, then by name. 0: Off (the bank).
struct Place
{
    int number = 0; // 1.. in its folder
    int count = 0;  // files in the folder
};
Place place(int id);                                  // 0/0: not on the card
int stepFile(int id, int delta);                      // within the folder, stopping at both ends
int stepFolder(int id, int delta);                    // the first file of another folder; before the first: 0
int stepFavourite(int id, int delta);                 // the next favourite; id itself when there is no more
Place placeInFavourites(int id);                      // number 0: not one of them; count: all that are on the card
void folderText(int id, char* out, size_t outLen);    // both ends of a long name are kept
void fileText(int id, char* out, size_t outLen);      // the name without its folder and without .wav
void shorten(const char* s, size_t n, char* out, size_t outLen);
} // namespace twisted_tables
