// Twisted (OD-010): Sequencer::tick's internal-clock arithmetic before OD-010 (copied from 1dff845) against the
// OD-010 form (TwistedSeqClock.h): the same micro-steps in the same blocks, with the same MIDI clock offsets.
// Tempo and swing change at random block boundaries and micro-steps, as tempo FX and the swing toggle do.
#include "TwistedSeqClock.h"
#include <cstdio>
#include <random>
#include <vector>

struct State
{
    float tempo = 120.0f;
    bool swingOn = false;
    float swingValue = 50.0f;
    bool swingToggle = false;
    float correction() const { return swingToggle ? (100.0f - swingValue) + 50.0f : swingValue + 50.0f; }
};

// Sequencer::getTimerPeriod_us (unchanged by OD-010)
static float timerPeriodUs(const State& s)
{
    if (s.swingOn)
        return ((3125.0 * s.correction()) / s.tempo) / 12.0;
    return (312500.0 / s.tempo) / 12.0;
}

struct Event
{
    int block, tick;
    uint32_t offset;
    bool operator!=(const Event& o) const { return block != o.block || tick != o.tick || offset != o.offset; }
};

int main()
{
    const float kRate = 44100.0f;
    const int kLengths[] = { 128, 128, 128, 64, 16, 128 };
    int failures = 0, cases = 0;
    long ticksTotal = 0;
    for (int seed = 1; seed <= 400; seed++)
    {
        std::mt19937 rng(seed);
        State a, b;
        const float tempi[] = { 120.0f, 174.0f, 87.5f, 60.0f, 300.0f, 133.333f, 1.0f, 999.0f, 172.4f, 140.0f };
        a.tempo = b.tempo = tempi[seed % 10];
        double accA = 0.0, accB = 0.0;
        TwSeqClockCache cache;
        std::vector<Event> evA, evB;
        int tickA = 0, tickB = 0;
        for (int block = 0; block < 3000; block++)
        {
            // block boundary changes (tempo FX, swing on or off)
            if (rng() % 97 == 0)
                a.tempo = b.tempo = tempi[rng() % 10] + static_cast<float>(rng() % 1000) / 7.0f;
            if (rng() % 211 == 0)
            {
                a.swingOn = b.swingOn = !a.swingOn;
                a.swingValue = b.swingValue = static_cast<float>(25 + rng() % 51);
            }
            const float interval = kLengths[(block / 500) % 6] / kRate;
            const uint32_t stepEvery = 1 + rng() % 48;

            { // before OD-010
                double uStepPeriod_us = static_cast<double>(timerPeriodUs(a));
                double blockDurationUs = static_cast<double>(interval) * 1000000.0;
                accA += blockDurationUs;
                while (accA >= uStepPeriod_us)
                {
                    accA -= uStepPeriod_us;
                    double offsetUs = blockDurationUs - accA;
                    evA.push_back({ block, tickA, offsetUs > 0.0 ? static_cast<uint32_t>(offsetUs + 0.5) : 0U });
                    if (++tickA % stepEvery == 0)
                        a.swingToggle = !a.swingToggle; // the step boundary's swing toggle, mid-block
                }
            }
            { // OD-010
                const bool swingOn = b.swingOn;
                const uint32_t tempoBits = twFloatBits(b.tempo);
                const uint32_t swingBits = swingOn ? twFloatBits(b.correction()) : 0u;
                if (cache.periodChanged(tempoBits, swingOn, swingBits))
                    cache.setPeriod(static_cast<double>(timerPeriodUs(b)), tempoBits, swingOn, swingBits);
                const double uStepPeriod_us = cache.periodUs;
                const double blockDurationUs = cache.blockDurationUs(interval);
                accB += blockDurationUs;
                while (accB >= uStepPeriod_us)
                {
                    accB -= uStepPeriod_us;
                    const double keptBlock = blockDurationUs, keptAcc = accB; // midiSetClockSubBlockTiming
                    evB.push_back({ block, tickB, twClockOffsetUs(keptBlock, keptAcc) });
                    if (++tickB % stepEvery == 0)
                        b.swingToggle = !b.swingToggle;
                }
            }
            if (rng() % 1009 == 0) // Sequencer::play / stop reset the accumulator
                accA = accB = 0.0;
        }
        cases++;
        ticksTotal += static_cast<long>(evA.size());
        bool same = evA.size() == evB.size() && accA == accB;
        for (size_t i = 0; same && i < evA.size(); i++)
            same = !(evA[i] != evB[i]);
#ifdef TW_SELFTEST_BREAK
        same = same && seed != 7;
#endif
        if (!same)
        {
            failures++;
            std::printf("seed %d: micro-steps or offsets differ (%zu against %zu)\n", seed, evA.size(), evB.size());
        }
    }
    std::printf("internal clock, before and after OD-010: %d of %d runs differ, %ld micro-steps compared\n", failures,
                cases, ticksTotal);
    return failures == 0 ? 0 : 1;
}
