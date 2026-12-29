#ifndef EFFECTOR_MTEFFECTSAMPLETOOL_H_
#define EFFECTOR_MTEFFECTSAMPLETOOL_H_

// Twisted: the clean-up tools in the Sample Editor: DC Remove (TG-067), De-click (TG-066), Trim Tail (TG-068) and
// Loop Crossfade (TG-064). The arithmetic is in sampleTools.h. As with every effect here, the original stays in the
// other buffer until Save, so Undo brings it back.

#include "mtEffect.h"
#include "sampleTools.h"

class mtEffectSampleTool : public mtEffect
{
  public:
    enum class Kind : uint8_t
    {
        dcRemove,
        declick,
        trimTail,
        loopCrossfade,
    };
    explicit mtEffectSampleTool(Kind tool) : kind(tool) {}

    virtual void setParameter(float& value, int idx) override;
    virtual bool startProcess() override;
    virtual int32_t processBlock() override;
    virtual bool getProcessState() override;
    virtual uint32_t getExpectedProcessLength() override;

  private:
    int channelsToProcess();
    void processChannel(int channel, uint32_t from, uint32_t count);

    const Kind kind;
    bool running = false;
    int channels = 1;
    uint32_t outLength = 0, done = 0;
    float params[3] = {};
    union Tool
    {
        Tool() : dc() {}
        sampletools::DcRemover dc;
        sampletools::LoopCrossfade loop;
    } tools[kChannels];
    uint32_t nextClickFrom[kChannels] = {};
};

extern mtEffectSampleTool sampleEditorDcRemove;
extern mtEffectSampleTool sampleEditorDeclick;
extern mtEffectSampleTool sampleEditorTrimTail;
extern mtEffectSampleTool sampleEditorLoopCrossfade;

#endif /* EFFECTOR_MTEFFECTSAMPLETOOL_H_ */
