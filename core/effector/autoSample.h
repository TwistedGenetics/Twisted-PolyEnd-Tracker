#ifndef EFFECTOR_AUTOSAMPLE_H_
#define EFFECTOR_AUTOSAMPLE_H_

// Twisted (TG-120): recording a synthesiser note by note. What is played when, how much memory it takes, where a take begins and ends,
// and a loop that can't be heard. No Tracker code in here: tools/song/test_auto_sample.cpp runs the same source on a computer.

#include <cstdint>

namespace auto_sample
{
constexpr int kRate = 44100, kMostTakes = 16; // as many as an instrument has zones
struct Plan
{
    uint8_t low = 36, high = 84; // MIDI notes, 60 is the Tracker's C5
    uint8_t every = 6;           // semitones
    uint8_t layers = 1;          // 1 to 4
    uint8_t channel = 1;
    uint8_t loop = 1;
    uint8_t stereo = 1;
    uint8_t hold = 20;  // tenths of a second
    uint8_t tail = 20;  // the longest the sound may go on after the key is up
    int notes() const { return (high - low) / every + 1; }
    int takes() const { return notes() * layers; }
    int note(int take) const { return low + take / layers * every; }
    int velocity(int take) const { return 127 * (take % layers + 1) / layers; }
    // At the most; what is trimmed and looped takes less
    uint32_t bytesEach() const { return (uint32_t)(hold + (loop ? 0 : tail)) * (kRate / 10) * (stereo ? 4u : 2u); }
    uint32_t bytes() const { return bytesEach() * (uint32_t)takes(); }
    int seconds() const { return takes() * (hold + (loop ? 5 : tail) + 8) / 10; } // at the most
};

struct Audio // right == left: mono
{
    int16_t *left, *right;
    uint32_t length;
};
int peak(const Audio& a, uint32_t from, uint32_t to);

struct Cut
{
    uint32_t from = 0, to = 0;
    int loudest = 0;  // of 32767
    bool heard = false;
};
// quiet: the first samples, before the note was sent: they say how much the cable hums
Cut trim(const Audio& a, uint32_t quiet);
// Where the sound has gone: nothing louder than the hum for a fifth of a second up to the end
bool isOver(const Audio& a, int hum);
int humOf(const Audio& a, uint32_t quiet);
void fadeOut(const Audio& a, uint32_t samples); // the end of it

struct Loop
{
    uint16_t from = 0, to = 0; // as an instrument has them, of the whole length
    float differs = 1.0f;      // 0: the same, 1: nothing in common
    bool found = false;
};
uint32_t place(uint16_t point, uint32_t length); // the sample that a loop point of an instrument means
// The best place to go back to, between the two; then the end is blended into the beginning, so that it can't click. Changes the audio
// before and, a little, behind the loop's end: 128 samples have to follow it
Loop makeLoop(const Audio& a, uint32_t steadyFrom, uint32_t steadyTo);
} // namespace auto_sample

#endif
