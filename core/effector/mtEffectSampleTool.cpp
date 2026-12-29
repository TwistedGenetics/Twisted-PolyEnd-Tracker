#include "mtEffectSampleTool.h"

#include "AudioStream.h"
#include "fileManager.h"
#include "mtStructs.h"

#include <algorithm>
#include <string.h>

using namespace sampletools;

mtEffectSampleTool sampleEditorDcRemove(mtEffectSampleTool::Kind::dcRemove);
mtEffectSampleTool sampleEditorDeclick(mtEffectSampleTool::Kind::declick);
mtEffectSampleTool sampleEditorTrimTail(mtEffectSampleTool::Kind::trimTail);
mtEffectSampleTool sampleEditorLoopCrossfade(mtEffectSampleTool::Kind::loopCrossfade);

static uint32_t msToSamples(float ms)
{
    return (uint32_t)(ms * 0.001f * AUDIO_SAMPLE_RATE_EXACT + 0.5f);
}

void mtEffectSampleTool::setParameter(float& value, int idx)
{
    if (idx >= 0 && idx < 3)
        params[idx] = value;
}

int mtEffectSampleTool::channelsToProcess()
{
#ifdef PLATFORM_IMX
    return newFileManager.isInstrumentStereo(mtProject.values.lastUsedInstrument) ? 2 : 1;
#else
    return 1;
#endif
}

uint32_t mtEffectSampleTool::getExpectedProcessLength()
{
    const uint32_t length = confirmed[0].selection.length;
    if (length == 0)
        return 0;

    if (kind == Kind::trimTail)
    {
        const int16_t* x[kChannels];
        for (int c = 0; c < kChannels; c++)
            x[c] = confirmed[c].selection.addr;
        const int threshold = (int)(32767.0f * powf(10.0f, params[0] * 0.05f));
        return tailLength(x, channelsToProcess(), length, threshold, msToSamples(params[1]));
    }
    if (kind == Kind::loopCrossfade)
    {
        LoopCrossfade sizing;
        return sizing.start(confirmed[0].selection.addr,
                            length,
                            (uint32_t)(confirmed[0].selection.addr - confirmed[0].area.addr),
                            msToSamples(params[0]),
                            params[1] >= 0.5f);
    }
    return length;
}

bool mtEffectSampleTool::startProcess()
{
    const uint32_t length = confirmed[0].selection.length;
    outLength = getExpectedProcessLength();
    channels = channelsToProcess();
    done = 0;
    if (outLength == 0)
        return false;

    for (int c = 0; c < channels; c++)
    {
        const int16_t* x = confirmed[c].selection.addr;
        nextClickFrom[c] = 0;
        if (kind == Kind::dcRemove)
            tools[c].dc.start(x, length, params[0], AUDIO_SAMPLE_RATE_EXACT);
        else if (kind == Kind::loopCrossfade)
            tools[c].loop.start(x, length, (uint32_t)(x - confirmed[c].area.addr), msToSamples(params[0]), params[1] >= 0.5f);
        else if (kind == Kind::declick) // the repairs are drawn over a copy
            memcpy(processed[c].selection.addr, x, length * sizeof(int16_t));
    }
    running = true;
    return true;
}

void mtEffectSampleTool::processChannel(int channel, uint32_t from, uint32_t count)
{
    const int16_t* in = confirmed[channel].selection.addr;
    int16_t* out = processed[channel].selection.addr;
    switch (kind)
    {
        case Kind::dcRemove: tools[channel].dc.process(in + from, out + from, count); break;
        case Kind::loopCrossfade:
            for (uint32_t i = from; i < from + count; i++)
                out[i] = tools[channel].loop.at(i);
            break;
        case Kind::trimTail:
        {
            const uint32_t fade = std::min(msToSamples(params[2]), outLength);
            for (uint32_t i = from; i < from + count; i++)
                out[i] = outLength == confirmed[0].selection.length ? in[i] : toPcm(in[i] * fadeOutGain(i, outLength, fade));
            break;
        }
        case Kind::declick:
        {
            Click click;
            uint32_t at = std::max(from, nextClickFrom[channel]);
            while (findClick(in, outLength, at, from + count, (int)params[0], (int)params[1], click))
            {
                repairClick(in, out, outLength, click);
                at = nextClickFrom[channel] = click.last + 2;
            }
            break;
        }
    }
}

int32_t mtEffectSampleTool::processBlock()
{
    if (!running)
        return -1;

    const uint32_t count = std::min<uint32_t>(outLength - done, 8192);
    for (int c = 0; c < channels; c++)
        processChannel(c, done, count);
    done += count;
    if (done >= outLength)
    {
        running = false;
#ifdef PLATFORM_IMX
        // mono instrument: the right channel is a copy of the left
        if (channels == 1)
            memcpy(processed[kRight].selection.addr, processed[kLeft].selection.addr, outLength * sizeof(int16_t));
#endif
    }
    return (int32_t)count;
}

bool mtEffectSampleTool::getProcessState()
{
    return running;
}
