#pragma once
// Twisted (OD-010): the internal clock's arithmetic, shared by the sequencer (Sequencer::tick), the MIDI clock
// (sendMidiClock) and the host test (tools/perf/test_seq_clock.cpp).
#include <cstdint>
#include <cstring>

// The MIDI clock's offset into the audio block in microseconds: the expression Sequencer::tick evaluated for every
// micro-step until OD-010. Now evaluated only when a clock is sent, from the same two doubles.
inline uint32_t twClockOffsetUs(double blockDurationUs, double accumulatorUs)
{
    double offsetUs = blockDurationUs - accumulatorUs;
    return offsetUs > 0.0 ? static_cast<uint32_t>(offsetUs + 0.5) : 0U;
}

// A float's bit pattern: the cache keys compare inputs bit for bit, so a cached result is the one the
// expression would give again (-0.0 and NaN included).
inline uint32_t twFloatBits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, sizeof u);
    return u;
}

// The micro-step period and the block length in microseconds, kept until one of their inputs changes.
struct TwSeqClockCache
{
    double periodUs = 0.0;
    double blockUs = 0.0;
    uint32_t tempoBits = 0;
    uint32_t swingBits = 0;
    uint32_t blockBits = 0;
    bool swingOn = false;
    bool periodValid = false;
    bool blockValid = false;

    bool periodChanged(uint32_t tempo, bool swing, uint32_t swingCorrection) const
    {
        return !periodValid || tempo != tempoBits || swing != swingOn || swingCorrection != swingBits;
    }
    void setPeriod(double us, uint32_t tempo, bool swing, uint32_t swingCorrection)
    {
        periodUs = us;
        tempoBits = tempo;
        swingOn = swing;
        swingBits = swingCorrection;
        periodValid = true;
    }
    // the block length: the same expression as before OD-010
    double blockDurationUs(float intervalSeconds)
    {
        const uint32_t bits = twFloatBits(intervalSeconds);
        if (!blockValid || bits != blockBits)
        {
            blockUs = static_cast<double>(intervalSeconds) * 1000000.0;
            blockBits = bits;
            blockValid = true;
        }
        return blockUs;
    }
};
