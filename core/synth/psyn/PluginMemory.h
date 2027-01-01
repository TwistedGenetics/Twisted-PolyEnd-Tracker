#pragma once
// Twisted (CE-009, D8): where a synth plugin's memory comes from. Samples fill the sample memory from its start; a plugin
// takes a piece from its end, only while it is loaded, and only from what no sample uses. Without a plugin limit() is the
// whole sample memory. Nothing here moves, shortens or removes a sample: if the piece is not free, take() refuses.
#include <cstdint>

namespace twpsyn
{
class PluginMemory
{
  public:
    static constexpr int kPieces = 3; // one for each synth part
    static constexpr uint32_t kUnit = 16 * 1024; // the borders that the memory protection can draw (PluginFence.h)

    explicit constexpr PluginMemory(uint32_t sampleMemoryBytes) : whole(sampleMemoryBytes) {}

    // How much the samples may use now, in bytes from the start
    uint32_t limit() const
    {
        uint32_t low = whole;
        for (const Piece& p : pieces)
            if (p.bytes != 0 && p.from < low)
                low = p.from;
        return low;
    }
    uint32_t taken() const { return whole - limit(); }

    // samplesUse: bytes from the start that samples lie in. Returns the piece's number, -1: refused, nothing changed.
    // address: where the sample memory begins; a piece begins and ends on a border of kUnit in memory
    int take(uint32_t bytes, uint32_t samplesUse, uint32_t address = 0)
    {
        if (bytes == 0 || bytes > whole)
            return -1;
        bytes = (bytes + kUnit - 1u) & ~(kUnit - 1u);
        int empty = -1;
        for (int i = 0; i < kPieces && empty < 0; i++)
            if (pieces[i].bytes == 0)
                empty = i;
        if (empty < 0)
            return -1;
        // a gap that a removed plugin left above the lowest one costs the samples nothing
        const uint32_t over = (whole + address) % kUnit, low = limit();
        if (low == whole) // the first one: less the odd end
        {
            if (bytes + over > whole || whole - over - bytes < samplesUse)
                return -1;
            pieces[empty] = { whole - over - bytes, bytes };
            return empty;
        }
        for (uint32_t top = whole - over; top > low;)
        {
            uint32_t next = low; // the end of the piece below top
            const Piece* below = nullptr;
            for (const Piece& p : pieces)
                if (p.bytes != 0 && p.from + p.bytes <= top && p.from + p.bytes >= next)
                {
                    next = p.from + p.bytes;
                    below = &p;
                }
            if (top - next >= bytes)
            {
                pieces[empty] = { top - bytes, bytes };
                return empty;
            }
            if (below == nullptr)
                break;
            top = below->from;
        }
        if (bytes > low || low - bytes < samplesUse)
            return -1;
        pieces[empty] = { low - bytes, bytes };
        return empty;
    }
    void giveBack(int piece)
    {
        if (piece >= 0 && piece < kPieces)
            pieces[piece] = {};
    }
    uint32_t from(int piece) const { return pieces[piece].from; }
    uint32_t bytes(int piece) const { return pieces[piece].bytes; }

  private:
    struct Piece
    {
        uint32_t from = 0, bytes = 0;
    };
    uint32_t whole;
    Piece pieces[kPieces]{};
};
} // namespace twpsyn
