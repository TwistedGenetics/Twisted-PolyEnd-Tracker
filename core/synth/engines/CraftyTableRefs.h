#pragma once
// Twisted (TWP-074): the wavetable files of a library preset. A part holds them as numbers, which belong to one card
// (/Crafty/TableIndex.txt); a bank holds each as its path, size and content mark (CraftyBanks.h, TableRef), which
// find it again on any card. Main loop only.
#include "CraftyBanks.h"

namespace crafty_library
{
enum class TableFit : uint8_t
{
    kNone,      // no wavetable file: the bank plays
    kSame,      // the file, where it was, unchanged
    kMoved,     // not there (or changed there), but the same file is in one other folder: that one plays
    kChanged,   // another file is in its place, and the right one is nowhere: the one in its place plays
    kAmbiguous, // not there, and in several other folders: the first plays
    kMissing,   // not on the card: the bank plays
    kNotRead,   // the card's wavetables are not listed yet (just after the start): the bank plays
    kTooLong,   // Save As only: its path does not fit, so it cannot be kept
};
constexpr bool tableExact(TableFit f)
{
    return f <= TableFit::kMoved;
}

// a part's file number -> what a bank keeps. kSame: kept; kNone: no file; anything else: `out` is empty
TableFit tableRefOf(FileSystem* fs, int id, crafty_banks::TableRef& out);
// what a bank kept -> the file number on this card (0: the bank plays)
TableFit tableIdOf(FileSystem* fs, const crafty_banks::TableRef& ref, int& id);
// the reference names the part's file (its path; nothing is read)
bool tableNames(const crafty_banks::TableRef& ref, int id);
} // namespace crafty_library
