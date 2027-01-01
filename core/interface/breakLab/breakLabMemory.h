#ifndef INTERFACE_BREAKLABMEMORY_H_
#define INTERFACE_BREAKLABMEMORY_H_

// Twisted (TG-012, 016, 017, 019): what Break Lab knows about a sample beyond the instrument's markers: exact positions,
// gain, reverse, lock, what is done to each hit and the settings of the screen. It is kept in a file of its own beside the patterns, one place per
// instrument, so instrument and project files stay as they are and other firmware ignores it.
// Each place says which sample it is for and has a check sum: one that was half written is as good as none.

#include "breakCore.h"

#include <stdint.h>
#include <string.h>

#ifndef TW_BREAK_MEMORY
#ifdef PLATFORM_IMX
#define TW_BREAK_MEMORY 1
#else
#define TW_BREAK_MEMORY 0 // the original Tracker's flash is full
#endif
#endif

// kSlots 48: as every version since TLB2 has written it, so they all read it. More slices go into a file of their own, which
// older firmware doesn't look at; an instrument is in one of the two (TG-013)
template <int kSlots>
struct BreakLabRecord
{
    static constexpr uint32_t kId = kSlots == 48 ? 0x32424C54 : 0x33424C54; // "TLB2", "TLB3"
    uint32_t id;
    uint32_t hash, length; // of the sample
    uint32_t markers;      // the instrument's own markers at that time
    uint8_t cut, sensitivity, fade, beats, quantise, slice, count, keepTime;
    uint32_t position[kSlots];
    int8_t gain[kSlots];
    uint8_t flags[kSlots];
    breaklab::Shape shape[kSlots]; // TG-155
    uint32_t cycle;
    uint32_t check;

    static uint32_t sum(const void* data, size_t size)
    {
        uint32_t h = 2166136261u;
        for (size_t i = 0; i < size; i++)
            h = (h ^ static_cast<const uint8_t*>(data)[i]) * 16777619u;
        return h;
    }
    void seal() { check = sum(this, offsetof(BreakLabRecord, check)); }
    bool valid() const
    {
        if (id != kId || check != sum(this, offsetof(BreakLabRecord, check)) || count > kSlots)
            return false;
        for (int i = 0; i < count; i++)
            if (position[i] >= length || (i > 0 && position[i] <= position[i - 1]) || gain[i] < -24 || gain[i] > 12 ||
                !shape[i].valid())
                return false;
        return keepTime <= 1 && cycle >= 20 && cycle <= 2000 && sensitivity <= 100 && fade <= 20 && beats <= 128;
    }
};

struct BreakLabMemory : BreakLabRecord<breaklab::kMaxSlices>
{
    bool read(int instrument); // false: nothing kept for this instrument
    bool write(int instrument) const;
    // Project open and save. A project without the file leaves none behind.
    static bool copyFile(const char* from, const char* to);
};

#endif // INTERFACE_BREAKLABMEMORY_H_
