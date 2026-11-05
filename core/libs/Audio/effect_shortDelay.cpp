#include "effect_shortDelay.h"
#include "Audio.h"
#include "mtSequencer.h"
#include "utility/dspinst.h"

static int16_t zeroblock[AUDIO_BLOCK_SAMPLES] = {};

// Twisted (perf, idle): how many blocks in a row had silence in and wrote only zeros to all three lines.
// kZeroBlocksAll such blocks rewrite every position of the lines (262144 samples), so from then on the
// lines hold only zeros; with the filters at 0 and silence in, a block changes nothing but the position
// and the silence count, and is not worked out (bit for bit the same). Kept in OC with its owner, not in
// the object, which sits in DTC and keeps its size.
#ifdef PLATFORM_IMX
#include <cr_section_macros.h>
#define TW_DELAY_IDLE_RAM __BSS(SRAM_OC)
#else
#define TW_DELAY_IDLE_RAM
#endif
namespace
{
constexpr uint32_t kZeroBlocksAll = MAX_DELAYLINE_LENGTH / AUDIO_BLOCK_SAMPLES;
struct TwDelayIdle
{
    const void* owner;
    uint32_t zeroBlocks;
};
} // namespace
TW_DELAY_IDLE_RAM static TwDelayIdle twDelayIdle;

static inline bool twBlockZero(const int16_t* p, int n)
{
    int i = 0;
    for (; i + 1 < n; i += 2)
    {
        uint32_t w;
        __builtin_memcpy(&w, &p[i], 4);
        if (w != 0u)
            return false;
    }
    return i >= n || p[i] == 0;
}

const float tempoSyncRatesShortDelay[19] = {
    8,        6,    4,      3,        2,     1.5,      1,      0.75,     0.5,     0.375,
    0.333333, 0.25, 0.1875, 0.166667, 0.125, 0.083333, 0.0625, 0.041667, 0.03125,
};
extern int16_t externalRamDelayBuff[];

AUDIO_CORE_FLASH void AudioEffectShortDelay::begin(float feedback,
                                             uint32_t timeMs,
                                             bool pingPongEnabled,
                                             bool syncEnabled,
                                             uint8_t syncRateIdx,
                                             float frequency)
{
    setPingpongEnable(pingPongEnabled);
    setSyncEnable(syncEnabled);
    setTime(timeMs);
    setFeedback(feedback);
    setRate(syncRateIdx);
    setFilterFrequency(frequency);

    setBuffer(externalRamDelayBuff);
    unblockUpdate();
}

AUDIO_CORE_FLASH void AudioEffectShortDelay::setBuffer(int16_t* buffer)
{
    twDelayIdle.zeroBlocks = 0; // Twisted: new lines, contents unknown
    twDelayIdle.owner = this;
    pingpongDelaylineRight = &buffer[0];
    pingpongDelaylineLeft = &buffer[MAX_DELAYLINE_LENGTH];
    monoDelayline = &buffer[2 * MAX_DELAYLINE_LENGTH];

    clear();
}

AUDIO_CORE_FLASH void AudioEffectShortDelay::setFeedback(float feedback)
{
    if (feedback > kMaxFeedback)
        feedback = kMaxFeedback;
    else if (feedback < 0.0f)
        feedback = 0.0f;

    //	__disable_irq();
    AudioNoInterrupts();
    this->feedback = UINT8_MAX * feedback;
    AudioInterrupts();
    //	__enable_irq();
}
AUDIO_CORE_FLASH void AudioEffectShortDelay::setTime(float time)
{
    if (time > MAX_SHORT_DELAY_TIME)
        time = MAX_SHORT_DELAY_TIME;
    //	__disable_irq();
    AudioNoInterrupts();
    timeInSamples = (uint32_t)(time * 44.1f);
    //	__enable_irq();
    AudioInterrupts();
}

AUDIO_CORE_FLASH int AudioEffectShortDelay::getTime()
{
    return int(timeInSamples / 44.1f);
}

AUDIO_CORE_FLASH void AudioEffectShortDelay::setRate(uint8_t syncRateIdx)
{
    if (!isSync)
        return;

    // The index is six bits of a project value, and nothing checks it when a project is loaded.
    constexpr uint8_t kLastSyncRateIdx =
      sizeof(tempoSyncRatesShortDelay) / sizeof(tempoSyncRatesShortDelay[0]) - 1;
    if (syncRateIdx > kLastSyncRateIdx)
        syncRateIdx = kLastSyncRateIdx;

    float tempo = sequencer.getCurrentTempo();

    float freq = (tempo / 15.0f); // *4,bo  beat = 4 step i /60, bo min = 60s
    float timeMs = (1000 / freq) * tempoSyncRatesShortDelay[syncRateIdx];

    setTime(timeMs);
}
AUDIO_CORE_RAM void AudioEffectShortDelay::setPingpongEnable(bool pingPongEnabled) // Twisted (OD-011): small, called from ITC
{
    isPingpong = pingPongEnabled;
}
AUDIO_CORE_RAM void AudioEffectShortDelay::setSyncEnable(bool syncEnabled) // Twisted (OD-011): small, called from ITC
{
    isSync = syncEnabled;
}

