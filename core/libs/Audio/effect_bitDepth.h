#ifndef LIBS_AUDIO_EFFECT_BITDEPTH_H_
#define LIBS_AUDIO_EFFECT_BITDEPTH_H_
#include "AudioStream.h"

class AudioBitDepth : public AudioStream
{
  public:
    AudioBitDepth(void)
      : AudioStream(1, &inputQueueArray)
    {
    }
    virtual void update(void);
    void setBitDepth(uint8_t val);
    // Twisted (CE-003), the right side: is it in the left side's state? See AudioPlayMemory::setMonoPath()
    bool followLeft()
    {
        const AudioBitDepth* left = this - 1;
        follow = bitDepth == left->bitDepth && bitCrusherMask == left->bitCrusherMask;
        return follow;
    }

  private:
    uint8_t bitDepth = 16;
    uint32_t bitCrusherMask = 0;
    audio_block_t* inputQueueArray;
};

#endif /* LIBS_AUDIO_EFFECT_BITDEPTH_H_ */
