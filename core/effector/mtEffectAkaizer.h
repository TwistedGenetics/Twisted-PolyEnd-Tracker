#ifndef EFFECTOR_MTEFFECTAKAIZER_H_
#define EFFECTOR_MTEFFECTAKAIZER_H_

// Akaizer - the classic Akaizer v1.2 timestretch (as in Twisted Timestretch) as a
// Sample Editor effect. The algorithm lives in akaizerCore.h.

#include "akaizerCore.h"
#include "breakCore.h"
#include "mtEffect.h"

class mtEffectAkaizer : public mtEffect
{
  public:
    enum Params
    {
        STRETCH,     // % of the original length, 25..2000
        CYCLE_LEN,   // samples, 20..2000
        CYCLE_FREQ,  // cycles per second, 0 = linked to the cycle length (41000 / length)
        PITCH,       // semitones, -24..24, repitch before the stretch (length is kept)
        LOOP_BPM,    // 0 = off; otherwise stretch the loop from this tempo to the project tempo. 1 = find it
        FIT_BARS,    // quarter bars, 0 = off; otherwise make the selection exactly this long at the project tempo
        PARAMS_COUNT
    };
    static constexpr float kLoopBpmAuto = 1.0f; // the tempo is found from the hits (TG-044)
    float detectedBpm();

    virtual void setParameter(float& value, int idx) override;
    virtual bool startProcess() override;
    virtual int32_t processBlock() override;
    virtual bool getProcessState() override;
    virtual uint32_t getExpectedProcessLength() override;

  private:
    akaizer::Settings makeSettings();
    bool sidesDiffer() const;
    akaizer::SampleRate sampleRate() const;
    void startSide(int c);
    uint32_t setupCore(akaizer::Core& target, int c, const akaizer::Settings& s);

    float stretch = 100.0f;
    float cycleLength = 800.0f;
    float cycleFrequency = 0.0f;
    float pitch = 0.0f;
    float loopBpm = 0.0f;
    float fitBars = 0.0f;

    // what the last search listened to, and what it found
    const int16_t* searchedAddr = nullptr;
    uint32_t searchedLength = 0, searchedSum = 0;
    float foundBpm = 0.0f;

    akaizer::Core core;
    akaizer::Settings settings; // of the render under way: both sides get the same
    int side = 0;               // being made
    int sides = 1;
    uint32_t outFrames = 0;
    bool finished = true;
};

extern mtEffectAkaizer sampleEditorAkaizer;
extern breaklab::HitFinder& twistedHitFinder; // one, shared by all that look for hits

#endif /* EFFECTOR_MTEFFECTAKAIZER_H_ */