AUDIO_CORE_FLASH void AudioEffectShortDelay::setFilterFrequency(float frequency)
{
    float Qc = 2 * M_PI * frequency / 44100.0f;
    float y = (cosf(Qc) / (1 + sinf(Qc)));

    filterCoeffs.a0 = kMaxFilterCoeff * ((1.0f - y) / 2.0f);
    filterCoeffs.a1 = filterCoeffs.a0;
    filterCoeffs.b1 = kMaxFilterCoeff * (-y);

    lastFilterInLeft = 0;
    lastFilterInRight = 0;
    lastFilterInMono = 0;
    lastFilterOutLeft = 0;
    lastFilterOutRight = 0;
    lastFilterOutMono = 0;
}

AUDIO_CORE_FLASH void AudioEffectShortDelay::clear()
{
    blockUpdate();
    //    AudioNoInterrupts();
    headIdx = 0;
    lastFilterInLeft = 0;
    lastFilterInRight = 0;
    lastFilterInMono = 0;
    lastFilterOutLeft = 0;
    lastFilterOutRight = 0;
    lastFilterOutMono = 0;
    silentSamplesCount = MAX_DELAYLINE_LENGTH;

    memset(pingpongDelaylineRight, 0, MAX_DELAYLINE_LENGTH * sizeof(int16_t));
    memset(pingpongDelaylineLeft, 0, MAX_DELAYLINE_LENGTH * sizeof(int16_t));
    memset(monoDelayline, 0, MAX_DELAYLINE_LENGTH * sizeof(int16_t));
    twDelayIdle.owner = this; // Twisted: every line position is 0 now
    twDelayIdle.zeroBlocks = kZeroBlocksAll;
    //    AudioInterrupts();
    unblockUpdate();
}

// Twisted (perf, idle): silence in; the lines hold only zeros and the filters are at 0: every sample would
// read 0, put out 0, write 0 over 0 and count one more silent sample. Only the position and that count move.
AUDIO_CORE_FLASH bool AudioEffectShortDelay::twIdleSkip(int16_t outputLeft[], int16_t outputRight[], int sampleCount)
{
    if (twDelayIdle.zeroBlocks < kZeroBlocksAll ||
        (lastFilterInRight | lastFilterInLeft | lastFilterInMono | lastFilterOutRight | lastFilterOutLeft |
         lastFilterOutMono) != 0)
        return false;
    memset(outputLeft, 0, sampleCount * sizeof(int16_t));
    memset(outputRight, 0, sampleCount * sizeof(int16_t));
    headIdx += (uint32_t)sampleCount;
    const uint32_t silent = silentSamplesCount + (uint32_t)sampleCount;
    silentSamplesCount = silent < MAX_DELAYLINE_LENGTH ? silent : MAX_DELAYLINE_LENGTH;
    return true;
}

// Twisted (perf, idle): after a worked-out block with silence in: did it write only zeros (the 3 x n
// positions it wrote)?
AUDIO_CORE_RAM void AudioEffectShortDelay::twIdleAfter(uint32_t headStart, int sampleCount)
{
    const uint32_t first = headStart & delaylineLengthMask;
    const int run = (int)((MAX_DELAYLINE_LENGTH - first) < (uint32_t)sampleCount ? (MAX_DELAYLINE_LENGTH - first) : (uint32_t)sampleCount);
    const bool zero = twBlockZero(&pingpongDelaylineLeft[first], run) && twBlockZero(&pingpongDelaylineRight[first], run) &&
                      twBlockZero(&monoDelayline[first], run) && twBlockZero(&pingpongDelaylineLeft[0], sampleCount - run) &&
                      twBlockZero(&pingpongDelaylineRight[0], sampleCount - run) && twBlockZero(&monoDelayline[0], sampleCount - run);
    if (!zero)
        twDelayIdle.zeroBlocks = 0;
    else if (twDelayIdle.zeroBlocks < kZeroBlocksAll)
        twDelayIdle.zeroBlocks++;
}

AUDIO_CORE_FLASH void AudioEffectShortDelay::blockUpdate()
{
    noRefresh = true;
}
AUDIO_CORE_FLASH void AudioEffectShortDelay::unblockUpdate()
{
    noRefresh = false;
}

AUDIO_CORE_RAM void AudioEffectShortDelay::update(void)
{
    audio_block_t* input;
    audio_block_t* outputLeft;
    audio_block_t* outputRight;

    input = receiveReadOnly(0);
    outputLeft = allocate();
    outputRight = allocate();

    bool processed = false;

    if (outputLeft != nullptr && outputRight != nullptr)
    {
        processed = process(input != nullptr ? input->data : zeroblock,
                            outputLeft->data,
                            outputRight->data,
                            AUDIO_BLOCK_SAMPLES);
    }

    if (outputRight != nullptr)
    {
        if (processed)
        {
            transmit(outputRight, 0);
        }
        release(outputRight);
    }
    if (outputLeft != nullptr)
    {
        if (processed)
        {
            transmit(outputLeft, 1);
        }
        release(outputLeft);
    }
    if (input != nullptr)
    {
        release(input);
    }
}

