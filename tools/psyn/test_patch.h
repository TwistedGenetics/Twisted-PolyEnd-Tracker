#pragma once
#include "PolySynth/Patch.h"
#include <vector>
using polysynth::Patch;
struct TestPatch final : Patch // values only
{
    std::vector<optional_paramvalue_t> v = std::vector<optional_paramvalue_t>(512); Metadata m; Sequencer q;
    optional_paramvalue_t getParamValue(int i) const override { return v[i]; }
    tiny_optional<float> getParamValueEditMapped(int) const override { return {}; }
    void setParamValueEditMapped(int, tiny_optional<float>, ParamChangeSource) override {}
    optional_paramvalue_t getParamFinalValue(int i) const override { return v[i]; }
    void setParamValue(int i, optional_paramvalue_t x, ParamChangeSource) override { v[i] = x; }
    void subscribeParamUpdates(std::weak_ptr<ParamChangeListener>) override {}
    void unsubscribeParamUpdates(const ParamChangeListener&) override {}
    void startBatchUpdate() override {} void finishBatchUpdate() override {}
    optional_paramvalue_t getMacroValue(int) const override { return {}; }
    void setMacroValue(int, optional_paramvalue_t, tiny_optional<int>) override {}
    void setMacroModifier(int, int, tiny_optional<int>) override {} void setMacroModifierAmount(int, int, float) override {}
    tiny_optional<float> getMacroModifierAmount(int, int) override { return {}; }
    void clearMacroModifiers() override {} void changeMacroModifierAmount(int, int, paramvalue_t) override {}
    void setMacroBipolar(int, bool) override {} void setMacroDisplayName(int, std::string) override {}
    const polysynth::Sample* getSample(int) const override { return nullptr; }
    polysynth::LoadStatus loadSample(int, const std::string&) override { return {}; }
    const Metadata& getMetadata() const override { return m; } const Sequencer& getSequencer() const override { return q; }
    void setSequence(const Sequencer::Sequence&, int) override {} void setSequencerConfig(const Sequencer::Config&) override {}
};
