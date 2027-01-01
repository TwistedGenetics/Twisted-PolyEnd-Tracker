#pragma once
// Twisted (TG-126, 127): tracks and synth parts go down when a note starts on the track that triggers, a kick for instance, and
// come back. One gain for each audio block in the tracks' mixer, which slides from the last one to the next over the block: no
// clicks and next to no work for the processor. Without it every gain is exactly 1, as always.
#include <cstdint>

namespace ducking
{
constexpr int kTargets = 11; // 8 tracks, 3 synth parts
struct Settings
{
    uint8_t source = 0;      // 0: off, 1 to 8: a track
    uint8_t instrument = 0;  // 0: any, else the instrument's number + 1: only its notes
    uint8_t amount = 70;     // percent
    uint8_t hold = 1;        // 10 ms
    uint8_t release = 12;    // 10 ms, until it is back
    uint8_t rest = 0;
    uint16_t targets = 0x700; // a bit each: the synth parts
    bool valid() const { return source <= 8 && instrument <= 67 && amount <= 100 && hold <= 50 && release >= 1 && release <= 200 && targets < 1 << kTargets; }
};

class Envelope
{
  public:
    void trigger() { left = holdBlocks; down = true; }
    void set(const Settings& s, float blocksPerSecond)
    {
        depth = 1.0f - s.amount / 100.0f;
        holdBlocks = (uint16_t)(s.hold * blocksPerSecond / 100.0f + 1.0f); // at least one block: it slides down during that
        step = (1.0f - depth) / (s.release * blocksPerSecond / 100.0f);
    }
    void end() { down = false; }
    float next() // the gain of this block
    {
        if (!down)
            return 1.0f;
        if (left > 0)
        {
            left--;
            at = 0.0f;
            return depth;
        }
        at += step;
        const float span = 1.0f - depth;
        if (at >= span || span <= 0.0f)
        {
            down = false;
            return 1.0f;
        }
        const float x = at / span; // slow away from the bottom, as a compressor lets go: the bass comes back as a swell
        return depth + span * x * x * (3.0f - 2.0f * x);
    }

  private:
    float depth = 1.0f, step = 1.0f, at = 0.0f;
    uint16_t holdBlocks = 1, left = 0;
    bool down = false;
};

#ifdef PLATFORM_IMX
Settings get();
void set(const Settings& s);      // main loop
void noteOn(int track, int instrument);
extern bool running;              // a note has come, and some gain may not be 1 yet
void block();                     // once before each audio block while it runs
#else // the original Tracker's flash is full
inline void noteOn(int, int) {}
constexpr bool running = false;
inline void block() {}
#endif
} // namespace ducking
