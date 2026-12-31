#include "mtEffectAkaizer.h"

#include "AudioStream.h"
#include "core/interfacePopups.h"
#include "fileManager.h"
#include "mtStructs.h"

#include <cr_section_macros.h>
#include <string.h>

// Plain memory: a constructor would write to external RAM before main() has switched it on (IR-013). start() sets it up.
__NOINIT(EXTERNAL_RAM) alignas(breaklab::HitFinder) static uint8_t hitFinderMemory[sizeof(breaklab::HitFinder)];
breaklab::HitFinder& twistedHitFinder = reinterpret_cast<breaklab::HitFinder&>(hitFinderMemory);

mtEffectAkaizer sampleEditorAkaizer;

void mtEffectAkaizer::setParameter(float& value, int idx)
{
    switch (idx)
    {
        case STRETCH: stretch = value; break;
        case CYCLE_LEN: cycleLength = value; break;
        case CYCLE_FREQ:
            // 0 is "linked"; real frequencies start at 20, so step over 1..19
            if (value > 0.0f && value < 20.0f)
            {
                value = (cycleFrequency == 0.0f) ? 20.0f : 0.0f;
            }
            cycleFrequency = value;
            break;
        case PITCH: pitch = value; break;
        case LOOP_BPM:
            // 0 is "off", 1 is "auto"; tempos start at 40
            if (value > 0.0f && value < 40.0f)
            {
                value = (loopBpm == kLoopBpmAuto && value > kLoopBpmAuto) ? 40.0f : kLoopBpmAuto;
            }
            loopBpm = value;
            break;
        case FIT_BARS: fitBars = value; break;
        default: break;
    }
}

akaizer::Settings mtEffectAkaizer::makeSettings()
{
    akaizer::Settings s;

    s.stretchPercent = stretch;
    const float loopTempo = loopBpm == kLoopBpmAuto ? detectedBpm() : loopBpm;
    if (fitBars > 0.0f && mtProject.values.globalTempo > 0.0f && confirmed[0].selection.length > 0)
    {
        // TG-034: fitBars quarter bars, that is so many beats, at the project tempo
        const double wanted = fitBars * 60.0 * sampleRate().rate / (double)mtProject.values.globalTempo;
        s.stretchPercent = 100.0 * wanted / confirmed[0].selection.length;
    }
    else if (loopTempo > 0.0f && mtProject.values.globalTempo > 0.0f)
    {
        // a loop at loopTempo, made to fit the project tempo
        s.stretchPercent = 100.0 * (double)loopTempo / (double)mtProject.values.globalTempo;
    }

    s.cycleLength = (int)cycleLength;
    s.cycleFrequency = (int)cycleFrequency; // 0 = linked
    s.semitones = pitch;
    return sampleRate().cycles(s);
}

float mtEffectAkaizer::detectedBpm()
{
    const int16_t* x = confirmed[0].selection.addr;
    const uint32_t length = confirmed[0].selection.length;
    if (!isDataLoaded())
    {
        // nothing in the editor's buffer yet: listen to the instrument itself
        x = mtProject.instrument[mtProject.values.lastUsedInstrument].sample.address;
        if (mtProject.values.lastUsedInstrument >= kSampleInstrumentsCount ||
            mtProject.sampleMemory[mtProject.values.lastUsedInstrument].isStreamed ||
            length > mtProject.instrument[mtProject.values.lastUsedInstrument].sample.length)
            return 0.0f;
    }
    if (x == nullptr || length == 0)
        return 0.0f;

    // searched once for each sound: a few points of it tell whether it is still the same one
    uint32_t sum = length;
    for (uint32_t i = 0; i < 64; i++)
        sum = sum * 31 + (uint16_t)x[(uint64_t)length * i / 64];
    if (x != searchedAddr || length != searchedLength || sum != searchedSum)
    {
        searchedAddr = x;
        searchedLength = length;
        searchedSum = sum;
        twistedHitFinder.start(x, length);
        while (!twistedHitFinder.done())
            twistedHitFinder.step(1024);
        foundBpm = breaklab::findTempo(twistedHitFinder, length, (float)sampleRate().rate).bpm;
    }
    return foundBpm;
}

akaizer::SampleRate mtEffectAkaizer::sampleRate() const
{
    const uint8_t i = mtProject.values.lastUsedInstrument;
    return { AUDIO_SAMPLE_RATE_EXACT, i < kSampleInstrumentsCount ? mtProject.instrument[i].tuneResample : 0 };
}

// What is in the editor now decides, not the instrument: another effect may have made a mono sample wide since
bool mtEffectAkaizer::sidesDiffer() const
{
#ifdef PLATFORM_IMX
    return memcmp(confirmed[kLeft].selection.addr,
                  confirmed[kRight].selection.addr,
                  confirmed[kLeft].selection.length * sizeof(int16_t)) != 0;
#else
    return false;
#endif
}

// One side at a time (akaizerCore.h, SampleRate). Both have the same length and settings, so their grains lie alike.
uint32_t mtEffectAkaizer::setupCore(akaizer::Core& target, int c, const akaizer::Settings& s)
{
    const int16_t* src = confirmed[c].selection.addr;
    return target.setup(&src, 1, confirmed[0].selection.length, sampleRate().rate, s);
}

void mtEffectAkaizer::startSide(int c)
{
    side = c;
    setupCore(core, c, settings);
    int16_t* dst = processed[c].selection.addr;
    core.setOutput(&dst);
}

uint32_t mtEffectAkaizer::getExpectedProcessLength()
{
    // a scratch core, so asking for the length never disturbs a render in progress
    akaizer::Core sizing;
    return setupCore(sizing, 0, makeSettings());
}

bool mtEffectAkaizer::startProcess()
{
    settings = makeSettings();
    outFrames = setupCore(core, 0, settings);
    finished = true;

    if (outFrames == 0)
    {
        return false;
    }

    if (outFrames > EDIT_BUFF_SIZE / 2)
    {
        mtPopups.show(0, "Stretched sample is too long!");
        return false;
    }

    // the original adds each grain on top of what's already there: start from silence
    for (int c = 0; c < kChannels; c++)
    {
        memset(processed[c].selection.addr, 0, outFrames * sizeof(int16_t));
    }

    sides = sidesDiffer() ? kChannels : 1;
    startSide(0);

    finished = false;
    return true;
}

int32_t mtEffectAkaizer::processBlock()
{
    if (finished)
    {
        return -1;
    }

    // a few grains per call keeps the Sample Editor responsive
    uint32_t frames = core.step(8192);

    if (core.isDone())
    {
        if (side + 1 < sides)
        {
            startSide(side + 1);
        }
        else
        {
#ifdef PLATFORM_IMX
            // both sides alike: the right one is a copy of the left
            if (sides == 1)
            {
                memcpy(processed[kRight].selection.addr,
                       processed[kLeft].selection.addr,
                       outFrames * sizeof(int16_t));
            }
#endif
            finished = true;
        }
    }

    return (int32_t)(frames / (uint32_t)sides); // progress, in frames of the result
}

bool mtEffectAkaizer::getProcessState()
{
    return !finished;
}
