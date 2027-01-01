#pragma once
// Plugin test firmware only: proves on this very Tracker, with its data cache on, that the fence stops what it should, before any
// plugin is loaded; and keeps the times that only a Tracker can tell. /PluginTest.txt
#include <cstddef>
#include <cstdint>

namespace twpsyn
{
struct FenceCheck
{
    int tried = 0, stopped = 0, unchanged = 0; // writes outside
    bool inside = false;                       // its own room can be written
    bool overrun = false, registers = false;   // a stack that runs over is cut off; a changed register is noticed
    uint32_t cost = 0, costBrief = 0;          // cycles for a call that does nothing, more than without the fence
    bool good() const { return tried > 0 && stopped == tried && unchanged == tried && inside && overrun && registers; }
};
// Every write, and a stack that runs over, aims at memory that is kept for this check alone: a band of 32 KB below the room and
// one of 16 KB above it, both inside `free`, and a few words of fast memory that nothing else uses. So if the fence does not hold,
// nothing that lives is touched: no variable, no sample, no stack of ours. The first step that fails ends the check.
// free: kCheckBytes that nobody uses at the moment, on a border of kFenceUnit. Main loop, nothing plays
constexpr uint32_t kBandBelow = 32 * 1024, kCheckRoom = 64 * 1024, kBandAbove = 16 * 1024, kCheckBytes = kBandBelow + kCheckRoom + kBandAbove;
FenceCheck checkFence(uint8_t* free, uint32_t bytes);

struct CallTimes // of one part, in the audio interrupt, short questions left out
{
    uint32_t calls, longest, cut;
    uint64_t all;
    uint32_t over[4]; // longer than 0.25, 0.5, 1, 2 ms
    void add(uint32_t cycles)
    {
        calls++;
        all += cycles;
        longest = cycles > longest ? cycles : longest;
        for (int i = 0; i < 4; i++)
            over[i] += cycles > (180000u << i);
    }
};
int reportText(char* to, size_t size); // PsynEngine.cpp
bool reportDue(bool playing);          // true once, when playing has ended and there is something new
} // namespace twpsyn
