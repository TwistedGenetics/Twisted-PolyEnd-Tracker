// Copyright 2020 Wojciech Jakóbczyk (jakobczyk.woj@gmail.com)

#include "effect_polyverb.h"
#include "cr_mtb_buffer.h"

extern uint16_t externalRamReverbBuff[];
#ifdef PLATFORM_IMX
static uint16_t internalRamReverbBuff[16384] __attribute__((section(".noinit")));
#else
static __NOINIT(EXTERNAL_RAM) uint16_t internalRamReverbBuff[16384];
#endif

AudioEffectPolyverb::AudioEffectPolyverb()
  : AudioStream(2, inputQueueArray)
{
    buffer = internalRamReverbBuff;
    buffer2 = externalRamReverbBuff;
    reverb.Init(buffer, buffer2);

    reverb.SetInputGain(0.1f);
    reverb.SetDiffusion(0.625f);
    setTime(0.7f);
    setDamp(0.2f);
    setAmount(0.8f);
    blockUpdate();
}

AudioEffectPolyverb::~AudioEffectPolyverb()
{
}

AUDIO_CORE_RAM void AudioEffectPolyverb::update(void)
{
    if (isBlockedUpdate)
        return;

    audio_block_t* block_left;
    audio_block_t* block_right;

    block_left = receiveWritable(0);
    if (block_left == NULL)
        return;
    block_right = receiveWritable(1);
    if (block_right == NULL)
    {
        release(block_left);
        return;
    }

    // Twisted (perf, idle): see idleBlocks (effect_polyverb.h)
    bool silent = true;
    for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i += 2)
    {
        uint32_t l, r;
        __builtin_memcpy(&l, &block_left->data[i], 4);
        __builtin_memcpy(&r, &block_right->data[i], 4);
        if ((l | r) != 0u)
        {
            silent = false;
            break;
        }
    }
    if (!silent)
    {
        idleBlocks = 0;
        reverb.Process(block_left->data, block_right->data, AUDIO_BLOCK_SAMPLES);
    }
    else if (idleBlocks == kIdleSettled)
    {
        reverb.Idle(AUDIO_BLOCK_SAMPLES); // the blocks stay as they came in: silence
    }
    else
    {
        processSilence(block_left->data, block_right->data);
    }

    transmit(block_left, 0);
    transmit(block_right, 1);

    release(block_left);
    release(block_right);
}

// Twisted (perf, idle): silent input while the reverb dies away: the same processing (it runs
// for a few hundred blocks after each sound; OD-005: from ITC, out of the I-cache), keeping count of the blocks that wrote only zeros
AUDIO_CORE_RAM void AudioEffectPolyverb::processSilence(int16_t* left, int16_t* right)
{
    uint32_t before[3], after[3];
    reverb.GetLpBits(before);
    const uint32_t written = reverb.ProcessTracked(left, right, AUDIO_BLOCK_SAMPLES);
    const uint8_t idle = idleBlocks;
    if (written != 0u)
    {
        idleBlocks = 0;
    }
    else if (idle < kIdleZeroed)
    {
        idleBlocks = idle + 1;
    }
    else
    {
        // this block began with every ring position at zero: if the filters ended where they began, every
        // later silent block repeats it exactly; and if it put out silence, so does every later one
        reverb.GetLpBits(after);
        uint32_t out = 0u;
        for (int i = 0; i < AUDIO_BLOCK_SAMPLES; i += 2)
        {
            uint32_t l, r;
            __builtin_memcpy(&l, &left[i], 4);
            __builtin_memcpy(&r, &right[i], 4);
            out |= l | r;
        }
        if (idle == kIdleZeroed && out == 0u && __builtin_memcmp(before, after, sizeof before) == 0)
            idleBlocks = kIdleSettled;
    }
}

AUDIO_CORE_FLASH void AudioEffectPolyverb::reset(void)
{
    isBlockedUpdate = true;
    idleBlocks = 0;
    reverb.Reset();
    isBlockedUpdate = false;
}

AUDIO_CORE_FLASH bool AudioEffectPolyverb::isActive(void)
{
    return reverb.IsActive();
}

AUDIO_CORE_FLASH void AudioEffectPolyverb::setActiveThreshold(float threshold)
{
    reverb.SetActiveThreshold(threshold);
}
