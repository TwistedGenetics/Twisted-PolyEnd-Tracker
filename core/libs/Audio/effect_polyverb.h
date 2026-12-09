// Copyright 2020 Wojciech Jakóbczyk (jakobczyk.woj@gmail.com)

#include "AudioStream.h"

#include "reverb.h"

class AudioEffectPolyverb : public AudioStream
{
  public:
    AudioEffectPolyverb();
    ~AudioEffectPolyverb();
    virtual void update(void);

    // Reset/clear buffers
    void reset();

    // Does reverb still produce sound
    bool isActive();

    // Set threshold of activity check (sample value)
    void setActiveThreshold(float threshold);

    // Wet/dry ratio, 1.0 full wet
    void setAmount(float amount) { reverb.SetAmount(amount); }

    // Decay time, 1.0 infinite
    void setTime(float time) { reverb.SetTime(time); }

    // High frequency damping, 0-1
    void setDamp(float damp) { reverb.SetLP(damp); }

    // Delay lines diffusion ratio, 0-1
    void SetDiffusion(float diffusion) { reverb.SetDiffusion(diffusion); }

    // Predelay length, 0-1
    void SetPredelayLength(float length) { reverb.SetPredelayLength(length); }

    void blockUpdate() { isBlockedUpdate = true; }

    void unblockUpdate() { isBlockedUpdate = false; }

  private:
    // Twisted (perf, idle): silence in, rings that hold only zeros (every position rewritten with 0 since
    // the last sound: kIdleZeroed blocks of 128 samples cover the 16384-sample rings) and loop filters whose
    // state comes back to the same bits after a block (their tiny remainders repeat) give a block that changes
    // nothing but the pointers and the LFO: such blocks are not processed (kIdleSettled), bit for bit as
    // before. idleBlocks counts the blocks that wrote only zeros; it sits in the padding after
    // isBlockedUpdate, so the object (in DTC) keeps its size.
    static constexpr uint8_t kIdleZeroed = 128;
    static constexpr uint8_t kIdleSettled = 255;
    void processSilence(int16_t* left, int16_t* right);
    // a setting changes the filters' sequence: back to checking it (the rings stay zero)
    void idleRecheck()
    {
        __asm__ volatile("" ::: "memory"); // the setting is stored first
        if (idleBlocks > kIdleZeroed)
            idleBlocks = kIdleZeroed;
    }

    audio_block_t* inputQueueArray[2];
    Reverb reverb;
    uint16_t* buffer;
    uint16_t* buffer2;
    bool isBlockedUpdate;
    volatile uint8_t idleBlocks = 0;
};
