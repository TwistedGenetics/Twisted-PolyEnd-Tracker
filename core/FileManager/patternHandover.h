#ifndef FILEMANAGER_PATTERNHANDOVER_H_
#define FILEMANAGER_PATTERNHANDOVER_H_

// Twisted (D2): how the next pattern of a song gets from the card to the sequencer. The sequencer (audio interrupt) asks
// for it a little before it is needed; the main loop loads it; at the end of the pattern the sequencer looks whether the
// right one is there. If not, the current pattern plays again and the change waits for its next end: the song never plays
// or saves notes under another pattern's number, and the beat goes on.
//
// No Tracker code in here: tools/song/test_handover.cpp runs the same source on a computer.
// Follows Polyend's CE 1.1 (c476ce18, 1e9a9e55), which stops the song instead.

#include <stdint.h>

class PatternHandover
{
  public:
    enum class AtEnd
    {
        swap,      // the next pattern is in the buffer: play it
        keep,      // the next pattern is the one that is playing
        repeat,    // not ready: once more
        endExport, // not ready, and a file is being written: a repeat would end up in it
    };

    // Ask this many steps before the end. 200 ms, and one step at least.
    static constexpr int kLeadMs = 200;
    static inline int leadSteps(float bpm) { return 1 + (int)(bpm * (kLeadMs / 15000.0f)); }

    //------------------------------------------------------------ audio interrupt
    inline void request(uint8_t pattern)
    {
        if (wanted == pattern || (wanted == 0 && (ready == pattern || loading == pattern)))
            return; // it is there, or on its way
        ready = 0;
        wanted = pattern;
    }
    inline AtEnd atEnd(uint8_t next, uint8_t playing, bool playingIsWhole, bool exporting) const
    {
        if (next == playing && playingIsWhole)
            return AtEnd::keep;
        if (next != 0 && ready == next)
            return AtEnd::swap;
        return exporting ? AtEnd::endExport : AtEnd::repeat;
    }
    // The buffers were swapped: the buffer now holds what was playing.
    inline void swapped(uint8_t wasPlaying)
    {
        ready = 0;
        retired = wasPlaying;
    }

    //------------------------------------------------------------ main loop (take() with interrupts off)
    bool pending() const { return wanted != 0; }
    bool busy() const { return wanted != 0 || loading != 0; }
    uint8_t take()
    {
        loading = wanted;
        wanted = 0;
        ready = 0;
        retired = 0;
        return loading;
    }
    void loaded(uint8_t pattern)
    {
        if (pattern != loading)
            return;
        loading = 0;
        failures = 0;
        ready = pattern;
    }
    // Returns true when it is time to tell the user: at the second failure in a row, then no more.
    bool failed()
    {
        loading = 0;
        if (failures < 255)
            failures++;
        return failures == 2;
    }
    void cancel() { wanted = 0; }
    // Playback stopped: what was fetched may be edited before it is needed again.
    void stopped()
    {
        wanted = 0;
        ready = 0;
    }
    // The buffer is about to be used for something else. Whatever waits in it has to be loaded again.
    void bufferTaken()
    {
        if (ready != 0 && wanted == 0)
            wanted = ready;
        ready = 0;
        retired = 0;
    }
    // A pattern's file was written: a copy that was loaded before is out of date.
    void fileWritten(uint8_t pattern)
    {
        if (ready == pattern && wanted == 0)
        {
            ready = 0;
            wanted = pattern;
        }
    }
    // The pattern that stopped playing and is still in the buffer, 0 if the buffer was used since.
    uint8_t retiredPattern() const { return retired; }
    void retiredSaved() { retired = 0; }

  private:
    volatile uint8_t wanted = 0;  // asked for, not started
    volatile uint8_t loading = 0; // being read from the card
    volatile uint8_t ready = 0;   // whole, in the sequencer's buffer
    volatile uint8_t retired = 0;
    uint8_t failures = 0;
};

#endif /* FILEMANAGER_PATTERNHANDOVER_H_ */
