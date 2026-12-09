#ifndef TWISTED_HEAP_H
#define TWISTED_HEAP_H
// Twisted (TWP-067): heap safety.
//
// Build B faulted inside the C library's mallinfo(), which follows the allocator's free
// list with no checks, and reported a free-memory figure of 1.7 GB. So:
//  - the allocator has a real lock (PlatformTrackerIMX.cpp: __malloc_lock/__malloc_unlock);
//  - the free list is followed here with every link checked, so a damaged list is
//    reported instead of followed into a fault;
//  - any allocator call made from an interrupt is counted, with the interrupt's number.
#include <stdint.h>

struct TwHeapStats
{
    volatile uint32_t handlerCalls;     // allocator calls made from an interrupt handler
    volatile uint32_t firstHandlerIpsr; // exception number of the first one
    volatile uint32_t lockMaxCycles;    // longest time the allocator held interrupts off
    volatile uint32_t damaged;          // 1: the free list failed its check
    volatile uint32_t badAddr;          // the link or chunk that failed
    volatile uint32_t freeChunks;       // chunks on the free list at the last good check
};
extern TwHeapStats twHeapStats;

// false: the free list is damaged (twHeapStats says where); freeBytes is then untouched
bool twHeapCheck(uint32_t* freeBytes);

// The walk itself, on 32-bit addresses through a reader, so that it can be tested on a
// host. The allocator (newlib-nano) keeps free chunks as { size, next } in address order,
// never touching or overlapping. Returns true and the totals if every chunk lies inside
// [lo, hi), is word aligned, has a believable size and is followed by a higher address.
template <typename Read32>
inline bool twHeapWalk(uint32_t head, uint32_t lo, uint32_t hi, Read32 read32, uint32_t* freeBytes,
                       uint32_t* chunks, uint32_t* bad)
{
    uint32_t total = 0, n = 0;
    uint32_t floor = lo; // the lowest address the next chunk may start at
    for (uint32_t p = head; p != 0;)
    {
        if ((p & 3u) != 0u || p < floor || p > hi - 8u)
        {
            *bad = p;
            return false;
        }
        const uint32_t size = read32(p);
        const uint32_t next = read32(p + 4u);
        if (size < 8u || (size & 3u) != 0u || size > hi - p)
        {
            *bad = p;
            return false;
        }
        total += size;
        n++;
        floor = p + size;
        if (n > (hi - lo) / 8u) // cannot happen with rising addresses; a last guard
        {
            *bad = p;
            return false;
        }
        p = next;
    }
    *freeBytes = total;
    *chunks = n;
    return true;
}
#endif