AUDIO_CORE_RAM bool AudioEffectShortDelay::process(int16_t input[],
                                               int16_t outputLeft[],
                                               int16_t outputRight[],
                                               int sampleCount)
{
    if (noRefresh == true)
    {
        return false;
    }

    int32_t newDelayedSampleLeft = 0;
    int32_t newDelayedSampleRight = 0;
    int32_t newDelayedSampleMono = 0;

    // Twisted (perf, idle): see twDelayIdle. The bookkeeping lives in flash (once a block, silent blocks only)
    const bool silentIn = twDelayIdle.owner == this && sampleCount == AUDIO_BLOCK_SAMPLES && twBlockZero(input, sampleCount);
    if (silentIn && twIdleSkip(outputLeft, outputRight, sampleCount))
        return true;
    const uint32_t headStart = headIdx;

    for (int sample = 0; sample < sampleCount; sample++)
    {
        uint32_t delayedSampleIdx = (headIdx - timeInSamples) & delaylineLengthMask;
        int16_t delayedSampleRight = pingpongDelaylineRight[delayedSampleIdx];
        int16_t delayedSampleLeft = pingpongDelaylineLeft[delayedSampleIdx];
        int16_t delayedSampleMono = monoDelayline[delayedSampleIdx];

        int32_t filteredSampleRight =
          (filterCoeffs.a0 * delayedSampleRight + filterCoeffs.a1 * lastFilterInRight -
           filterCoeffs.b1 * lastFilterOutRight) /
          (1 << kFilterCoeffsShift);
        int32_t filteredSampleLeft =
          (filterCoeffs.a0 * delayedSampleLeft + filterCoeffs.a1 * lastFilterInLeft -
           filterCoeffs.b1 * lastFilterOutLeft) /
          (1 << kFilterCoeffsShift);
        int32_t filteredSampleMono =
          (filterCoeffs.a0 * delayedSampleMono + filterCoeffs.a1 * lastFilterInMono -
           filterCoeffs.b1 * lastFilterOutMono) /
          (1 << kFilterCoeffsShift);

        lastFilterInRight = delayedSampleRight;
        lastFilterInLeft = delayedSampleLeft;
        lastFilterInMono = delayedSampleMono;
        lastFilterOutRight = filteredSampleRight;
        lastFilterOutLeft = filteredSampleLeft;
        lastFilterOutMono = filteredSampleMono;

        int16_t outL = isPingpong ? filteredSampleLeft : filteredSampleMono;
        int16_t outR = isPingpong ? filteredSampleRight : filteredSampleMono;
        *outputLeft++ = outL;
        *outputRight++ = outR;

        int32_t inputShifted = ((*input++) << kFeedbackShift);

        newDelayedSampleLeft = inputShifted + filteredSampleRight * feedback;
        newDelayedSampleRight = filteredSampleLeft * feedback;
        newDelayedSampleMono = inputShifted + filteredSampleMono * feedback;

        static constexpr int32_t kFeedbackRoundBias = (1 << kFeedbackShift) - 1;
        int16_t saturatedLeft = (int16_t)signed_saturate_rshift(
          newDelayedSampleLeft + (newDelayedSampleLeft < 0 ? kFeedbackRoundBias : 0),
          16,
          kFeedbackShift);
        int16_t saturatedRight = (int16_t)signed_saturate_rshift(
          newDelayedSampleRight + (newDelayedSampleRight < 0 ? kFeedbackRoundBias : 0),
          16,
          kFeedbackShift);
        int16_t saturatedMono = (int16_t)signed_saturate_rshift(
          newDelayedSampleMono + (newDelayedSampleMono < 0 ? kFeedbackRoundBias : 0),
          16,
          kFeedbackShift);

        bool isSampleSilent =
          isPingpong ? (outL == 0 && outR == 0 && saturatedLeft == 0 && saturatedRight == 0)
                     : (outL == 0 && saturatedMono == 0);
        if (isSampleSilent)
        {
            if (silentSamplesCount < MAX_DELAYLINE_LENGTH)
            {
                silentSamplesCount++;
            }
        }
        else
        {
            silentSamplesCount = 0;
        }

        uint32_t headSampleIdx = headIdx++ & delaylineLengthMask;

        pingpongDelaylineLeft[headSampleIdx] = saturatedLeft;
        pingpongDelaylineRight[headSampleIdx] = saturatedRight;
        monoDelayline[headSampleIdx] = saturatedMono;
    }

    if (silentIn)
        twIdleAfter(headStart, sampleCount);
    else
    {
        twDelayIdle.owner = this;
        twDelayIdle.zeroBlocks = 0;
    }

    return true;
}
