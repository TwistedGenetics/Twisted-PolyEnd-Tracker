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
// room: 64 KB on a border of kFenceUnit, with memory on both sides that is not used at the moment. Main loop, nothing plays
FenceCheck checkFence(uint8_t* room);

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
