#pragma once
// Twisted: a stand-in for a synth part's patch, for the host tests
#include "PolySynth/Patch.h"
#include <map>

struct FakePatch : polysynth::Patch
{
    using S = ParamChangeSource;
    using O = optional_paramvalue_t;
    Metadata m;
    std::map<int, float> v;
    FakePatch() { m.instrumentTypeId = static_cast<int>(polysynth::InstrumentTypeId::kCraftySynth); }
    FakePatch(const FakePatch& o) : FakePatch() { v = o.v; }
    const Metadata& getMetadata() const override { return m; }
    O getParamValue(int id) const override
    {
        auto i = v.find(id);
        if (i == v.end())
            return {};
        return i->second;
    }
    O getParamFinalValue(int id) const override { return getParamValue(id); }
    void setParamValue(int id, O x, S) override
    {
        if (x)
            v[id] = *x;
        else
            v.erase(id);
    }
    tiny_optional<float> getParamValueEditMapped(int) const override { return {}; }
    void setParamValueEditMapped(int, tiny_optional<float>, S) override {}
    void subscribeParamUpdates(std::weak_ptr<ParamChangeListener>) override {}
    void unsubscribeParamUpdates(const ParamChangeListener&) override {}
    void startBatchUpdate() override {}
    void finishBatchUpdate() override {}
    O getMacroValue(int) const override { return {}; }
    void setMacroValue(int, O, tiny_optional<int>) override {}
    void setMacroModifier(int, int, tiny_optional<int>) override {}
    void setMacroModifierAmount(int, int, float) override {}
    tiny_optional<float> getMacroModifierAmount(int, int) override { return {}; }
    void clearMacroModifiers() override {}
    void changeMacroModifierAmount(int, int, paramvalue_t) override {}
    void setMacroBipolar(int, bool) override {}
    void setMacroDisplayName(int, std::string) override {}
    const polysynth::Sample* getSample(int) const override { return nullptr; }
    polysynth::LoadStatus loadSample(int, const std::string&) override { return {}; }
    const Sequencer& getSequencer() const override { abort(); }
    void setSequence(const Sequencer::Sequence&, int) override {}
    void setSequencerConfig(const Sequencer::Config&) override {}
};
