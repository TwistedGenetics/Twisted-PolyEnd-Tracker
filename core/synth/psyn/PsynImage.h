#pragma once
// Twisted (CE-009, prototype): reads a .psyn synth plugin into memory that the caller supplies, and hands out the rest of
// that memory to it. No other firmware code is used here, so the same source runs in the tests (tools/psyn).
// Format and relocations: Polyend's Tracker CE 1.1.1, synth/source/synths/PsynLoader.cpp (MIT).
#include "psyn_plugin.h"

#include <cstddef>
#include <cstdint>

namespace twpsyn
{
enum class Result : uint8_t
{
    kOk,
    kReadError,  // the card
    kNotAPlugin, // no .psyn file, or made for another version
    kDamaged,    // sizes or addresses that don't fit together
    kNoMemory,   // nothing was loaded and nothing was changed
    kRefused,    // the plugin itself did not start
};
const char* message(Result r);

// Memory for one plugin: its image first, then what its voices ask for. Blocks of 32 bytes; a freed block joins its
// neighbours. Never takes anything beyond the room it was given.
class Arena
{
  public:
    void init(void* base, uint32_t bytes); // (nullptr, 0): empty
    void* alloc(uint32_t bytes);           // zeroed, 32-byte aligned; nullptr when there is no room
    void free(void* p);
    uint32_t size() const { return total; }
    uint32_t used() const { return taken; }
    uint32_t peak() const { return most; }
    // The end of the furthest block so far, from the start: the same calls need a room of this size, holes included
    uint32_t reach() const { return furthest; }
    uint32_t largestFree() const;
    uint32_t refused() const { return failures; }

    struct alignas(32) Block
    {
        uint32_t bytes; // without this header
        uint32_t used;
        Block* next;
        Block* prev;
        uint32_t magic;
    };

  private:
    Block* head = nullptr;
    uint32_t total = 0, taken = 0, most = 0, furthest = 0, failures = 0;
};

static constexpr uint32_t kBlockHeader = sizeof(Arena::Block);
static_assert(kBlockHeader == 32);
static constexpr uint32_t blockBytes(uint32_t bytes) { return ((bytes + 31u) & ~31u) + kBlockHeader; }

static constexpr uint32_t kMaxImage = 1024 * 1024;

// The file is read front to back; read() returns the bytes it got.
struct Source
{
    int32_t (*read)(void* context, void* to, uint32_t bytes);
    void* context;
    uint32_t fileBytes;
};

Result readHeader(const Source& source, PsynHeader& header); // checks everything that can be known without the image
uint32_t imageBytes(const PsynHeader& header);               // code, tables, variables

// Runs the plugin's own code: PsynEngine.cpp puts its guard around it. false: it did not come back
struct Inside
{
    bool (*call)(void* context, void (*f)(void*), void* argument);
    void* context;
};

struct Plugin
{
    PsynHeader header{};
    uint8_t* image = nullptr;
    const PsynPluginApi* api = nullptr;
};

// After readHeader(). On any failure the arena is as it was and plugin.api stays nullptr.
// fence: called with true before the plugin's own code runs for the first time, and with false after it
Result load(const Source& source, const PsynHeader& header, Arena& arena, const PsynHostApi& host, Plugin& plugin, const Inside* inside = nullptr);
void unload(Plugin& plugin, Arena& arena); // after the last voice is gone
} // namespace twpsyn
