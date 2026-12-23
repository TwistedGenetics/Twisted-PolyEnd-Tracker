#pragma once
// Twisted (Phase 2, TWP-F02): CRAFTY preset banks on the SD card.
//
//   /Crafty/Banks/Library/*.crbank   the preset library (tools/crafty_library)
//   /Crafty/Banks/User/*.crbank      your banks: Save As writes to "My Presets.crbank"; a bank copied here is imported
//   /Crafty/Banks/Export/*.crbank    Export writes a preset (or a bank) here, to copy off the card
//
// A bank file (little-endian): a 64-byte header, then `count` 144-byte entries.
//   header: "TWCB", version 1, header bytes 64, entry bytes 144, count, bank id, flags, 2 reserved, name (32),
//           CRC-32 of all the entries, 8 reserved
//   entry:  cr_patch_t (128 B, Crafty Synth's own), preset id, base (the factory preset the part's knobs are
//           relative to when it is loaded), category, flags, 8 reserved
// Version 2 (TWP-074) is version 1 with 512-byte entries: the 144 bytes above, then two TableRef (184 B each), the
// wavetable files the preset plays. A bank is written as version 2 only when a preset in it has one; every other bank
// stays version 1, byte for byte. Firmware that knows only version 1 refuses a version 2 bank whole ("Not a CRAFTY
// bank") and never writes over it, so it cannot play its presets without their wavetables.
// A bank is used only when all of it checks: header, size, CRC, and every entry a valid patch on a factory base.
// Writing never touches the bank in place: the new bank goes to <name>.tmp, is read back and checked, the old one
// becomes <name>.bak, the new one takes its name, and the .bak goes. recover() puts any interrupted write right
// (a .tmp is dropped; a bank missing beside its .bak gets the .bak back; a .bak beside a good bank goes).
// Main loop only: never from the audio interrupt.

#include "Platform.h"

extern "C" {
#include "crafty/cr_patch.h"
}

#include <cstdint>

namespace crafty_banks
{

constexpr const char* kRoot = "/Crafty/Banks";
constexpr const char* kLibraryDir = "/Crafty/Banks/Library";
constexpr const char* kUserDir = "/Crafty/Banks/User";
constexpr const char* kExportDir = "/Crafty/Banks/Export";
constexpr const char* kMyPresets = "/Crafty/Banks/User/My Presets.crbank";

constexpr uint16_t kVersion = 1;       // no wavetable files
constexpr uint16_t kVersionTables = 2; // presets with wavetable files
constexpr uint16_t kHeaderBytes = 64;
constexpr uint16_t kEntryBytes = 144;       // version 1
constexpr uint16_t kEntryBytesTables = 512; // version 2
constexpr uint16_t kMaxEntries = 1024; // a bank's presets at most (the browser lists them all)
constexpr uint32_t kLibraryIdBase = 0x54470000u;

struct Header
{
    char magic[4];
    uint16_t version, headerBytes, entryBytes, count;
    uint32_t bankId;
    uint16_t flags, reserved;
    char name[32];
    uint32_t crc;
    uint8_t pad[8];
};
static_assert(sizeof(Header) == kHeaderBytes, "a bank's header");

struct Entry
{
    cr_patch_t patch;
    uint32_t id;
    uint8_t base, category;
    uint16_t flags;
    uint8_t pad[8];
};
static_assert(sizeof(Entry) == kEntryBytes, "a bank's entry");

// a wavetable file a preset plays: where it was, and what it was (CraftyTableRefs.h finds it again). All 0: none
constexpr int kTablePath = 168;
struct TableRef
{
    char path[kTablePath]; // relative to /Crafty/Wavetables, 0-terminated, 0 to the end
    uint32_t bytes;        // the file's size
    uint32_t crc;          // CRC-32 of the parts of it that are sampled (fileMark)
    uint8_t pad[8];
    bool used() const { return path[0] != 0; }
};
struct TableRefs
{
    TableRef t[2]; // Table 1 File, Table 2 File
    bool any() const { return t[0].used() || t[1].used(); }
};
static_assert(sizeof(Entry) + sizeof(TableRefs) == kEntryBytesTables, "a version 2 entry");

enum class Status
{
    kOk,
    kMissing,
    kBadSize,
    kBadHeader,
    kBadCrc,
    kBadEntry,
    kIoError,
    kFull,
};
const char* statusText(Status s);

uint32_t crc32(const void* data, uint32_t len, uint32_t crc = 0);

// what a file is: its size and the CRC-32 of the whole of it up to 8 KB, else of 16 blocks of 512 B spread evenly from
// its first to its last (a wavetable is megabytes: reading all of it would hold up sample streaming). False: unreadable
bool fileMark(FileSystem* fs, const char* path, uint32_t& bytes, uint32_t& crc);

// a complete check of a bank file; on kOk, *header is its header
Status check(FileSystem* fs, const char* path, Header* header);
// one entry of a bank that checked (the entry is checked again); refs: its wavetable files (none in version 1)
Status readEntry(FileSystem* fs, const char* path, int index, Entry& out, TableRefs* refs = nullptr);
// the first entry for which match(entry, ctx) is true, read in one pass; -1 if none (or the bank cannot be read)
int findEntry(FileSystem* fs, const char* path, bool (*match)(const Entry&, const TableRefs&, const void* ctx),
              const void* ctx);
// the names of entries [first, first + max), as C strings of up to 12 characters; returns how many
int readNames(FileSystem* fs, const char* path, int first, int max, char (*names)[13]);

// a new entry at the end of a bank (the bank is made if it does not exist), safely; entry.id is given a fresh id
// (seed: anything that differs between runs, such as the timer's microseconds). With refs, a version 1 bank becomes
// version 2: its presets are kept as they are
Status append(FileSystem* fs, const char* path, const char* bankName, Entry& entry, uint32_t seed,
              const TableRefs* refs = nullptr);
// a new bank file with one entry (Export of a preset), or a checked copy of a whole bank (Export of a bank)
Status writeOne(FileSystem* fs, const char* path, const char* bankName, const Entry& entry,
                const TableRefs* refs = nullptr);
Status copyBank(FileSystem* fs, const char* from, const char* to);
// puts an interrupted write to <path> right
void recover(FileSystem* fs, const char* path);
// the folders, made if missing
void makeFolders(FileSystem* fs);

// the bank files of a folder, sorted by name, as full paths; returns how many (at most max)
int listBanks(FileSystem* fs, const char* folder, char* pathBuffer, int pathBufferSize, char** paths, int max);

} // namespace crafty_banks
