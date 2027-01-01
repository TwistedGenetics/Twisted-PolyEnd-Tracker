#pragma once
#include "config.h"
#include "psyn/PluginParts.h"
#ifdef FEATURE_SYNTH
#include "AudioStream.h"
#include "Platform.h"
#include "PolySynth/Patch.h"
#include "PolySynth/config.h"
#include "PolyUtil/misc.h"

#include "mtStructs.h"
#include <array>
#include <cassert>
#include <memory>
#include <span>

namespace polysynth
{
class Synth;
class PatchStore;
class Instrument;
class Mixer;
class PatchPool;
};

class MidiAdapter;

class Synth
{
  public:
    static constexpr float kGainSilence = -96;
    static constexpr float kGainMax = 12;
    static constexpr float kGainDefault = -9;
    static constexpr int kPanningMax = 100;
    static constexpr int kPanningDefault = 0;
    static constexpr int kSendMaxValue = 100;
    static constexpr float kSendDefaultValue = 0.0f;
    static constexpr std::array kSynthTypes = { polysynth::InstrumentTypeId::kSimpleAnalogSynth,
                                                polysynth::InstrumentTypeId::kFatAnalogSynth,
                                                polysynth::InstrumentTypeId::kVASynth,
                                                polysynth::InstrumentTypeId::kFMSynth,
                                                polysynth::InstrumentTypeId::kDrumSynth,
                                                polysynth::InstrumentTypeId::kShapingSynth, polysynth::InstrumentTypeId::kChiptuneSynth,
                                                polysynth::InstrumentTypeId::kReeseSynth,
                                                polysynth::InstrumentTypeId::kCraftySynth,
                                                polysynth::InstrumentTypeId::kSubSynth,
                                                polysynth::InstrumentTypeId::kJunoSynth,
                                                polysynth::InstrumentTypeId::kFmSynth,
                                                polysynth::InstrumentTypeId::kSub2Synth }; // Twisted (Phase 2): appended
    static constexpr auto kInitPatchName = "Init";

    // Twisted (CE-009): a part's synthType is a place in kSynthTypes, or twpsyn::kSynthType: a plugin from the card
    static polysynth::InstrumentTypeId typeIdOf(int part, int synthType);
    static constexpr int kModelRows = static_cast<int>(kSynthTypes.size()) + 1; // in the model list; the last is the plugin
    static int rowOf(int synthType);
    static int synthTypeOfRow(int row);

    bool isPlugin(int part) const;      // the part is set to a plugin; it may be missing
    const char* pluginName(int part) const { return pluginParts.code(part); }
    int otherPluginVersions() const { return pluginVersions; } // parts of the open project that play another version than it was made with
    const char* pluginFile(int part) const { return pluginParts.file(part); }
    // Main loop, playback stopped. On failure the part keeps the plugin that it had
    twpsyn::Result choosePlugin(int part, const char* path);
    void leavePlugin(int part); // the user chose a built-in synth
    void releasePlugins(); // before a project's samples are loaded: all sample memory is theirs
    // After them. The number of parts whose plugin is missing or does not fit; those are silent, and their patch is kept
    int openProjectPlugins(strMtValues& settings);
    bool isPluginHeldBack() const { return heldBack; } // at the last openProjectPlugins(): see PluginTrial
    twpsyn::PluginTrial& pluginTrial() { return trial; }
    bool isPluginSilent(int part) const { return isPlugin(part) && !twpsyn::isOpen(part); }

    Synth();
    ~Synth();

    void init(Platform* platform, std::function<tiny::optional<float>()> getTempo);

    ::Midi* getVirtualMidiPort();

    std::vector<std::string_view> getPatchList(int part);
    [[nodiscard]] bool loadPatch(int part, const char* name);
    bool savePatch(int part, const char* name);
    bool savePatch(int part);
    void initPatch(int part);
    bool loadPatchFromWorkspace(int part, std::optional<std::string> overrideName = std::nullopt);
    void savePatchToWorkspace(int part);
    void saveDirtyWorkspacePatches();
    // Twisted (TG-108): two sounds of a part to compare, as patches in the workspace that no project takes along. The first
    // call, or keep, makes the sound of now A and goes on with B; every other one changes over. Each keeps its changes and
    // its macro knobs. kLost: the other one can't be read, nothing changed
    enum class Compare : uint8_t { kKept, kNowA, kNowB, kNotSaved, kLost };
    Compare compare(int part, SynthPartSettings& settings, bool keep);
    bool isComparing(int part);
    void copyWorkspacePatches(const char* sourceProjectPath, const char* destinationProjectPath);
    void setPatchDirty(int part) { parts[part].patchDirty = true; };
    bool isPatchDirty(int part) const { return parts[part].patchDirty; } // Twisted (review of f6e931a)
    bool isAnyPatchDirty();

    void setGain(int part, float gainDb);
    void setPanning(int part, float panning);
    void setVoiceCount(int part, int voiceCount);
    int getMaxVoiceCount(int part);
    void setInstrumentType(int part, polysynth::InstrumentTypeId typeId);

    std::string getInstrumentTypeName(int typeIdx);
    int getInstrumentTypeIdx(int part);
    std::string getPatchName(int part);
    void setPatchName(int part, std::string name) { parts[part].patchName = std::move(name); } // Twisted (Phase 2): a library preset's name
    std::string getSynthName(int part);
    std::string getParamFullName(int part, int paramId);
    const char* getMacroKnobName(int macroId);
    const char* getDefault(int macroId);

    int getSend(int part, int sendIdx); // in percent
    float getPanning(int part);         // +- percent

    // use AudioCS when modyfing the patch object
    polysynth::Patch& getPatch(int part);

    void triggerTestNote(int part, int note, bool noteOn);

    void updateToSettings(const strMtValues& settings, bool resetAllVoices = false);

    void initSynthPartSettings(int part, SynthPartSettings& settings);
    void initSynthPartMacrosValues(int part, SynthPartSettings& settings);
    void initSynthPartMacroValue(int part, int macroIdx, SynthPartSettings& settings);
    void validateSynthPartSettings(int part, SynthPartSettings& settings);

  private:
    struct Part
    {
        polysynth::InstrumentTypeId instrumentTypeId = {};
        std::shared_ptr<polysynth::Instrument> instrument = nullptr;
        std::shared_ptr<polysynth::Patch> patch = nullptr;
        std::string patchName = {};
        bool patchDirty = false;
        struct Other
        {
            std::string name;
            uint8_t macros[kSynthMacrosCount];
        };
        std::unique_ptr<std::array<Other, 2>> compared; // A, B; only once something is compared
        int8_t heard = -1;                  // 0: A, 1: B, -1: no comparison
    };
    std::array<Part, kSynthParts> parts;
    std::shared_ptr<polysynth::Synth> synth;
    std::unique_ptr<polysynth::PatchPool> patchPool;
    std::shared_ptr<polysynth::PatchStore> patchStore;
    std::shared_ptr<polysynth::PatchStore> patchStoreWorkspace;
    std::unique_ptr<MidiAdapter> midiAdapter;
    FileSystem* filesystem;

    void setPatch(int part, std::shared_ptr<polysynth::Patch> patch, std::string name);
    void closePluginOf(int part);
    std::string getPluginTitle(int part);
    void sanitizePluginPatch(int part);
    twpsyn::PluginParts pluginParts;
    twpsyn::PluginTrial trial;
    bool heldBack = false;
    int pluginVersions = 0;

    friend class PolySynth;
};
#endif
