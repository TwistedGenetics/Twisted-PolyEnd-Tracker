#pragma once
// Twisted (TG-111, TG-156): how far a list moves for one turn of the jog wheel. The wheel's value is accelerated (3 clicks
// within a tenth of a second arrive as 14, 4 as 26, and SHIFT multiplies that again): right for a level, wrong for a list.
// Here: one click, one item; with SHIFT, ten.

namespace twisted_browse
{
constexpr int kShiftItems = 10;
constexpr int kRestMs = 150; // a list that has rested this long loads what is highlighted

// value: as the wheel handler gets it (its sign is the direction). clicks: the wheel's own count (0: not known)
constexpr int step(int value, int clicks, bool shift)
{
    if (value == 0)
        return 0;
    const int n = clicks < 0 ? -clicks : clicks == 0 ? 1 : clicks;
    return (value < 0 ? -n : n) * (shift ? kShiftItems : 1);
}

// Loading that waits until the list rests. Every move starts the wait again.
struct Rest
{
    bool waiting = false;
    unsigned since = 0;
    void moved(unsigned nowMs)
    {
        waiting = true;
        since = nowMs;
    }
    bool due(unsigned nowMs) // true once
    {
        if (!waiting || nowMs - since < static_cast<unsigned>(kRestMs))
            return false;
        waiting = false;
        return true;
    }
    bool now() // something needs it now: true if it was still waiting
    {
        const bool was = waiting;
        waiting = false;
        return was;
    }
};
} // namespace twisted_browse
